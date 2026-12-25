#include "GpsView.h"

#include <stdio.h>

namespace {
const uint32_t kFreshMs = 3000;
const int32_t kMovingMmS = 1389;  // 5 km/h
}  // namespace

bool gpsFresh(const GpsView& gps, uint32_t nowMs) { return gps.everFixed && nowMs - gps.fixMs <= kFreshMs; }

bool gpsMoving(const GpsView& gps, uint32_t nowMs) { return gpsFresh(gps, nowMs) && gps.speedMmS >= kMovingMmS; }

StatusView gpsStatus(const GpsView& gps, uint32_t nowMs) {
  StatusView view;
  const char* title = "GPS OK";
  view.health = Health::Good;
  if (!gps.enabled) {
    title = "GPS SPENTO";
    view.health = Health::Busy;
  } else if (!gps.receiving) {
    title = "GPS ASSENTE";
    view.health = Health::Bad;
  } else if (!gpsFresh(gps, nowMs)) {
    title = gps.everFixed ? "SEGNALE PERSO" : "CERCO SATELLITI";
    view.health = Health::Busy;
  }
  snprintf(view.title, sizeof(view.title), "%s", title);
  return view;
}

void formatDegrees(char* out, size_t size, int32_t valueE7, char positive, char negative) {
  const uint32_t magnitude = valueE7 < 0 ? 0u - static_cast<uint32_t>(valueE7) : static_cast<uint32_t>(valueE7);
  const unsigned long rounded = (magnitude + 50) / 100;  // cinque decimali: circa 1 m
  snprintf(out, size, "%lu.%05lu %c", rounded / 100000, rounded % 100000, valueE7 < 0 ? negative : positive);
}

void formatUtcTime(char* out, size_t size, uint32_t utcSeconds) {
  const unsigned minutes = static_cast<unsigned>(utcSeconds / 60 % 1440);
  snprintf(out, size, "%02u:%02u UTC", minutes / 60, minutes % 60);
}
