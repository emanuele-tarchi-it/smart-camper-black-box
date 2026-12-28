// Annota i fatti del diario: partenze, soste, rifornimenti. Sa solo scrivere:
// non conserva e non rilegge nulla. Righe e significato: docs/m3-trip-diary.md
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "Geo.h"

const size_t kMaxDiaryText = 160;

// Dove finiscono le righe: la custodia cifrata nel firmware, memoria nei test.
class DiarySink {
 public:
  virtual ~DiarySink() {}
  virtual uint32_t nextNumber() = 0;
  // Aggiunge in fondo e rende definitivo. false = non garantito: quel numero
  // non va comunque riusato.
  virtual bool append(uint32_t number, const char* text, size_t length) = 0;
};

// Che cosa si sa nel momento in cui succede qualcosa.
struct Moment {
  uint32_t utcSeconds;      // 0 = ora sconosciuta
  bool hasPosition;
  GeoPoint position;
  uint32_t odometerMetres;  // stimato; 0 = sconosciuto
};

// Lo stesso fatto, riportato a quando e dove e' iniziato davvero.
Moment backdated(const Moment& now, uint32_t nowMs, uint32_t thenMs, const GeoPoint& where);

struct RefuelDetails {
  uint32_t centilitres;     // 0 = non ancora inserito
  uint32_t costCents;       // 0 = non ancora inserito
  uint32_t odometerKm;      // reale, dal cruscotto; 0 = non ancora inserito
  int8_t fullTank;          // 1 = pieno, 0 = parziale, -1 = non indicato
  bool complete() const { return centilitres && costCents && odometerKm && fullTank >= 0; }
};

// Ogni funzione restituisce il numero della riga, o 0 se non e' stata salvata.
class DiaryWriter {
 public:
  explicit DiaryWriter(DiarySink& sink) : sink_(sink) {}
  uint32_t depart(const Moment& moment, uint32_t stopMinutes);  // 0 = non si sa
  uint32_t addStop(const Moment& moment);
  uint32_t endTripAtStop();
  uint32_t addRefuel(const Moment& moment);
  // Aggiunge solo i dati indicati; si puo' chiamare piu' volte.
  uint32_t completeRefuel(uint32_t refuel, const RefuelDetails& details);
  uint32_t markLoss();  // il proprietario sa che mancano righe e prosegue

 private:
  uint32_t write(const char* body);
  DiarySink& sink_;
};
