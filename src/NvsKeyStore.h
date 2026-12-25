// Chiavi per SCRIVERE il diario, nella memoria interna (NVS). Non bastano per
// leggerlo e il codice di recupero non c'e' in nessuna forma: docs/m3-privacy.md
#pragma once
#include <Preferences.h>

#include "Vault.h"

class NvsKeyStore : public KeyStore {
 public:
  Status load(uint8_t (&bytes)[kWriteKeysSize]) override;
  bool save(const uint8_t (&bytes)[kWriteKeysSize]) override;
  uint32_t lastNumber() override { return preferences_.getULong("num", 0); }
  bool saveLastNumber(uint32_t number) override { return preferences_.putULong("num", number) == 4; }
  uint32_t pendingRefuel() override { return preferences_.getULong("refuel", 0); }
  bool savePendingRefuel(uint32_t number) override { return preferences_.putULong("refuel", number) == 4; }

 private:
  Preferences preferences_;
};
