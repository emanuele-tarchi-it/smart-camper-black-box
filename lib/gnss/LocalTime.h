// Ora italiana per il display. Tutto il resto resta in UTC.
// Regola europea: ora legale dall'ultima domenica di marzo all'ultima di
// ottobre, con cambio alle 01:00 UTC. Limiti: docs/m2-gps-odometer.md
#pragma once
#include <stdint.h>

struct LocalTime {
  uint32_t seconds;  // secondi dal 1970 come li segnerebbe un orologio italiano
  bool summer;       // ora legale
};

// Giorno del calendario di un orario in secondi dal 1970.
void calendarDay(uint32_t seconds, int& year, int& month, int& day);

// automatic = false: sempre ora solare, UTC+1.
LocalTime italianTime(uint32_t utcSeconds, bool automatic);
