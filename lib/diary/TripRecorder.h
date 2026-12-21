// Trasforma partenze e soste in righe di diario, anche a cavallo di uno
// spegnimento durante la sosta.
#pragma once
#include "Diary.h"
#include "TripTracker.h"

class TripRecorder {
 public:
  explicit TripRecorder(Diary& diary, const TripSettings& settings = kDefaultTripSettings)
      : diary_(diary), settings_(settings), tracker_(settings), lost_(0) {}
  // Da chiamare dopo aver riletto il diario.
  void begin() { tracker_.resume(diary_.openStop() != nullptr); }
  // now: ora, posizione e chilometri di questo istante.
  void update(uint32_t nowMs, bool gpsFresh, int32_t speedMmS, const Moment& now);
  uint32_t lostEvents() const { return lost_; }  // non salvati

 private:
  uint32_t stopMinutes(const Stop& stop, uint32_t nowMs, const Moment& now) const;
  void check(uint32_t id) { lost_ += id == 0 ? 1 : 0; }
  Diary& diary_;
  TripSettings settings_;
  TripTracker tracker_;
  uint32_t lost_;
};
