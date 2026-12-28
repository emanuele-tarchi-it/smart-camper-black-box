// File del registro energia sulla microSD. Vede solo righe gia' cifrate.
#pragma once
#include "EnergyLog.h"
#include "SdCard.h"

class EnergyCard : public EnergyFiles {
 public:
  explicit EnergyCard(SdCard& card) : card_(card) {}
  bool size(const char* name, uint32_t& bytes) override;
  bool read(const char* name, uint32_t offset, char* out, size_t length) override;
  bool append(const char* name, const char* data, size_t length) override { return card_.append(name, data, length); }

 private:
  SdCard& card_;
};
