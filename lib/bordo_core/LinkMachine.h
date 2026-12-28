// Che cosa fare dopo ogni esito: cercare, collegarsi, leggere o aspettare.
// Solo decisioni, nessun hardware: il task BLE esegue, i test simulano.
#pragma once
#include <stdint.h>

#include "LinkLogic.h"

class LinkMachine {
 public:
  enum class Step : uint8_t { Scan, Connect, Read, Wait };

  LinkMachine() : step_(Step::Scan), waitMs_(0), failures_(0) {}

  Step step() const { return step_; }
  uint32_t waitMs() const { return waitMs_; }
  // Tentativi falliti di fila, azzerati dal primo dato valido.
  uint16_t failures() const { return failures_; }

  void onScanned(bool found);
  void onConnected(bool ok);
  void onData();
  void onLinkEnded();
  void onWaited();

 private:
  void fail();
  Step step_;
  uint32_t waitMs_;
  uint16_t failures_;
  Backoff backoff_;
};
