// Annota nel diario le partenze e le soste decise da MotionTracker, lo stesso
// stato che muove l'odometro: non ha regole proprie sulla velocita'.
// Non rilegge nulla: funziona anche a cavallo di uno spegnimento.
#pragma once
#include "DiaryWriter.h"
#include "MotionTracker.h"

const uint32_t kTripEndMs = 14400000;  // sosta di 4 ore: il viaggio e' finito

class TripRecorder {
 public:
  explicit TripRecorder(DiaryWriter& diary)
      : diary_(diary), departures_(0), stops_(0), stopped_(false), tripOpen_(false), parkedMetres_(0), lost_(0) {}
  // Da chiamare a ogni giro, dopo l'odometro. now: ora, posizione e chilometri
  // di questo istante. enabled = false: prima dell'attivazione del diario.
  // Cio' che succede allora non viene annotato, nemmeno dopo.
  void update(uint32_t nowMs, const MotionTracker& motion, const Moment& now, bool enabled);
  uint32_t lostEvents() const { return lost_; }  // non salvati

 private:
  void check(uint32_t id) { lost_ += id == 0 ? 1 : 0; }
  DiaryWriter& diary_;
  uint32_t departures_, stops_;  // gia' visti
  bool stopped_;                 // l'ultima sosta e' di questa accensione
  bool tripOpen_;                // sosta annotata, fine viaggio non ancora
  uint32_t parkedMetres_;        // odometro da fermi
  uint32_t lost_;
};
