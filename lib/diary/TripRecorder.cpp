#include "TripRecorder.h"

namespace {
// Lo stesso fatto, riportato a quando e dove e' iniziato davvero.
Moment backdated(const Moment& now, uint32_t nowMs, uint32_t thenMs, const GeoPoint& where) {
  Moment moment = now;
  const uint32_t ago = (nowMs - thenMs) / 1000;
  moment.utcSeconds = now.utcSeconds > ago ? now.utcSeconds - ago : 0;
  moment.hasPosition = true;
  moment.position = where;
  return moment;
}
}  // namespace

void TripRecorder::update(uint32_t nowMs, const MotionTracker& motion, const Moment& now, bool enabled) {
  const MotionDiagnostics& seen = motion.diagnostics();
  const bool departed = seen.departures != departures_;
  const bool halted = seen.stops != stops_;
  departures_ = seen.departures;
  stops_ = seen.stops;
  const Motion state = motion.state();
  if (!enabled) {
    stopped_ = tripOpen_ = false;
  } else if (departed) {
    // Alla conferma l'odometro ha gia' ricevuto i primi metri: qui vale prima.
    Moment moment = backdated(now, nowMs, motion.departedMs(), motion.departedPoint());
    if (now.odometerMetres != 0 && parkedMetres_ != 0) moment.odometerMetres = parkedMetres_;
    // I minuti servono solo se manca l'ora: di solito si ricavano rileggendo.
    check(diary_.depart(moment, stopped_ ? (motion.departedMs() - motion.haltMs()) / 60000 : 0));
    stopped_ = tripOpen_ = false;
  } else if (halted) {
    // Da quando si e' fermi l'odometro non e' cambiato.
    check(diary_.addStop(backdated(now, nowMs, motion.haltMs(), motion.haltPoint())));
    stopped_ = tripOpen_ = true;
  } else if (tripOpen_ && state == Motion::Parked && nowMs - motion.haltMs() >= kTripEndMs) {
    tripOpen_ = false;
    check(diary_.endTripAtStop());
  }
  if (state == Motion::Parked || state == Motion::MaybeDeparting) parkedMetres_ = now.odometerMetres;
}
