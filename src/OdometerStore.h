// Conserva l'odometro nella memoria interna (NVS) del M5Stack.
#pragma once
#include "Odometer.h"

class OdometerStore {
 public:
  OdometerStore() : savedMetres_(0), lastMoveMs_(0) {}
  void begin(Odometer& odometer);
  // Salva ogni chilometro, o dopo un minuto da fermi se c'e' qualcosa di nuovo.
  void poll(const Odometer& odometer, bool moving);
  void save(const Odometer& odometer);

 private:
  double savedMetres_;
  uint32_t lastMoveMs_;
};
