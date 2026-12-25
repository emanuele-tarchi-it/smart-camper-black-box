// Quello che il display mostra del GPS.
#pragma once
#include <stdint.h>

#include "Geo.h"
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
  bool odometerSet;
  double odometerMetres;
  double sessionMetres;  // dall'accensione
};

StatusView gpsStatus(const GpsView& gps, uint32_t nowMs);
bool gpsFresh(const GpsView& gps, uint32_t nowMs);
// In movimento niente inserimenti: chi guida non deve premere tasti.
bool gpsMoving(const GpsView& gps, uint32_t nowMs);
// "0.50000 N", con segno trasformato in lettera.
void formatDegrees(char* out, size_t size, int32_t valueE7, char positive, char negative);
void formatUtcTime(char* out, size_t size, uint32_t utcSeconds);
