#include "DiaryWriter.h"

#include <stdio.h>
#include <string.h>

namespace {
void appendMoment(char* out, size_t size, const Moment& m) {
  size_t used = strlen(out);
  if (m.hasPosition) {
    snprintf(out + used, size - used, ";p=%ld,%ld", static_cast<long>(m.position.latE7),
             static_cast<long>(m.position.lonE7));
    used = strlen(out);
  }
  if (m.odometerMetres > 0) snprintf(out + used, size - used, ";o=%lu", static_cast<unsigned long>(m.odometerMetres));
}
}  // namespace

// body: "<utc>;<tipo>[;chiave=valore...]"
uint32_t DiaryWriter::write(const char* body) {
  char text[kMaxDiaryText];
  const uint32_t number = sink_.nextNumber();
  const int length = snprintf(text, sizeof(text), "S1;%lu;%s", static_cast<unsigned long>(number), body);
  if (length < 0 || static_cast<size_t>(length) >= sizeof(text)) return 0;
  return sink_.append(number, text, static_cast<size_t>(length)) ? number : 0;
}

uint32_t DiaryWriter::depart(const Moment& moment, uint32_t stopMinutes) {
  char body[128];
  snprintf(body, sizeof(body), "%lu;DP", static_cast<unsigned long>(moment.utcSeconds));
  if (stopMinutes > 0) {
    const size_t used = strlen(body);
    snprintf(body + used, sizeof(body) - used, ";m=%lu", static_cast<unsigned long>(stopMinutes));
  }
  appendMoment(body, sizeof(body), moment);
  return write(body);
}

uint32_t DiaryWriter::addStop(const Moment& moment) {
  char body[128];
  snprintf(body, sizeof(body), "%lu;ST", static_cast<unsigned long>(moment.utcSeconds));
  appendMoment(body, sizeof(body), moment);
  return write(body);
}

uint32_t DiaryWriter::endTripAtStop() { return write("0;TE"); }

uint32_t DiaryWriter::markLoss() { return write("0;GP"); }

uint32_t DiaryWriter::addRefuel(const Moment& moment) {
  char body[128];
  snprintf(body, sizeof(body), "%lu;RF", static_cast<unsigned long>(moment.utcSeconds));
  appendMoment(body, sizeof(body), moment);
  return write(body);
}

uint32_t DiaryWriter::completeRefuel(uint32_t refuel, const RefuelDetails& d) {
  if (refuel == 0 || (!d.centilitres && !d.costCents && !d.odometerKm && d.fullTank < 0)) return 0;
  char body[128];
  snprintf(body, sizeof(body), "0;RD;r=%lu", static_cast<unsigned long>(refuel));
  const uint32_t values[] = {d.centilitres, d.costCents, d.odometerKm};
  const char keys[] = {'l', 'c', 'k'};
  for (int i = 0; i < 3; ++i) {
    if (values[i] == 0) continue;
    const size_t used = strlen(body);
    snprintf(body + used, sizeof(body) - used, ";%c=%lu", keys[i], static_cast<unsigned long>(values[i]));
  }
  if (d.fullTank >= 0) {
    const size_t used = strlen(body);
    snprintf(body + used, sizeof(body) - used, ";f=%d", d.fullTank ? 1 : 0);
  }
  return write(body);
}

Moment backdated(const Moment& now, uint32_t nowMs, uint32_t thenMs, const GeoPoint& where) {
  Moment moment = now;
  const uint32_t ago = (nowMs - thenMs) / 1000;
  moment.utcSeconds = now.utcSeconds > ago ? now.utcSeconds - ago : 0;
  moment.hasPosition = true;
  moment.position = where;
  return moment;
}
