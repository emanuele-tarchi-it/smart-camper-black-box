// Annota partenze e soste nel diario. Non rilegge nulla: funziona anche a
// cavallo di uno spegnimento.
#pragma once
#include "DiaryWriter.h"
#include "TripTracker.h"

class TripRecorder {
 public:
  explicit TripRecorder(DiaryWriter& diary, const TripSettings& settings = kDefaultTripSettings)
      : diary_(diary), tracker_(settings), lost_(0) {}
  // now: ora, posizione e chilometri di questo istante.
  void update(uint32_t nowMs, bool gpsFresh, int32_t speedMmS, const Moment& now);
  uint32_t lostEvents() const { return lost_; }  // non salvati

 private:
  void check(uint32_t id) { lost_ += id == 0 ? 1 : 0; }
  DiaryWriter& diary_;
  TripTracker tracker_;
  uint32_t lost_;
};
