// Solo per il banco di prova (SCBB_VICTRON_BANCO=1): dal cavo si premono i
// pulsanti e si copia lo schermo. Mai nel firmware per il camper.
//   !a !b !c  pulsanti      !s  schermo, RGB332 compresso, una riga per volta
#pragma once
#include <M5Unified.h>

class Bench {
 public:
  Bench() : a(false), b(false), c(false) {}
  bool a, b, c;  // valgono per un solo giro

  void clear() { a = b = c = false; }
  bool onLine(const char* line) {
    if (line[0] != '!') return false;
    a = line[1] == 'a';
    b = line[1] == 'b';
    c = line[1] == 'c';
    if (line[1] == 's') screenshot();
    return true;
  }

 private:
  static void screenshot() {
    static uint8_t row[320];
    Serial.printf("SCHERMO 320 240\n");
    for (int y = 0; y < 240; ++y) {
      M5.Display.readRect(0, y, 320, 1, reinterpret_cast<lgfx::rgb332_t*>(row));
      Serial.print("R ");
      for (int x = 0; x < 320;) {
        int run = 1;
        while (x + run < 320 && run < 255 && row[x + run] == row[x]) ++run;
        Serial.printf("%02X%02X", run, row[x]);
        x += run;
      }
      Serial.print("\n");
    }
    Serial.printf("FINE SCHERMO\n");
  }
};
