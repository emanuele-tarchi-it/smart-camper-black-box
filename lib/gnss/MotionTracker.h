// Decide se il camper e' fermo o in viaggio e quanti metri aggiungere.
// Odometro e diario usano questo stato: non devono poter dire cose diverse.
// Regole, soglie e limiti: docs/m2-gps-odometer.md
#pragma once
#include <stdint.h>

#include "Geo.h"

enum class Motion : uint8_t { Parked, MaybeDeparting, Driving, MaybeStopping };

struct MotionSettings {
  // Punto utilizzabile, e segnale buono richiesto per una partenza normale.
  uint8_t minSatellites, goodSatellites;
  uint16_t maxHdopCenti, goodHdopCenti;
  int32_t haltMmS;          // sotto, il camper e' fermo
  int32_t creepMmS;         // sopra, forse si muove; conta anche per la strada lenta
  int32_t departMmS;        // partenza normale
  int32_t weakDepartMmS;    // partenza con segnale mediocre
  uint32_t confirmMs;       // durata minima di un movimento per prenderlo in esame
  uint32_t departMs, slowDepartMs, weakDepartMs;
  double departMetres, slowDepartMetres, weakDepartMetres;
  uint32_t giveUpMs;        // senza movimento: la possibile partenza si scarta
  uint32_t maxCandidateMs;  // una possibile partenza non dura piu' di cosi'
  uint32_t slowDownMs;      // fermo da tanto: possibile sosta
  uint32_t stopMs;          // fermo da tanto: sosta
  double resumeMetres;      // spostamento minimo per ripartire da un semaforo
  double minStepMetres;     // passo minimo tra un punto contato e il successivo
  uint32_t gapMs, maxGapMs; // ricezione interrotta; interruzione massima colmabile
  int32_t tunnelEntryMmS;   // velocita' minima prima della galleria
  int32_t tunnelMinMmS, tunnelMaxMmS;  // velocita' media plausibile in galleria
  int32_t maxRiseMmS2;      // accelerazione oltre cui la velocita' e' un errore
};
extern const MotionSettings kDefaultMotionSettings;

// Solo conteggi: nessuna posizione, nessun orario, nessun odometro.
struct MotionDiagnostics {
  double drivenMetres;      // contati in viaggio
  double startMetres;       // primi metri, accreditati alla conferma
  double bridgedMetres;     // stimati in galleria
  double discardedMetres;   // di possibili partenze non confermate
  // Da fermi, i metri che il filtro precedente avrebbe aggiunto, per causa.
  double falseSpikeMetres;
  double falseGapMetres;
  double maxDriftMetres;    // distanza massima dal punto medio, da fermi
  int32_t maxParkedMmS;     // velocita' massima indicata da fermi
  uint32_t spikes;          // movimenti troppo brevi per essere presi in esame
  uint32_t abandoned;       // possibili partenze scartate
  uint32_t departures, stops;
  uint32_t rejectedJumps;
  uint32_t lostGaps;        // tratti non contati
  uint32_t weakMs;          // tempo senza un punto utilizzabile
};

class MotionTracker {
 public:
  struct Sample {
    uint32_t timeMs;
    bool fix;
    GeoPoint position;
    int32_t speedMmS;
    uint8_t satellites;
    uint16_t hdopCenti;
  };

  explicit MotionTracker(const MotionSettings& settings = kDefaultMotionSettings);
  // Metri da aggiungere all'odometro dopo questo punto.
  double update(const Sample& sample);

  Motion state() const { return state_; }
  uint32_t departedMs() const { return departedMs_; }  // inizio vero dell'ultima partenza
  uint32_t haltMs() const { return haltMs_; }          // inizio vero dell'ultima sosta
  // Dove, negli stessi momenti. Solo per il diario cifrato: mai nel log.
  const GeoPoint& departedPoint() const { return startPoint_; }
  const GeoPoint& haltPoint() const { return haltPoint_; }
  const MotionDiagnostics& diagnostics() const { return diag_; }

 private:
  bool usable(const Sample& s) const;
  bool jumped(const Sample& s);
  double resumeAfterGap(const Sample& s, uint32_t gap);
  double step(const Sample& s);
  void anchorAt(const Sample& s) { anchor_ = s.position; }
  bool trackRun(const Sample& s, bool spike);
  void park(const Sample& s);
  void giveUp(const Sample& s);
  void parked(const Sample& s, uint32_t gap, bool spike);
  double departing(const Sample& s, uint32_t dt, uint32_t gap, bool spike);
  double driving(const Sample& s);
  double stopping(const Sample& s, bool spike);
  void shadow(const Sample& s, uint32_t gap);

  MotionSettings settings_;
  MotionDiagnostics diag_;
  Motion state_;
  bool started_, hasLast_;
  uint32_t lastSampleMs_;
  Sample last_;             // ultimo punto valido: da qui si misurano i salti
  uint8_t jumpsInARow_;
  GeoPoint anchor_;         // ultimo punto contato
  bool running_;            // movimento continuo oltre creepMmS
  uint32_t runMs_;
  GeoPoint runPoint_;
  bool spiking_;
  GeoPoint startPoint_;     // inizio della possibile partenza
  uint32_t startMs_, lastCreepMs_;
  uint32_t fastMs_, slowMs_, weakFastMs_;
  double pendingMetres_;
  bool slow_;
  uint32_t slowSinceMs_;
  GeoPoint slowPoint_;
  uint32_t departedMs_, haltMs_;
  GeoPoint haltPoint_;
  double meanLat_, meanLon_;
  uint32_t meanCount_;
  GeoPoint shadow_;         // ultimo punto contato dal filtro precedente
  double falseBeforeRun_;
};
