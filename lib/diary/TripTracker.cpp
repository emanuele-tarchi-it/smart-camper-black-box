#include "TripTracker.h"

const TripSettings kDefaultTripSettings = {
    2778,      // 10 km/h
    15000,     // 15 s
    833,       // 3 km/h
    300000,    // 5 minuti
    14400000,  // 4 ore
};

TripTracker::Event TripTracker::update(uint32_t nowMs, bool gpsFresh, int32_t speedMmS) {
  if (!gpsFresh) {
    candidate_ = false;
    // Una sosta gia' riconosciuta continua anche al coperto.
  } else if (phase_ == Phase::Driving) {
    if (speedMmS >= settings_.haltMmS) {
      candidate_ = false;
    } else if (!candidate_) {
      candidate_ = true;
      candidateMs_ = nowMs;
    } else if (nowMs - candidateMs_ >= settings_.stopMs) {
      candidate_ = false;
      haltMs_ = candidateMs_;
      phase_ = Phase::Stopped;
      return Event::Stopped;
    }
  } else {
    if (speedMmS < settings_.departMmS) {
      candidate_ = false;
    } else if (!candidate_) {
      candidate_ = true;
      candidateMs_ = nowMs;
    } else if (nowMs - candidateMs_ >= settings_.departMs) {
      candidate_ = false;
      phase_ = Phase::Driving;
      return Event::Departed;
    }
  }
  if (phase_ == Phase::Stopped && haltMs_ != 0 && nowMs - haltMs_ >= settings_.tripEndMs) {
    phase_ = Phase::Ended;
    return Event::TripEnded;
  }
  return Event::None;
}
