#include "NvsKeyStore.h"

KeyStore::Status NvsKeyStore::load(uint8_t (&bytes)[kKeyRecordSize]) {
  if (!preferences_.begin("scbbkey", false)) return Status::Error;
  if (!preferences_.isKey("rec")) return Status::Missing;
  return preferences_.getBytes("rec", bytes, sizeof(bytes)) == sizeof(bytes) ? Status::Found : Status::Error;
}

bool NvsKeyStore::save(const uint8_t (&bytes)[kKeyRecordSize]) {
  return preferences_.putBytes("rec", bytes, sizeof(bytes)) == sizeof(bytes);
}
