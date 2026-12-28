#include "EnergyLog.h"

#include <stdio.h>
#include <string.h>

const uint32_t EnergyLog::kMaxFile;
const uint32_t EnergyLog::kMaxTail;

namespace {
typedef unsigned long ul;
}

size_t energyLine(char* out, size_t size, uint32_t number, uint32_t boot, uint32_t utcSeconds, const EnergySample& s) {
  const EnergySpan& e = s.span;
  int used = snprintf(out, size, "W1;%lu;%lu;CA;b=%lu;u=%lu;d=%lu,%lu;z=%u,%lu;s=%u,%ld;v=%ld;w=%ld,%ld;e=%lu,%lu;a=%lu,%lu",
                      static_cast<ul>(number), static_cast<ul>(utcSeconds), static_cast<ul>(boot),
                      static_cast<ul>(e.endMs / 1000), static_cast<ul>(e.seconds()), static_cast<ul>(e.coveredMs / 1000),
                      static_cast<unsigned>(s.phase), static_cast<ul>(s.sessionStartMs / 1000), e.soc,
                      static_cast<long>(e.remainingMah), static_cast<long>(e.averageMv()), static_cast<long>(e.minMw),
                      static_cast<long>(e.maxMw), static_cast<ul>(e.inMwh()), static_cast<ul>(e.outMwh()),
                      static_cast<ul>(e.inMah()), static_cast<ul>(e.outMah()));
  const auto more = [&](const char* format, long a, long b, long c) {
    if (used < 0 || static_cast<size_t>(used) >= size) return;
    const int count = snprintf(out + used, size - static_cast<size_t>(used), format, a, b, c);
    used = count < 0 ? count : used + count;
  };
  if (e.hasTemp) more(";t=%ld,%ld", e.minDeciC, e.maxDeciC, 0);
  if (e.hasCells) more(";c=%ld,%ld,%ld", e.minCellMv, e.maxCellMv, e.maxDeltaMv);
  more(";p=%ld,%ld,%ld", e.protection, e.fets, e.cycles);
  return used > 0 && static_cast<size_t>(used) < size ? static_cast<size_t>(used) : 0;
}

EnergyLog::EnergyLog(EnergyFiles& files)
    : files_(files),
      state_(EnergyLogState::Off),
      keys_(),
      known_(false),
      index_(1),
      size_(0),
      next_(1),
      boot_(0),
      saved_(0),
      lost_(0),
      tailDirty_(false) {}

void EnergyLog::name(char (&out)[32], uint16_t index) const {
  snprintf(out, sizeof(out), "/scbb/%02x%02x%02x%02x-%03u.ene", keys_.id[0], keys_.id[1], keys_.id[2], keys_.id[3], index);
}

void EnergyLog::use(const WriteKeys* keys) {
  if (keys == nullptr) {
    state_ = EnergyLogState::Off;
    known_ = false;  // la scheda puo' tornare diversa: il file si ricontrolla
    return;
  }
  const bool same = memcmp(keys->id, keys_.id, sizeof(keys_.id)) == 0;
  if (same && (known_ || state_ == EnergyLogState::Damaged)) return;
  if (!same) {
    keys_ = *keys;
    boot_ = 0;
    next_ = 1;
  }
  state_ = findEnd() ? EnergyLogState::Ready : EnergyLogState::Damaged;
  known_ = state_ == EnergyLogState::Ready;
}

// Le righe si numerano di seguito, anche passando da un file al successivo.
bool EnergyLog::findEnd() {
  char file[32];
  uint32_t bytes = 0;
  index_ = 1;
  size_ = 0;
  tailDirty_ = false;
  while (index_ < 999) {
    name(file, static_cast<uint16_t>(index_ + 1));
    if (!files_.size(file, bytes)) return false;
    if (bytes == 0) break;
    ++index_;
  }
  for (uint16_t i = index_; i > 0; --i) {
    uint32_t number = 0;
    name(file, i);
    if (!files_.size(file, bytes)) return false;
    if (i == index_) size_ = bytes;
    if (bytes == 0) continue;
    if (!lastNumber(file, bytes, number)) return false;
    if (number == 0) continue;  // solo la prima riga: il numero sta nel file precedente
    if (number >= next_) next_ = number + 1;  // un numero non si riusa mai
    break;
  }
  return true;
}

// Legge solo la coda: il file puo' essere grande e l'avvio deve restare breve.
// number = 0: il file contiene soltanto la prima riga.
bool EnergyLog::lastNumber(const char* file, uint32_t size, uint32_t& number) {
  static char window[2 * kMaxRecord];  // non sullo stack; usata da un solo task
  uint32_t end = size;
  bool last = true;
  while (size - end < kMaxTail) {
    const uint32_t start = end > sizeof(window) ? end - sizeof(window) : 0;
    const size_t length = end - start;
    if (!files_.read(file, start, window, length)) return false;
    if (last) tailDirty_ = window[length - 1] != '\n';
    last = false;
    size_t lineEnd = length;
    for (size_t i = length; i-- > 0;) {
      const bool first = i == 0 && start == 0;
      if (window[i] != '\n' && !first) continue;
      const size_t from = first ? 0 : i + 1;
      if (verifyRecord(keys_, window + from, lineEnd - from, number, nullptr, nullptr, "W1")) return true;
      lineEnd = i;
    }
    if (start == 0) {
      number = 0;
      return size < 2 * kMaxRecord;  // un file corto senza righe si puo' continuare
    }
    end = start + kMaxRecord;  // sovrapposte: una riga intera sta sempre in una finestra
  }
  return false;
}

bool EnergyLog::write(const EnergySample& sample, uint64_t uptimeMs, uint32_t utcSeconds) {
  if (!known_) {
    ++lost_;
    return false;
  }
  char file[32];
  char text[kMaxWide + 1];
  char record[kMaxRecord];
  char line[kMaxRecord + 64];
  const uint32_t ago = static_cast<uint32_t>((uptimeMs - sample.span.endMs) / 1000);
  if (boot_ == 0) boot_ = next_;
  const size_t length = energyLine(text, sizeof(text), next_, boot_, utcSeconds > ago ? utcSeconds - ago : 0, sample);
  const size_t sealed = length ? sealRecord(keys_, next_, text, length, record, "W1") : 0;
  if (sealed == 0) {
    ++lost_;
    return false;
  }
  if (size_ >= kMaxFile && index_ < 999) {
    ++index_;
    size_ = 0;
    tailDirty_ = false;
  }
  size_t used = 0;
  if (size_ == 0) {
    used = static_cast<size_t>(snprintf(line, sizeof(line), "SCBB-ENERGIA;1;%02x%02x%02x%02x\n", keys_.id[0], keys_.id[1],
                                        keys_.id[2], keys_.id[3]));
  } else if (tailDirty_) {
    line[used++] = '\n';  // isola una riga spezzata
  }
  memcpy(line + used, record, sealed);
  used += sealed;
  line[used++] = '\n';
  name(file, index_);
  ++next_;  // anche se fallisce: potrebbe essere passata intera
  if (!files_.append(file, line, used)) {
    ++lost_;
    state_ = EnergyLogState::Failed;
    known_ = false;  // il file si ricontrolla prima di riprovare
    return false;
  }
  size_ += static_cast<uint32_t>(used);
  tailDirty_ = false;
  state_ = EnergyLogState::Ready;
  ++saved_;
  return true;
}
