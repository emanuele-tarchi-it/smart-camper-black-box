// Quello che il display mostra del GPS.
#pragma once
#include <stdint.h>

#include "Geo.h"
#include "MotionTracker.h"
#include "UiText.h"

struct GpsView {
  bool enabled;      // pin configurato
  bool receiving;    // arrivano frasi NMEA valide
  bool everFixed;
  uint32_t fixMs;    // ultima posizione valida
  GeoPoint position;
  int32_t speedMmS;
  uint8_t satellites;
  uint16_t hdopCenti;
  bool timeValid;
  uint32_t utcSeconds;
  bool automaticSummerTime;  // impostazione, non lo stato attuale
  bool odometerSet;
  double odometerMetres;
  double sessionMetres;  // dall'accensione
  Motion motion;
  MotionDiagnostics diagnostics;
};

StatusView gpsStatus(const GpsView& gps, uint32_t nowMs);
bool gpsFresh(const GpsView& gps, uint32_t nowMs);
// In movimento niente inserimenti: chi guida non deve premere tasti.
bool gpsMoving(const GpsView& gps, uint32_t nowMs);
// "0.50000 N", con segno trasformato in lettera.
void formatDegrees(char* out, size_t size, int32_t valueE7, char positive, char negative);
// "15:05 legale" oppure "14:05 solare": ora italiana.
// "14:32" e "26/12/2026", ora italiana.
void formatClock(char* out, size_t size, uint32_t utcSeconds, bool automaticSummerTime);
void formatDate(char* out, size_t size, uint32_t utcSeconds, bool automaticSummerTime);
void formatLocalTime(char* out, size_t size, uint32_t utcSeconds, bool automaticSummerTime);
const char* motionName(Motion motion);
// Righe per la prova hardware, senza posizione ne' odometro.
const uint8_t kDiagnosticLines = 5;
void formatDiagnostic(char* out, size_t size, const GpsView& gps, uint8_t line);
