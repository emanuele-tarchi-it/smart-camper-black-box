// Chiavi del diario nella memoria interna (NVS). Il codice di recupero c'e' solo
// cifrato; che cosa protegge e che cosa no: docs/m3-privacy.md
#pragma once
#include <Preferences.h>

#include "Vault.h"

class NvsKeyStore : public KeyStore {
 public:
  Status load(uint8_t (&bytes)[kKeyRecordSize]) override;
  bool save(const uint8_t (&bytes)[kKeyRecordSize]) override;
  uint32_t lastNumber() override { return preferences_.getULong("num", 0); }
  bool saveLastNumber(uint32_t number) override { return preferences_.putULong("num", number) == 4; }
  uint8_t failures() override { return preferences_.getUChar("err", 0); }
  bool saveFailures(uint8_t count) override { return preferences_.putUChar("err", count) == 1; }

 private:
  Preferences preferences_;
};
