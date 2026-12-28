#include "OdometerStore.h"

#include <Preferences.h>

#include "Log.h"

static Preferences preferences;

void OdometerStore::begin(Odometer& odometer) {
  uint8_t bytes[Odometer::kStoredSize];
  if (!preferences.begin("scbb", false)) {
    LOG("ODO", "memoria interna non disponibile");
    return;
  }
  const size_t size = preferences.getBytesLength("odo");
  if (size == 0) {
    LOG("ODO", "nessun valore salvato");
  } else if (preferences.getBytes("odo", bytes, sizeof(bytes)) == sizeof(bytes) && odometer.load(bytes, sizeof(bytes))) {
    LOG("ODO", "ripreso il valore salvato");
  } else {
    LOG("ERR", "odometro salvato non valido: va reinserito");
  }
  savedMetres_ = odometer.metres();
}

void OdometerStore::poll(const Odometer& odometer, bool moving) {
  if (moving) lastMoveMs_ = millis();
  const double unsaved = odometer.metres() - savedMetres_;
  if (unsaved >= 1000 || (unsaved >= 50 && millis() - lastMoveMs_ >= 60000)) save(odometer);
}

void OdometerStore::save(const Odometer& odometer) {
  uint8_t bytes[Odometer::kStoredSize];
  odometer.store(bytes);
  if (preferences.putBytes("odo", bytes, sizeof(bytes)) != sizeof(bytes)) LOG("ERR", "salvataggio odometro fallito");
  savedMetres_ = odometer.metres();  // anche se fallisce: si riprova al prossimo chilometro
}
