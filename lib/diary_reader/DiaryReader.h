// Lettore di riferimento: dice che cosa significano le righe gia' decifrate.
// NON fa parte del firmware. Serve ai test e a chi scrivera' la companion.
#pragma once
#include "DiaryWriter.h"

struct Refuel {
  uint32_t id;
  Moment moment;
  RefuelDetails details;
  bool pending() const { return !details.complete(); }
};

struct Stop {
  uint32_t id;
  Moment moment;
  uint32_t minutes;         // 0 finche' non e' finita
  bool ended;
};

struct Trip {
  uint32_t id;
  Moment start;
  Moment end;
  bool open;
};

struct FuelStats {
  uint32_t kilometres;
  uint32_t centilitres;
  uint32_t costCents;
  uint32_t milliLitresPer100Km() const { return static_cast<uint32_t>(centilitres * 1000ULL / kilometres); }
  uint32_t tenthCentsPerKm() const { return static_cast<uint32_t>(costCents * 10ULL / kilometres); }
};

class DiaryReader {
 public:
  static const size_t kMaxRefuels = 64;
  static const size_t kMaxStops = 16;
  static const uint32_t kTripEndMinutes = 240;  // sosta che chiude il viaggio

  DiaryReader() { clear(); }
  void clear();
  // Una riga decifrata, con il numero esterno coperto dal MAC. false se non e'
  // valida o se i due numeri non coincidono. Le righe vanno date in ordine.
  bool add(uint32_t number, const char* text, size_t length);

  const Trip& trip() const { return trip_; }  // l'ultimo; id 0 = nessuno
  size_t refuelCount() const { return refuelCount_; }
  const Refuel& refuel(size_t index) const { return refuels_[index]; }  // dal piu' vecchio
  const Refuel* findRefuel(uint32_t id) const;
  size_t pendingCount() const;
  const Refuel* pending(size_t index) const;
  size_t stopCount() const { return stopCount_; }
  const Stop& stop(size_t index) const { return stops_[index]; }
  const Stop* openStop() const;
  uint32_t losses() const { return losses_; }  // volte in cui si e' proseguito dopo una perdita

  // Millesimi di euro al litro; 0 se mancano litri o costo.
  static uint32_t milliEuroPerLitre(const RefuelDetails& details);
  // Consumo tra il pieno precedente e questo. false se i dati non bastano:
  // servono due pieni e nessun rifornimento incompleto in mezzo.
  bool fuelStats(uint32_t refuelId, FuelStats& out) const;
  bool latestFuelStats(FuelStats& out) const;

 private:
  struct Line;
  void apply(const Line& line);
  Refuel* mutableRefuel(uint32_t id);
  void insertRefuel(const Refuel& refuel);

  uint32_t last_;
  uint32_t losses_;
  Trip trip_;
  Refuel refuels_[kMaxRefuels];
  size_t refuelCount_;
  Stop stops_[kMaxStops];
  size_t stopCount_;
};
