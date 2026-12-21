#include "SdDiary.h"

#include <SD.h>
#include <SPI.h>

#include "Config.h"
#include "Log.h"

namespace {
const char kFolder[] = "/scbb";
const char kFile[] = "/scbb/diario.txt";
}  // namespace

bool SdDiary::begin(Diary& diary) {
  SD.end();
  mounted_ = SD.begin(config::kSdCsPin, SPI, config::kSdHz) && SD.cardType() != CARD_NONE;
  if (!mounted_) {
    LOG("SD", "microSD assente o non leggibile");
    return false;
  }
  if (!SD.exists(kFolder)) SD.mkdir(kFolder);
  const uint32_t start = millis();
  diary.beginLoad();
  if (SD.exists(kFile)) {
    File file = SD.open(kFile, FILE_READ);
    if (!file) {
      // Mai scrivere in un diario che non si riesce a rileggere.
      mounted_ = false;
      LOG("ERR", "diario presente ma non leggibile");
      return false;
    }
    static char buffer[512];
    size_t left = file.size();
    while (left > 0) {
      const size_t count = file.readBytes(buffer, left < sizeof(buffer) ? left : sizeof(buffer));
      if (count == 0) break;
      diary.load(buffer, count);
      left -= count;
    }
    file.close();
    if (left > 0) {
      mounted_ = false;
      LOG("ERR", "lettura del diario interrotta");
      return false;
    }
  }
  diary.finishLoad();
  LOG("SD", "diario letto in %lu ms: %lu righe, %lu scartate, %u rifornimenti da completare", millis() - start,
      static_cast<unsigned long>(diary.goodLines()), static_cast<unsigned long>(diary.badLines()),
      static_cast<unsigned>(diary.pendingCount()));
  return true;
}

bool SdDiary::append(const char* data, size_t length) {
  if (!mounted_) return false;
  File file = SD.open(kFile, FILE_APPEND);
  if (!file) {
    mounted_ = false;  // scheda tolta: si ritenta riaprendo il menu
    LOG("ERR", "diario non scrivibile");
    return false;
  }
  const size_t before = file.size();
  const bool written = file.write(reinterpret_cast<const uint8_t*>(data), length) == length;
  file.close();  // scrive davvero su scheda
  // La verifica rilegge la dimensione: write() da solo non basta a dire "salvato".
  File check = SD.open(kFile, FILE_READ);
  const bool ok = written && check && check.size() == before + length;
  if (check) check.close();
  if (!ok) LOG("ERR", "scrittura del diario non confermata");
  return ok;
}
