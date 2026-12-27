// Una schermata di menu, pronta da disegnare.
#pragma once
#include <stddef.h>

struct MenuView {
  static const size_t kLines = 5;
  char title[32];
  char lines[kLines][32];
  size_t lineCount;
  size_t selected;       // riga evidenziata; kLines = nessuna
  bool editing;          // mostra l'editor invece delle righe
  const char* unit;
  char hint[40];
  const char* buttonA;
  const char* buttonB;
  const char* buttonC;
};
