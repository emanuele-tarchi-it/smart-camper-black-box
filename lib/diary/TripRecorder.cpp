#include "TripRecorder.h"

uint32_t TripRecorder::stopMinutes(const Stop& stop, uint32_t nowMs, const Moment& now) const {
  if (stop.moment.utcSeconds && now.utcSeconds > stop.moment.utcSeconds) {
    return (now.utcSeconds - stop.moment.utcSeconds) / 60;
  }
  // Senza ora vale il tempo dall'inizio della sosta, se e' iniziata da accesi.
  return tracker_.haltMs() ? (nowMs - tracker_.haltMs()) / 60000 : 0;
}

void TripRecorder::update(uint32_t nowMs, bool gpsFresh, int32_t speedMmS, const Moment& now) {
  switch (tracker_.update(nowMs, gpsFresh, speedMmS)) {
    case TripTracker::Event::None: break;
    case TripTracker::Event::Departed: {
      const Stop* open = diary_.openStop();
      if (open != nullptr) {
        const Stop stop = *open;
        const uint32_t minutes = stopMinutes(stop, nowMs, now);
        check(diary_.endStop(stop.id, minutes));
        // Spento durante una sosta lunga: il viaggio era finito li'.
        if (diary_.trip().open && minutes >= settings_.tripEndMs / 60000) check(diary_.endTrip(stop.moment));
      }
      if (!diary_.trip().open) check(diary_.startTrip(now));
      break;
    }
    case TripTracker::Event::Stopped: {
      Moment moment = now;  // la sosta e' iniziata qualche minuto fa
      const uint32_t ago = (nowMs - tracker_.haltMs()) / 1000;
      if (moment.utcSeconds > ago) moment.utcSeconds -= ago;
      check(diary_.addStop(moment));
      break;
    }
    case TripTracker::Event::TripEnded: {
      const Stop* stop = diary_.openStop();
      if (diary_.trip().open) check(diary_.endTrip(stop != nullptr ? stop->moment : now));
      break;
    }
  }
}
