// Fotografia dello stato, passata per copia dal task BLE all'interfaccia.
#pragma once
#include <stdint.h>

#include "JbdProtocol.h"

enum class LinkState : uint8_t {
  Scanning,
  Found,
  Connecting,
  WaitingData,
  Connected,
  Disconnected,  // appena perso: detail dice perche'
  Retrying       // in attesa: retryAtMs dice quando riprova
};

struct BmsSnapshot {
  LinkState state;
  char detail[40];
  uint32_t retryAtMs;
  uint16_t failures;       // tentativi falliti di fila
  uint8_t sameNameCount;    // piu' di 1: ci sono BMS omonimi in zona
  bool hasBasic;
  uint32_t basicMs;
  jbd::BasicInfo basic;
  bool hasCells;
  uint32_t cellsMs;
  jbd::CellVoltages cells;
};
