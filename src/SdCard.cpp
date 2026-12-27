#include "SdCard.h"

#include <SPI.h>

#include "Config.h"
#include "Log.h"

bool SdCard::mount() {
  if (file_) file_.close();
  SD.end();
  mounted_ = SD.begin(config::kSdCsPin, SPI, config::kSdHz) && SD.cardType() != CARD_NONE;
  if (!mounted_) {
    LOG("SD", "microSD assente o non leggibile");
    return false;
  }
  if (!SD.exists("/scbb") && !SD.mkdir("/scbb")) LOG("ERR", "microSD: cartella non creata");
  return true;
}

bool SdCard::exists(const char* name) { return mounted_ && SD.exists(name); }

// Un file che manca misura 0. false = c'e' ma non si legge.
bool SdCard::sizeOf(const char* name, size_t& size) {
  size = 0;
  if (!SD.exists(name)) return true;
  File file = SD.open(name, FILE_READ);
  if (!file) return false;
  size = file.size();
  file.close();
  return true;
}

bool SdCard::append(const char* name, const char* data, size_t length) {
  if (!mounted_) return false;
  // La dimensione va letta PRIMA di aprire in aggiunta: in Arduino-ESP32 2.0.17
  // size() di un file appena creato restituisce memoria non inizializzata.
  size_t before = 0;
  if (!sizeOf(name, before)) {
    LOG("ERR", "microSD: file del diario non leggibile");
    return false;
  }
  File file = SD.open(name, FILE_APPEND);
  if (!file) {
    mounted_ = false;  // scheda tolta: si ritenta aprendo il menu
    LOG("ERR", "microSD: file del diario non apribile in scrittura");
    return false;
  }
  const size_t written = file.write(reinterpret_cast<const uint8_t*>(data), length);
  file.close();  // scrive davvero su scheda
  if (written != length) {
    LOG("ERR", "microSD: scritti %u byte su %u", static_cast<unsigned>(written), static_cast<unsigned>(length));
    return false;
  }
  // La verifica rilegge la dimensione: write() da solo non basta a dire "salvato".
  size_t after = 0;
  if (!sizeOf(name, after) || after != before + length) {
    LOG("ERR", "microSD: dimensione %u, attesa %u", static_cast<unsigned>(after), static_cast<unsigned>(before + length));
    return false;
  }
  return true;
}

bool SdCard::open(const char* name) {
  if (!mounted_) return false;
  file_ = SD.open(name, FILE_READ);
  return static_cast<bool>(file_);
}

int SdCard::read(char* data, size_t size) {
  const size_t left = file_ ? file_.size() - file_.position() : 0;
  if (left == 0) return file_ ? 0 : -1;
  const size_t count = file_.readBytes(data, left < size ? left : size);
  return count > 0 ? static_cast<int>(count) : -1;
}

void SdCard::close() {
  if (file_) file_.close();
}

bool SdCard::remove(const char* name) { return mounted_ && SD.remove(name); }
