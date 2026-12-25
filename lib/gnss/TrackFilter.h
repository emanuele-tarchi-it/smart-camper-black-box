// Dai punti GPS ai metri percorsi, senza contare il tremolio da fermi.
// Regole e limiti: docs/m2-gps-odometer.md
#pragma once
#include <stdint.h>

#include "Geo.h"

struct TrackSettings {
  uint8_t minSatellites;
  uint16_t maxHdopCenti;
  int32_t minSpeedMmS;    // sotto, il camper e' considerato fermo
  double minStepMetres;   // passo minimo tra un punto contato e il successivo
  double maxSpeedMs;      // piu' veloce di cosi' e' un salto del GPS
  uint32_t gapMs;         // oltre, la ricezione si considera interrotta
  uint32_t maxGapMs;      // interruzione massima da colmare in linea retta
};
extern const TrackSettings kDefaultTrackSettings;

class TrackFilter {
 public:
  struct Sample {
    uint32_t timeMs;
    bool fix;
    GeoPoint position;
    int32_t speedMmS;
    uint8_t satellites;
    uint16_t hdopCenti;
  };

  explicit TrackFilter(const TrackSettings& settings = kDefaultTrackSettings);
  // Metri da aggiungere al totale dopo questo punto.
  double update(const Sample& sample);

  bool moving() const { return moving_; }
  uint32_t rejectedJumps() const { return rejectedJumps_; }
  double bridgedMetres() const { return bridgedMetres_; }  // stimati in galleria
  uint32_t lostGaps() const { return lostGaps_; }          // interruzioni non contate

 private:
  void anchorAt(const Sample& sample);
  TrackSettings settings_;
  bool hasAnchor_;
  GeoPoint anchor_;
  uint32_t anchorMs_;
  uint32_t lastGoodMs_;
  bool moving_;
  uint8_t jumpsInARow_;
  uint32_t rejectedJumps_;
  double bridgedMetres_;
  uint32_t lostGaps_;
};
