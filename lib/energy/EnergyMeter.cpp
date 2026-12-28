#include "EnergyMeter.h"

#include <string.h>

namespace {
Phase phaseOf(int32_t currentMa) {
  return currentMa >= EnergyMeter::kActiveMa    ? Phase::Charge
         : currentMa <= -EnergyMeter::kActiveMa ? Phase::Discharge
                                                : Phase::Rest;
}
}  // namespace

const uint32_t EnergyMeter::kMaxStepMs;
const uint32_t EnergyMeter::kLongGapMs;
const int32_t EnergyMeter::kActiveMa;
const uint32_t EnergyMeter::kStartMs;
const uint32_t EnergyMeter::kStopMs;
const uint32_t EnergyMeter::kActivePeriodMs;
const uint32_t EnergyMeter::kRestPeriodMs;
const uint32_t EnergyMeter::kAlarmMs;

void EnergySpan::begin(uint64_t atMs) {
  *this = EnergySpan();
  startMs = endMs = atMs;
}

void EnergySpan::add(const EnergySpan& later) {
  if (later.endMs == later.startMs) return;
  if (endMs == startMs) {
    *this = later;
    return;
  }
  if (later.coveredMs > 0) {
    if (coveredMs == 0 || later.minMw < minMw) minMw = later.minMw;
    if (coveredMs == 0 || later.maxMw > maxMw) maxMw = later.maxMw;
    remainingMah = later.remainingMah;
    soc = later.soc;
    fets = later.fets;
    cycles = later.cycles;
  }
  if (later.hasTemp) {
    if (!hasTemp || later.minDeciC < minDeciC) minDeciC = later.minDeciC;
    if (!hasTemp || later.maxDeciC > maxDeciC) maxDeciC = later.maxDeciC;
    hasTemp = true;
  }
  if (later.hasCells) {
    if (!hasCells || later.minCellMv < minCellMv) minCellMv = later.minCellMv;
    if (!hasCells || later.maxCellMv > maxCellMv) maxCellMv = later.maxCellMv;
    if (!hasCells || later.maxDeltaMv > maxDeltaMv) maxDeltaMv = later.maxDeltaMv;
    hasCells = true;
  }
  protection |= later.protection;
  endMs = later.endMs;
  coveredMs += later.coveredMs;
  inMwMs += later.inMwMs;
  outMwMs += later.outMwMs;
  inMaMs += later.inMaMs;
  outMaMs += later.outMaMs;
  mvMs += later.mvMs;
}

EnergyMeter::EnergyMeter()
    : lastNowMs_(0),
      uptimeMs_(0),
      started_(false),
      hasLast_(false),
      lastBasicMs_(0),
      lastCellsMs_(0),
      lastAtMs_(0),
      last_(),
      phase_(Phase::Rest),
      candidatePhase_(Phase::Rest),
      candidate_(false),
      sessionStartMs_(0),
      dueMs_(0),
      current_(),
      waiting_(),
      sessionSaved_(),
      totalSaved_(),
      ready_(false),
      sample_() {}

// Fra due letture vicine si usa la media delle due (trapezi), ma ogni meta' va
// dalla sua parte: +50 W e -50 W non si annullano.
void EnergyMeter::step(EnergySpan& span, uint64_t atMs, const jbd::BasicInfo& now) {
  const int64_t ms = static_cast<int64_t>(atMs - lastAtMs_);
  const jbd::BasicInfo* ends[] = {&last_, &now};
  for (const jbd::BasicInfo* end : ends) {
    const int32_t mw = end->powerMw();
    (mw >= 0 ? span.inMwMs : span.outMwMs) += (mw >= 0 ? mw : -static_cast<int64_t>(mw)) * ms / 2;
    const int64_t ma = end->currentMa;
    (ma >= 0 ? span.inMaMs : span.outMaMs) += (ma >= 0 ? ma : -ma) * ms / 2;
    span.mvMs += static_cast<int64_t>(end->voltageMv) * ms / 2;
    if ((span.coveredMs == 0 && end == ends[0]) || mw < span.minMw) span.minMw = mw;
    if ((span.coveredMs == 0 && end == ends[0]) || mw > span.maxMw) span.maxMw = mw;
  }
  span.coveredMs += static_cast<uint64_t>(ms);
}

void EnergyMeter::status(EnergySpan& span, const BmsSnapshot& bms, bool freshCells) {
  const jbd::BasicInfo& b = bms.basic;
  span.soc = b.socPercent;
  span.remainingMah = b.remainingMah;
  span.fets = b.fetStatus;
  span.cycles = b.cycles;
  span.protection |= b.protection;
  for (uint8_t i = 0; i < b.tempCount; ++i) {
    if (!span.hasTemp || b.tempDeciC[i] < span.minDeciC) span.minDeciC = b.tempDeciC[i];
    if (!span.hasTemp || b.tempDeciC[i] > span.maxDeciC) span.maxDeciC = b.tempDeciC[i];
    span.hasTemp = true;
  }
  if (!freshCells || bms.cells.count == 0) return;
  const jbd::CellVoltages& c = bms.cells;
  if (!span.hasCells || c.mv[c.minIndex] < span.minCellMv) span.minCellMv = c.mv[c.minIndex];
  if (!span.hasCells || c.mv[c.maxIndex] > span.maxCellMv) span.maxCellMv = c.mv[c.maxIndex];
  if (!span.hasCells || c.deltaMv() > span.maxDeltaMv) span.maxDeltaMv = c.deltaMv();
  span.hasCells = true;
}

void EnergyMeter::joinCandidate() {
  if (candidate_) current_.add(waiting_);
  candidate_ = false;
}

void EnergyMeter::emit(const EnergySpan& span) {
  sessionSaved_.add(span);
  totalSaved_.add(span);
  if (span.coveredMs == 0) return;  // solo buco: si vede dai tempi delle altre righe
  sample_.span = span;
  sample_.phase = phase_;
  sample_.sessionStartMs = sessionStartMs_;
  ready_ = true;
}

void EnergyMeter::changePhase(uint64_t atMs, Phase seen) {
  if (seen == phase_) {
    joinCandidate();
    return;
  }
  if (!candidate_ || candidatePhase_ != seen) {
    joinCandidate();
    candidate_ = true;
    candidatePhase_ = seen;
    waiting_.begin(atMs);
    return;
  }
  if (waiting_.coveredMs < (seen == Phase::Rest ? kStopMs : kStartMs)) return;
  // Confermata: la sessione nuova comincia da quando si e' vista, non da adesso.
  emit(current_);
  current_ = waiting_;
  candidate_ = false;
  phase_ = seen;
  sessionStartMs_ = current_.startMs;
  sessionSaved_.begin(sessionStartMs_);
}

void EnergyMeter::reading(uint64_t atMs, const BmsSnapshot& bms) {
  const bool freshCells = bms.hasCells && bms.cellsMs != lastCellsMs_;
  const bool alarm = hasLast_ && (bms.basic.protection != last_.protection || bms.basic.fetStatus != last_.fetStatus);
  if (!hasLast_) {
    current_.begin(atMs);
    sessionStartMs_ = atMs;
    sessionSaved_.begin(atMs);
  } else {
    EnergySpan& span = candidate_ ? waiting_ : current_;
    if (atMs - lastAtMs_ <= kMaxStepMs) step(span, atMs, bms.basic);
    span.endMs = atMs;
  }
  status(candidate_ ? waiting_ : current_, bms, freshCells);
  last_ = bms.basic;
  lastAtMs_ = atMs;
  lastCellsMs_ = bms.cellsMs;
  hasLast_ = true;
  changePhase(atMs, phaseOf(bms.basic.currentMa));
  if (alarm && dueMs_ == 0) dueMs_ = atMs + kAlarmMs;
}

void EnergyMeter::update(uint32_t nowMs, const BmsSnapshot& bms) {
  if (started_) uptimeMs_ += static_cast<uint32_t>(nowMs - lastNowMs_);
  else uptimeMs_ = nowMs;
  started_ = true;
  lastNowMs_ = nowMs;
  if (ready_) return;  // prima si salva quello di prima

  if (hasLast_ && uptimeMs_ - lastAtMs_ > kLongGapMs) {
    joinCandidate();
    emit(current_);
    hasLast_ = false;
    phase_ = Phase::Rest;
    dueMs_ = 0;
    return;
  }
  const uint32_t age = nowMs - bms.basicMs;
  if (bms.hasBasic && age < kLongGapMs && age <= uptimeMs_ && (!hasLast_ || bms.basicMs != lastBasicMs_)) {
    const uint64_t atMs = uptimeMs_ - age;
    if (hasLast_ && atMs <= lastAtMs_) return;
    lastBasicMs_ = bms.basicMs;
    reading(atMs, bms);
    if (ready_) return;
  }
  if (!hasLast_) return;
  const bool alarm = dueMs_ != 0 && lastAtMs_ >= dueMs_;
  if (alarm) joinCandidate();
  const uint32_t period = phase_ == Phase::Rest && !candidate_ ? kRestPeriodMs : kActivePeriodMs;
  if (!alarm && current_.endMs - current_.startMs < period) return;
  dueMs_ = 0;
  emit(current_);
  const uint64_t end = current_.endMs;
  current_.begin(end);
}

bool EnergyMeter::take(EnergySample& out) {
  if (!ready_) return false;
  out = sample_;
  ready_ = false;
  return true;
}

EnergySpan EnergyMeter::open() const {
  EnergySpan span = current_;
  if (candidate_) span.add(waiting_);
  return span;
}

EnergySpan EnergyMeter::session() const {
  EnergySpan span = sessionSaved_;
  if (hasLast_) span.add(open());
  return span;
}

EnergySpan EnergyMeter::total() const {
  EnergySpan span = totalSaved_;
  if (hasLast_) span.add(open());
  return span;
}
