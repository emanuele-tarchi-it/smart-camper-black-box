#include "StationCard.h"

namespace {
const char kStationsFile[] = "/scbb/distributori.scbf";  // lo scrive tools/fuel_stations.py
}

bool StationCard::openFile() {
  if (!SD.exists(kStationsFile)) return false;
  file_ = SD.open(kStationsFile, FILE_READ);
  if (!file_) return false;
  size_ = file_.size();
  return true;
}

bool StationCard::open() {
  close();
  if (card_.mounted() && openFile()) return true;
  // Scheda tolta e rimessa: per ritrovarla va rimontata.
  return card_.mount() && openFile();
}

void StationCard::close() {
  if (file_) file_.close();
  size_ = 0;
}

bool StationCard::read(uint32_t offset, uint8_t* out, size_t length) {
  if (!file_ || (file_.position() != offset && !file_.seek(offset))) return false;
  return file_.read(out, length) == length;
}
