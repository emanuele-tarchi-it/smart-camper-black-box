#include "EnergyCard.h"

bool EnergyCard::size(const char* name, uint32_t& bytes) {
  bytes = 0;
  if (!card_.mounted()) return false;
  if (!SD.exists(name)) return true;
  File file = SD.open(name, FILE_READ);
  if (!file) return false;
  bytes = file.size();
  file.close();
  return true;
}

bool EnergyCard::read(const char* name, uint32_t offset, char* out, size_t length) {
  if (!card_.mounted()) return false;
  File file = SD.open(name, FILE_READ);
  if (!file) return false;
  const bool ok = file.seek(offset) && file.read(reinterpret_cast<uint8_t*>(out), length) == length;
  file.close();
  return ok;
}
