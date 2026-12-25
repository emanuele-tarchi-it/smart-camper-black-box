// Diario locale: viaggi, soste, rifornimenti, note.
// Ogni fatto e' una riga aggiunta in fondo al file; lo stato in memoria si
// ricostruisce rileggendole. Formato e garanzie: docs/m3-trip-diary.md
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "Geo.h"

// Dove finiscono le righe: microSD nel firmware, memoria nei test.
class DiarySink {
 public:
  virtual ~DiarySink() {}
  // Aggiunge in fondo e rende definitivo. false = non garantito.
  virtual bool append(const char* data, size_t length) = 0;
};

// Che cosa si sa nel momento in cui succede qualcosa.
struct Moment {
  uint32_t utcSeconds;      // 0 = ora sconosciuta
  bool hasPosition;
  GeoPoint position;
  uint32_t odometerMetres;  // stimato; 0 = sconosciuto
};

struct RefuelDetails {
  uint32_t centilitres;     // 0 = non ancora inserito
  uint32_t costCents;       // 0 = non ancora inserito
  uint32_t odometerKm;      // reale, dal cruscotto; 0 = non ancora inserito
  int8_t fullTank;          // 1 = pieno, 0 = parziale, -1 = non indicato
};

struct Refuel {
  uint32_t id;
  uint32_t order;           // posizione nel tempo: id della sosta, se convertito
  Moment moment;
  RefuelDetails details;
  bool pending() const { return !details.centilitres || !details.costCents || !details.odometerKm || details.fullTank < 0; }
};

struct Stop {
  uint32_t id;
  Moment moment;
  uint32_t minutes;         // 0 finche' non e' finita
  bool ended;
  bool converted;           // diventata rifornimento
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

class Diary {
 public:
  static const size_t kMaxRefuels = 64;
  static const size_t kMaxStops = 16;
  static const size_t kMaxLine = 256;
  static const size_t kMaxNote = 80;
  static const uint32_t kTripEndMinutes = 240;  // sosta che chiude il viaggio

  explicit Diary(DiarySink& sink);

  // Rilettura all'avvio: load() con il file a pezzi, poi finishLoad().
  void beginLoad();
  void load(const char* data, size_t length);
  void finishLoad();
  // Diario che si puo' solo scrivere: nessuno stato in memoria, le righe nuove
  // partono da nextId. Vale finche' non si rilegge con beginLoad().
  void beginBlind(uint32_t nextId);
  bool blind() const { return blind_; }
  void skipTo(uint32_t nextId) { nextId_ = nextId > nextId_ ? nextId : nextId_; }
  uint32_t goodLines() const { return goodLines_; }
  uint32_t badLines() const { return badLines_; }

  // Restituiscono l'id del nuovo evento, o 0 se non e' stato salvato. In quel
  // caso anche lo stato in memoria resta com'era.
  // Fatti annotati senza sapere che cosa c'e' gia' scritto: il significato
  // (fine sosta, viaggio nuovo o lo stesso) si ricava rileggendo.
  uint32_t depart(const Moment& moment, uint32_t stopMinutes);  // 0 = non si sa
  uint32_t endTripAtStop();
  uint32_t markLoss();  // il proprietario sa che mancano righe e prosegue
  uint32_t startTrip(const Moment& moment);
  uint32_t endTrip(const Moment& moment);
  uint32_t addStop(const Moment& moment);
  uint32_t endStop(uint32_t stopId, uint32_t minutes);
  uint32_t addRefuel(const Moment& moment);
  uint32_t refuelFromStop(uint32_t stopId);
  // Aggiorna solo i campi indicati; si puo' chiamare piu' volte.
  uint32_t completeRefuel(uint32_t refuelId, const RefuelDetails& details);
  uint32_t addNote(uint32_t eventId, const char* text);

  const Trip& trip() const { return trip_; }  // l'ultimo; id 0 = nessuno
  size_t refuelCount() const { return refuelCount_; }
  const Refuel& refuel(size_t index) const { return refuels_[index]; }  // dal piu' vecchio
  const Refuel* findRefuel(uint32_t id) const;
  size_t pendingCount() const;
  const Refuel* pending(size_t index) const;
  size_t stopCount() const { return stopCount_; }
  const Stop& stop(size_t index) const { return stops_[index]; }
  const Stop* openStop() const;
  uint32_t notes() const { return notes_; }

  // Millesimi di euro al litro; 0 se mancano litri o costo.
  static uint32_t milliEuroPerLitre(const RefuelDetails& details);
  // Consumo tra il pieno precedente e questo. false se i dati non bastano:
  // servono due pieni e nessun rifornimento incompleto in mezzo.
  bool fuelStats(uint32_t refuelId, FuelStats& out) const;
  bool latestFuelStats(FuelStats& out) const;

 private:
  struct Line;
  uint32_t write(const char* body);
  bool applyLine(const char* line, size_t length);
  bool apply(const Line& line);
  Refuel* mutableRefuel(uint32_t id);
  Stop* mutableStop(uint32_t id);
  void insertRefuel(const Refuel& refuel);

  DiarySink& sink_;
  bool blind_;
  bool tailDirty_;  // il file puo' finire a meta' riga
  uint32_t nextId_;
  uint32_t goodLines_;
  uint32_t badLines_;
  uint32_t notes_;
  Trip trip_;
  Refuel refuels_[kMaxRefuels];
  size_t refuelCount_;
  Stop stops_[kMaxStops];
  size_t stopCount_;
  char partial_[kMaxLine + 1];
  size_t partialLength_;
  bool partialOverflow_;
};
