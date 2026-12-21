// Lettura delle frasi NMEA RMC e GGA, un carattere alla volta.
// Accetta qualunque costellazione (GP, GN, GL, ...). Senza checksum valido una
// frase viene ignorata per intero.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "Geo.h"

struct GpsData {
  bool fix;            // posizione valida nell'ultima RMC
  GeoPoint position;   // ha senso solo se fix e' stato vero almeno una volta
  int32_t speedMmS;    // millimetri al secondo
  uint8_t satellites;
  uint16_t hdopCenti;  // HDOP x 100; 0 = sconosciuto
  uint8_t quality;     // campo "fix quality" della GGA
  bool timeValid;
  uint32_t utcSeconds;  // secondi dal 1/1/1970, solo se timeValid
};

class NmeaParser {
 public:
  enum class Event : uint8_t { None, Rmc, Gga, Other, Bad };
  NmeaParser() : data_(), length_(0), overflow_(false) {}
  Event feed(char c);
  const GpsData& data() const { return data_; }

 private:
  static const size_t kMaxSentence = 100;  // lo standard dice 82
  static const size_t kMaxFields = 24;
  Event finish();
  bool readRmc(char** fields, size_t count);
  bool readGga(char** fields, size_t count);
  GpsData data_;
  char line_[kMaxSentence + 1];
  size_t length_;
  bool overflow_;
};

// Data UTC (anno completo) in secondi dal 1970.
uint32_t utcToSeconds(int year, int month, int day, int hour, int minute, int second);
