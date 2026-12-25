#include "TripRecorder.h"

void TripRecorder::update(uint32_t nowMs, bool gpsFresh, int32_t speedMmS, const Moment& now) {
  const uint32_t haltMs = tracker_.haltMs();
  switch (tracker_.update(nowMs, gpsFresh, speedMmS)) {
    case TripTracker::Event::None: break;
    case TripTracker::Event::Departed:
      // I minuti servono solo se manca l'ora: di solito si ricavano rileggendo.
      check(diary_.depart(now, haltMs ? (nowMs - haltMs) / 60000 : 0));
      break;
    case TripTracker::Event::Stopped: {
      Moment moment = now;  // la sosta e' iniziata qualche minuto fa
      const uint32_t ago = (nowMs - tracker_.haltMs()) / 1000;
      if (moment.utcSeconds > ago) moment.utcSeconds -= ago;
      check(diary_.addStop(moment));
      break;
    }
    case TripTracker::Event::TripEnded: check(diary_.endTripAtStop()); break;
  }
}
