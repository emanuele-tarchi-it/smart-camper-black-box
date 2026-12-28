// Quanta energia entra ed esce dalla batteria, dalle letture del BMS gia' fatte.
// Non chiede nulla al BMS. Regole e campi: docs/energy-log-format.md
#pragma once
#include <stdint.h>

#include "BmsSnapshot.h"

enum class Phase : uint8_t { Rest = 0, Charge = 1, Discharge = 2 };

// Un tratto di tempo. I tempi sono millisecondi dall'accensione, senza il giro a 49 giorni.
struct EnergySpan {
  uint64_t startMs, endMs;
  uint64_t coveredMs;  // davvero osservati; il resto sono buchi, mai riempiti
  int64_t inMwMs, outMwMs, inMaMs, outMaMs;  // entrata e uscita separate
  int64_t mvMs;
  int32_t minMw, maxMw;  // validi solo con coveredMs > 0
  int32_t remainingMah;  // ultimo valore letto
  uint8_t soc;
  uint8_t fets;
  uint16_t cycles;
  uint16_t protection;  // tutte le protezioni viste nel tratto
  bool hasTemp, hasCells;
  int16_t minDeciC, maxDeciC;
  uint16_t minCellMv, maxCellMv, maxDeltaMv;

  void begin(uint64_t atMs);
  void add(const EnergySpan& later);
  uint32_t seconds() const { return static_cast<uint32_t>((endMs - startMs) / 1000); }
  uint32_t inMwh() const { return milliHours(inMwMs); }
  uint32_t outMwh() const { return milliHours(outMwMs); }
  uint32_t inMah() const { return milliHours(inMaMs); }
  uint32_t outMah() const { return milliHours(outMaMs); }
  int32_t averageMv() const { return coveredMs ? static_cast<int32_t>(mvMs / static_cast<int64_t>(coveredMs)) : 0; }
  uint8_t coveragePercent() const {
    return endMs > startMs ? static_cast<uint8_t>(coveredMs * 100 / (endMs - startMs)) : 0;
  }

 private:
  static uint32_t milliHours(int64_t sum) { return static_cast<uint32_t>((sum + 1800000) / 3600000); }
};

struct EnergySample {
  EnergySpan span;
  Phase phase;
  uint64_t sessionStartMs;
};

class EnergyMeter {
 public:
  static const uint32_t kMaxStepMs = 5000;        // oltre, fra due letture c'e' un buco
  static const uint32_t kLongGapMs = 300000;      // oltre, la sessione finisce
  static const int32_t kActiveMa = 500;           // sotto, la batteria e' a riposo
  static const uint32_t kStartMs = 120000;        // per dire che una carica o scarica e' iniziata
  static const uint32_t kStopMs = 300000;         // per dire che e' finita
  static const uint32_t kActivePeriodMs = 300000; // una riga ogni 5 minuti
  static const uint32_t kRestPeriodMs = 1800000;  // a riposo, ogni 30
  static const uint32_t kAlarmMs = 10000;         // protezione cambiata: si scrive subito

  EnergyMeter();
  void update(uint32_t nowMs, const BmsSnapshot& bms);
  bool take(EnergySample& out);  // un tratto finito, da salvare

  uint64_t uptimeMs() const { return uptimeMs_; }
  bool measuring() const { return hasLast_; }
  Phase phase() const { return phase_; }
  EnergySpan session() const;  // quella in corso, fino all'ultima lettura
  EnergySpan total() const;    // dall'accensione

 private:
  void reading(uint64_t atMs, const BmsSnapshot& bms);
  void step(EnergySpan& span, uint64_t atMs, const jbd::BasicInfo& now);
  void status(EnergySpan& span, const BmsSnapshot& bms, bool freshCells);
  void changePhase(uint64_t atMs, Phase seen);
  void emit(const EnergySpan& span);
  void joinCandidate();
  EnergySpan open() const;

  uint32_t lastNowMs_;
  uint64_t uptimeMs_;
  bool started_, hasLast_;
  uint32_t lastBasicMs_, lastCellsMs_;
  uint64_t lastAtMs_;
  jbd::BasicInfo last_;
  Phase phase_, candidatePhase_;
  bool candidate_;  // si vede una fase diversa, non ancora confermata
  uint64_t sessionStartMs_;
  uint64_t dueMs_;  // 0 = nessuna fretta
  EnergySpan current_, waiting_;       // tratto in corso; tratto della fase da confermare
  EnergySpan sessionSaved_, totalSaved_;  // gia' consegnati
  bool ready_;
  EnergySample sample_;
};
