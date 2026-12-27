// Disegna l'interfaccia vera (src/Display.cpp) in memoria, su PC, e salva
// immagini PPM. I dati sono inventati: serve a controllare l'impaginazione,
// non dimostra che il display fisico o il BMS funzionino.
#include <stdio.h>
#include <string.h>

#include <string>

#include "Display.h"
#include "Notices.h"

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

// Gli avvisi devono stare in una riga anche con il contatore.
static bool noticesFit(lgfx::LGFX_Sprite& screen) {
  bool fit = true;
  screen.setFont(&fonts::DejaVu18);
  for (uint8_t bit = 0; bit < 16; ++bit) {
    const std::string text = std::string(protectionText(bit)) + " 16/18";
    if (screen.textWidth(text.c_str()) > 318) {
      printf("troppo lungo (%d): %s\n", static_cast<int>(screen.textWidth(text.c_str())), text.c_str());
      fit = false;
    }
  }
  return fit;
}

int main(int argc, char** argv) {
  const std::string out = argc > 1 ? argv[1] : ".";
  lgfx::LGFX_Sprite screen;
  screen.setColorDepth(16);
  if (screen.createSprite(320, 240) == nullptr) return 1;
  Display display(screen);

  BmsSnapshot s;
  GpsView g = {};
  memset(&s, 0, sizeof(s));
  s.state = LinkState::Scanning;
  display.render(s, g, Page::Battery, 1000);
  save(screen, out + "/1-scansione.ppm");

  s.state = LinkState::Retrying;
  strcpy(s.detail, "BMS non trovato");
  s.retryAtMs = 9000;
  display.render(s, g, Page::Battery, 5000);
  save(screen, out + "/2-non-trovato.ppm");

  s.state = LinkState::Connected;
  s.hasBasic = s.hasCells = true;
  s.basicMs = s.cellsMs = 10000;
  s.basic.voltageMv = 13280;
  s.basic.currentMa = -12340;
  s.basic.remainingMah = 278400;
  s.basic.nominalMah = 320000;
  s.basic.socPercent = 87;
  s.basic.fetStatus = 3;
  s.basic.tempCount = 1;
  s.basic.tempDeciC[0] = 215;
  const uint16_t mv[] = {3321, 3318, 3330, 3325};
  s.cells.count = 4;
  memcpy(s.cells.mv, mv, sizeof(mv));
  s.cells.minIndex = 1;
  s.cells.maxIndex = 2;
  display.render(s, g, Page::Battery, 11000);
  save(screen, out + "/3-batteria.ppm");
  display.render(s, g, Page::Cells, 11000);
  save(screen, out + "/4-celle.ppm");

  // Valori piu' larghi, per verificare che i campi non si sovrappongano.
  s.basic.voltageMv = 14600;
  s.basic.currentMa = 200000;
  s.basic.remainingMah = 320000;
  s.basic.socPercent = 100;
  s.basic.tempCount = 2;
  s.basic.tempDeciC[0] = -105;
  s.basic.tempDeciC[1] = -112;
  s.basic.protection = 1u << 2;
  display.render(s, g, Page::Battery, 11000);
  save(screen, out + "/5-valori-larghi.ppm");

  s.basic.fetStatus = 1;
  s.basic.protection = 1u << 1 | 1u << 9;
  s.cells.mv[1] = 2480;
  display.render(s, g, Page::Cells, 12500);
  save(screen, out + "/7-allarme-celle.ppm");

  s.state = LinkState::Connected;
  display.render(s, g, Page::Battery, 18000);
  save(screen, out + "/8-dati-vecchi-connesso.ppm");

  s.state = LinkState::Retrying;
  strcpy(s.detail, "Connessione persa");
  s.retryAtMs = 10000 + 740000;
  display.render(s, g, Page::Battery, 10000 + 725000);
  save(screen, out + "/6-dati-vecchi.ppm");
  s.state = LinkState::Connected;
  s.basicMs = 900000;
  s.basic.protection = 0;
  s.basic.fetStatus = 3;
  display.render(s, g, Page::Gps, 900500);
  save(screen, out + "/9-gps-spento.ppm");
  g.enabled = g.receiving = true;
  display.render(s, g, Page::Gps, 900500);
  save(screen, out + "/a-gps-cerca.ppm");
  g.everFixed = g.timeValid = true;
  g.fixMs = 900000;
  g.position.latE7 = -5000000;  // in mezzo all'oceano
  g.position.lonE7 = 1791234567;
  g.speedMmS = 36111;
  g.satellites = 12;
  g.hdopCenti = 85;
  g.utcSeconds = 1782036672u;  // giugno 2026: ora legale
  g.automaticSummerTime = true;
  g.odometerSet = true;
  g.odometerMetres = 287654000.0;
  g.sessionMetres = 1234500.0;
  display.render(s, g, Page::Gps, 900500);
  save(screen, out + "/b-gps.ppm");
  // I contatori della prova si alternano alla posizione. Il caso peggiore deve starci.
  g.diagnostics.falseSpikeMetres = g.diagnostics.falseGapMetres = 123456;
  g.diagnostics.maxDriftMetres = 12345;
  g.diagnostics.spikes = 12345;
  g.diagnostics.departures = 123;
  g.diagnostics.weakMs = 9999 * 60000u;
  bool diagnosticsFit = true;
  for (uint8_t i = 0; i < kDiagnosticLines; ++i) {
    char line[40];
    g.motion = Motion::MaybeDeparting;
    formatDiagnostic(line, sizeof(line), g, i);
    screen.setFont(&fonts::DejaVu18);
    if (screen.textWidth(line) > 316) {
      printf("troppo lungo: %s\n", line);
      diagnosticsFit = false;
    }
    g.fixMs = 900000 + (i + 1) * 3000u;
    display.render(s, g, Page::Gps, g.fixMs);
    save(screen, out + "/b" + std::to_string(i + 1) + "-gps-prova.ppm");
  }
  g.fixMs = 900000;
  s.basic.protection = 1;
  display.render(s, g, Page::Gps, 925000);
  save(screen, out + "/c-gps-perso-allarme.ppm");
  NumberEditor editor;
  editor.begin(287654, 6, 0);
  editor.nextDigit();
  display.renderEditor("Contachilometri del cruscotto", "km", "Solo da fermo. Solo chilometri interi.", editor);
  save(screen, out + "/d-odometro.ppm");
  display.renderClock(g);
  save(screen, out + "/d1-ora-legale.ppm");
  g.automaticSummerTime = false;
  display.renderClock(g);
  save(screen, out + "/d2-ora-solare.ppm");
  return noticesFit(screen) && diagnosticsFit ? 0 : 1;
}
