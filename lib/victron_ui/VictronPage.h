// La pagina VICTRON in testo, pronta da disegnare, e la riga per il log.
// Nessuna chiave e nessun indirizzo arriva fin qui.
#pragma once
#include "UiText.h"
#include "VictronWatch.h"

struct VictronBlock {
  char status[24];
  Health health;
  bool dim;         // dati vecchi: in grigio
  char values[24];  // vuoto finche' non c'e' una lettura confermata
  char detail[32];
};
struct VictronPageView {
  StatusView header;
  bool hasData;
  uint32_t dataMs;  // la lettura piu' vecchia fra quelle mostrate
  VictronBlock blocks[victron::kSlotCount];
};
void buildVictronPage(const victron::VictronWatch& watch, uint32_t nowMs, VictronPageView& out);

// false se non c'e' una lettura confermata.
bool victronLogLine(const victron::VictronWatch& watch, victron::Slot slot, char* out, size_t size);
