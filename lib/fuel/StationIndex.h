// Ricerca del distributore piu' vicino in un file offline compatto.
// PROTOTIPO: nessun dato reale e' incluso e il firmware non lo usa ancora.
// Il file lo scrive tools/fuel_stations.py. Formato: docs/m4-fuel-stations.md
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "Geo.h"

class ByteSource {
 public:
  virtual ~ByteSource() {}
  virtual uint32_t size() = 0;
  virtual bool read(uint32_t offset, uint8_t* out, size_t length) = 0;
};

class StationIndex {
 public:
  static const size_t kHeaderSize = 92;
  static const size_t kAttributionSize = 64;
  static const int32_t kCellE7 = 1000000;  // celle di 0,1 gradi

  explicit StationIndex(ByteSource& source) : source_(source), cells_(0), stations_(0), created_(0), attribution_() {}
  // Controlla intestazione e dimensioni; verifyBody rilegge anche tutto il file.
  bool open();
  bool verifyBody();
  uint32_t stationCount() const { return stations_; }
  uint32_t createdUtc() const { return created_; }
  const char* attribution() const { return attribution_; }  // da mostrare all'utente

  // Metri dal distributore piu' vicino, o -1 se non ce n'e' entro maxMetres
  // (al massimo 5000) o se il file non si legge.
  double nearestMetres(const GeoPoint& point, double maxMetres);

  static uint32_t cellId(int32_t latIndex, int32_t lonIndex) {
    return static_cast<uint32_t>(latIndex) * 3600u + static_cast<uint32_t>(lonIndex);
  }

 private:
  bool findCell(uint32_t id, uint32_t& first, uint32_t& end);
  ByteSource& source_;
  uint32_t cells_;
  uint32_t stations_;
  uint32_t created_;
  uint32_t bodyCrc_ = 0;
  char attribution_[kAttributionSize + 1];
};
