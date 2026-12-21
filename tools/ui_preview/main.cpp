// Disegna l'interfaccia vera (src/Display.cpp) in memoria, su PC, e salva
// immagini PPM. I dati sono inventati: serve a controllare l'impaginazione,
// non dimostra che il display fisico o il BMS funzionino.
#include <stdio.h>
#include <string.h>

#include <string>

#include "Display.h"

static void save(lgfx::LGFX_Sprite& screen, const std::string& path) {
  FILE* file = fopen(path.c_str(), "wb");
  if (file == nullptr) return;
  fprintf(file, "P6 320 240 255\n");
  for (int y = 0; y < 240; ++y) {
    for (int x = 0; x < 320; ++x) {
      const auto c = screen.readPixelRGB(x, y);
      const uint8_t rgb[] = {c.r, c.g, c.b};
      fwrite(rgb, 1, 3, file);
    }
  }
  fclose(file);
}

int main(int argc, char** argv) {
  const std::string out = argc > 1 ? argv[1] : ".";
  lgfx::LGFX_Sprite screen;
  screen.setColorDepth(16);
  if (screen.createSprite(320, 240) == nullptr) return 1;
  Display display(screen);

  BmsSnapshot s;
  memset(&s, 0, sizeof(s));
  s.state = LinkState::Scanning;
  display.render(s, Page::Battery, 1000);
  save(screen, out + "/1-scansione.ppm");

  s.state = LinkState::Retrying;
  strcpy(s.detail, "BMS non trovato");
  s.retryAtMs = 9000;
  display.render(s, Page::Battery, 5000);
  save(screen, out + "/2-non-trovato.ppm");

  s.state = LinkState::Connected;
  s.hasBasic = s.hasCells = true;
  s.basicMs = s.cellsMs = 10000;
  s.basic.voltageMv = 13280;
  s.basic.currentMa = -12340;
  s.basic.remainingMah = 278400;
  s.basic.nominalMah = 320000;
  s.basic.socPercent = 87;
  s.basic.tempCount = 1;
  s.basic.tempDeciC[0] = 215;
  const uint16_t mv[] = {3321, 3318, 3330, 3325};
  s.cells.count = 4;
  memcpy(s.cells.mv, mv, sizeof(mv));
  s.cells.minIndex = 1;
  s.cells.maxIndex = 2;
  display.render(s, Page::Battery, 11000);
  save(screen, out + "/3-batteria.ppm");
  display.render(s, Page::Cells, 11000);
  save(screen, out + "/4-celle.ppm");

  // Valori piu' larghi, per verificare che i campi non si sovrappongano.
  s.basic.voltageMv = 14600;
  s.basic.currentMa = 200000;
  s.basic.remainingMah = 320000;
  s.basic.socPercent = 100;
  s.basic.tempCount = 2;
  s.basic.tempDeciC[0] = -105;
  s.basic.tempDeciC[1] = -112;
  s.sameNameCount = 2;
  display.render(s, Page::Battery, 11000);
  save(screen, out + "/5-valori-larghi.ppm");

  s.state = LinkState::Retrying;
  strcpy(s.detail, "Connessione persa");
  s.retryAtMs = 10000 + 740000;
  display.render(s, Page::Battery, 10000 + 725000);
  save(screen, out + "/6-dati-vecchi.ppm");
  return 0;
}
