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
  if (!SD.exists("/scbb")) SD.mkdir("/scbb");
  return true;
}

bool SdCard::exists(const char* name) { return mounted_ && SD.exists(name); }

bool SdCard::append(const char* name, const char* data, size_t length) {
  if (!mounted_) return false;
  File file = SD.open(name, FILE_APPEND);
  if (!file) {
    mounted_ = false;  // scheda tolta: si ritenta aprendo il menu
    LOG("ERR", "diario non scrivibile");
    return false;
  }
  const size_t before = file.size();
  const bool written = file.write(reinterpret_cast<const uint8_t*>(data), length) == length;
  file.close();  // scrive davvero su scheda
  // La verifica rilegge la dimensione: write() da solo non basta a dire "salvato".
  File check = SD.open(name, FILE_READ);
  const bool ok = written && check && check.size() == before + length;
  if (check) check.close();
  if (!ok) LOG("ERR", "scrittura del diario non confermata");
  return ok;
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
