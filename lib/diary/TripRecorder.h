// Annota partenze e soste nel diario. Non legge nulla: funziona anche con il
// diario bloccato e a cavallo di uno spegnimento.
#pragma once
#include "Diary.h"
#include "TripTracker.h"

class TripRecorder {
 public:
  explicit TripRecorder(Diary& diary, const TripSettings& settings = kDefaultTripSettings)
      : diary_(diary), tracker_(settings), lost_(0) {}
  // now: ora, posizione e chilometri di questo istante.
  void update(uint32_t nowMs, bool gpsFresh, int32_t speedMmS, const Moment& now);
  uint32_t lostEvents() const { return lost_; }  // non salvati

 private:
  void check(uint32_t id) { lost_ += id == 0 ? 1 : 0; }
  Diary& diary_;
  TripTracker tracker_;
  uint32_t lost_;
};
