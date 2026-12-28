#include "NvsKeyStore.h"

KeyStore::Status NvsKeyStore::load(uint8_t (&bytes)[kWriteKeysSize]) {
  if (!preferences_.begin("scbbdia", false)) return Status::Error;
  if (!preferences_.isKey("keys")) return Status::Missing;
  return preferences_.getBytes("keys", bytes, sizeof(bytes)) == sizeof(bytes) ? Status::Found : Status::Error;
}

bool NvsKeyStore::save(const uint8_t (&bytes)[kWriteKeysSize]) {
  return preferences_.putBytes("keys", bytes, sizeof(bytes)) == sizeof(bytes);
}
