// Riconosce partenze, soste e fine viaggio dalla velocita'. Senza GPS valido
// non decide nulla: una galleria non e' una sosta.
#pragma once
#include <stdint.h>

struct TripSettings {
  int32_t departMmS;       // velocita' che conta come movimento
  uint32_t departMs;       // per quanto tempo
  int32_t haltMmS;         // sotto, il camper e' fermo
  uint32_t stopMs;         // fermo da tanto: e' una sosta
  uint32_t tripEndMs;      // fermo da tantissimo: il viaggio e' finito
};
extern const TripSettings kDefaultTripSettings;

class TripTracker {
 public:
  enum class Event : uint8_t { None, Departed, Stopped, TripEnded };
  explicit TripTracker(const TripSettings& settings = kDefaultTripSettings)
      : settings_(settings), phase_(Phase::Unknown), candidateMs_(0), haltMs_(0), candidate_(false) {}

  // Dopo un riavvio: true se nel diario c'e' una sosta ancora aperta.
  void resume(bool stopped) { phase_ = stopped ? Phase::Stopped : Phase::Unknown; }
  Event update(uint32_t nowMs, bool gpsFresh, int32_t speedMmS);
  // Quando e' iniziata la sosta appena segnalata con Stopped.
  uint32_t haltMs() const { return haltMs_; }

 private:
  enum class Phase : uint8_t { Unknown, Driving, Stopped, Ended };
  TripSettings settings_;
  Phase phase_;
  uint32_t candidateMs_;
  uint32_t haltMs_;
  bool candidate_;
};
