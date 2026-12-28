#include "LinkLogic.h"

#include <ctype.h>
#include <string.h>

namespace {

void trim(const char*& begin, size_t& length) {
  length = strlen(begin);
  while (length > 0 && isspace(static_cast<unsigned char>(*begin))) {
    ++begin;
    --length;
  }
  while (length > 0 && isspace(static_cast<unsigned char>(begin[length - 1]))) --length;
}

bool sameName(const char* a, const char* b) {
  size_t lengthA = 0;
  size_t lengthB = 0;
  trim(a, lengthA);
  trim(b, lengthB);
  if (lengthA != lengthB || lengthA == 0) return false;
  for (size_t i = 0; i < lengthA; ++i) {
    if (toupper(static_cast<unsigned char>(a[i])) != toupper(static_cast<unsigned char>(b[i]))) return false;
  }
  return true;
}

}  // namespace

DeviceMatch matchDevice(const char* name, bool advertisesFf00, const char* wantedName) {
  if (sameName(name, wantedName)) return DeviceMatch::Name;
  return advertisesFf00 ? DeviceMatch::ServiceOnly : DeviceMatch::None;
}

void PollScheduler::begin(uint32_t nowMs) {
  waiting_ = false;
  waitingFor_ = jbd::Request::BasicInfo;
  sentMs_ = nowMs;
  basicSent_ = false;
  basicSentMs_ = nowMs;
  lastBasicOkMs_ = nowMs;
  cellsSent_ = false;
  cellsSentMs_ = nowMs;
  cellsAllowed_ = false;
  missed_ = 0;
}

PollScheduler::Action PollScheduler::next(uint32_t nowMs) {
  if (nowMs - lastBasicOkMs_ >= timing_.dataTimeoutMs) return Action::LinkTimeout;
  if (waiting_) {
    if (nowMs - sentMs_ < timing_.responseTimeoutMs) return Action::None;
    waiting_ = false;
    ++missed_;
  }
  if (cellsAllowed_ && (!cellsSent_ || nowMs - cellsSentMs_ >= timing_.cellsPeriodMs)) {
    cellsAllowed_ = false;
    cellsSent_ = true;
    cellsSentMs_ = nowMs;
    waiting_ = true;
    waitingFor_ = jbd::Request::CellVoltages;
    sentMs_ = nowMs;
    return Action::SendCells;
  }
  if (!basicSent_ || nowMs - basicSentMs_ >= timing_.basicPeriodMs) {
    basicSent_ = true;
    basicSentMs_ = nowMs;
    waiting_ = true;
    waitingFor_ = jbd::Request::BasicInfo;
    sentMs_ = nowMs;
    cellsAllowed_ = false;
    return Action::SendBasic;
  }
  return Action::None;
}

void PollScheduler::onResponse(jbd::Request request, uint32_t nowMs) {
  if (request == jbd::Request::BasicInfo) {
    lastBasicOkMs_ = nowMs;
    cellsAllowed_ = true;  // le celle si chiedono solo dopo un 0x03 riuscito
  }
  if (waiting_ && request == waitingFor_) waiting_ = false;
}

uint32_t Backoff::nextMs() {
  static const uint32_t kSteps[] = {2000, 4000, 8000, 15000};
  const uint32_t value = kSteps[step_];
  if (step_ < 3) ++step_;
  return value;
}

bool LogThrottle::allow(uint32_t nowMs) {
  if (passed_ < burst_) {
    ++passed_;
    lastMs_ = nowMs;
    return true;
  }
  if (nowMs - lastMs_ >= periodMs_) {
    lastMs_ = nowMs;
    return true;
  }
  ++suppressed_;
  return false;
}

uint32_t LogThrottle::takeSuppressed() {
  const uint32_t value = suppressed_;
  suppressed_ = 0;
  return value;
}
