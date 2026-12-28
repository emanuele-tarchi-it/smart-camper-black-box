#include "GpsView.h"

#include <stdio.h>

#include "LocalTime.h"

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

void formatLocalTime(char* out, size_t size, uint32_t utcSeconds, bool automaticSummerTime) {
  const LocalTime local = italianTime(utcSeconds, automaticSummerTime);
  const unsigned minutes = static_cast<unsigned>(local.seconds / 60 % 1440);
  snprintf(out, size, "%02u:%02u %s", minutes / 60, minutes % 60, local.summer ? "legale" : "solare");
}

void formatClock(char* out, size_t size, uint32_t utcSeconds, bool automaticSummerTime) {
  const unsigned minutes = static_cast<unsigned>(italianTime(utcSeconds, automaticSummerTime).seconds / 60 % 1440);
  snprintf(out, size, "%02u:%02u", minutes / 60, minutes % 60);
}

void formatDate(char* out, size_t size, uint32_t utcSeconds, bool automaticSummerTime) {
  int year, month, day;
  calendarDay(italianTime(utcSeconds, automaticSummerTime).seconds, year, month, day);
  snprintf(out, size, "%02d/%02d/%04d", day, month, year);
}

const char* motionName(Motion motion) {
  switch (motion) {
    case Motion::Parked: return "FERMO";
    case Motion::MaybeDeparting: return "POSSIBILE PARTENZA";
    case Motion::Driving: return "IN VIAGGIO";
    case Motion::MaybeStopping: return "POSSIBILE SOSTA";
  }
  return "?";
}

void formatDiagnostic(char* out, size_t size, const GpsView& gps, uint8_t line) {
  const MotionDiagnostics& d = gps.diagnostics;
  switch (line) {
    case 0: snprintf(out, size, "%s", motionName(gps.motion)); break;
    case 1: snprintf(out, size, "Evitati: picchi %.0f m", d.falseSpikeMetres); break;
    case 2: snprintf(out, size, "Evitati: segnale %.0f m", d.falseGapMetres); break;
    case 3:
      snprintf(out, size, "Picchi %lu, deriva %.0f m", static_cast<unsigned long>(d.spikes), d.maxDriftMetres);
      break;
    default:
      snprintf(out, size, "Debole %lu min, partenze %lu", static_cast<unsigned long>(d.weakMs / 60000),
               static_cast<unsigned long>(d.departures));
      break;
  }
}
