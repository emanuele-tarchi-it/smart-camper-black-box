#include "StationFinder.h"

#include <stdio.h>
#include <string.h>

// Lascia il file aperto solo se restituisce true.
bool StationFinder::openVerified() {
  if (!source_.open()) {
    state_ = StationFile::Missing;
    verified_ = false;
    return false;
  }
  bool good = source_.size() <= kMaxFileSize && index_.open();
  if (good && !(verified_ && verifiedCrc_ == index_.bodyCrc() && verifiedSize_ == source_.size())) {
    good = index_.verifyBody();
  }
  verified_ = good;
  state_ = good ? StationFile::Ready : StationFile::Damaged;
  if (good) {
    verifiedCrc_ = index_.bodyCrc();
    verifiedSize_ = source_.size();
  } else {
    source_.close();
  }
  return good;
}

bool StationFinder::check() {
  verified_ = false;
  if (!openVerified()) return false;
  source_.close();
  return true;
}

double StationFinder::nearestMetres(const GeoPoint& point, double maxMetres) {
  if (!openVerified()) return -1;
  const double metres = index_.nearestMetres(point, maxMetres);
  source_.close();
  if (!index_.failed()) return metres;
  state_ = StationFile::Damaged;  // letto prima, non piu' adesso
  verified_ = false;
  return -1;
}

void splitAttribution(const char* text, char (&first)[40], char (&second)[40]) {
  size_t cut = strlen(text);
  if (cut >= sizeof(first)) {
    cut = sizeof(first) - 1;
    while (cut > 0 && text[cut] != ' ') --cut;
    if (cut == 0) cut = sizeof(first) - 1;
  }
  memcpy(first, text, cut);
  first[cut] = '\0';
  text += cut;
  while (*text == ' ') ++text;
  snprintf(second, sizeof(second), "%s", text);
}
