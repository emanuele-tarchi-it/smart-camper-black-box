// Chiavi Instant Readout nella memoria interna (NVS). NON sono protette: chi ha
// in mano il M5Stack puo' leggerle con un cavo. Permettono solo di leggere i
// valori trasmessi, non di comandare. Vedi docs/victron.md
#pragma once
#include "VictronWatch.h"

class NvsVictronKeys : public victron::KeyStorage {
 public:
  explicit NvsVictronKeys(const char* space) : space_(space) {}
  bool load(victron::Slot slot, uint8_t (&key)[victron::kKeySize]) override;
  bool save(victron::Slot slot, const uint8_t (&key)[victron::kKeySize]) override;
  bool remove(victron::Slot slot) override;

 private:
  const char* space_;
};
