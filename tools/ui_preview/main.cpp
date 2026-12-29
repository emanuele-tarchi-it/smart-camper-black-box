// Disegna l'interfaccia vera (src/Display.cpp) in memoria, su PC, e salva
// immagini PPM. I dati sono inventati: serve a controllare l'impaginazione,
// non dimostra che il display fisico o il BMS funzionino.
#include <stdio.h>
#include <string.h>

#include <string>

#include "DiaryMenu.h"
#include "Display.h"
#include "Notices.h"
#include "RefuelPrompt.h"
#include "StationFinder.h"
#include "SyntheticAdvert.h"
#include "VictronMenu.h"
#include "VictronPage.h"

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

// Una custodia finta: scheda e memoria interna in RAM.
struct MemoryCard : public CardStore {
  std::string file;
  bool here = true;
  size_t at = 0;
  bool mount() override { return here; }
  bool mounted() const override { return here; }
  bool exists(const char*) override { return !file.empty(); }
  bool append(const char*, const char* data, size_t length) override {
    file.append(data, length);
    return here;
  }
  bool open(const char*) override {
    at = 0;
    return true;
  }
  int read(char* data, size_t size) override {
    const size_t count = file.size() - at < size ? file.size() - at : size;
    memcpy(data, file.data() + at, count);
    at += count;
    return static_cast<int>(count);
  }
  void close() override {}
  bool remove(const char*) override {
    file.clear();
    return true;
  }
};
struct MemoryKeys : public KeyStore {
  std::string record;
  uint32_t number = 0;
  Status load(uint8_t (&bytes)[kWriteKeysSize]) override {
    if (record.empty()) return Status::Missing;
    memcpy(bytes, record.data(), sizeof(bytes));
    return Status::Found;
  }
  bool save(const uint8_t (&bytes)[kWriteKeysSize]) override {
    record.assign(reinterpret_cast<const char*>(bytes), sizeof(bytes));
    return true;
  }
  uint32_t lastNumber() override { return number; }
  bool saveLastNumber(uint32_t n) override {
    number = n;
    return true;
  }
  uint32_t refuel = 0;
  uint32_t pendingRefuel() override { return refuel; }
  bool savePendingRefuel(uint32_t n) override {
    refuel = n;
    return true;
  }
};

// Una scheda senza il file dei distributori.
struct NoStations : public StationSource {
  bool open() override { return false; }
  void close() override {}
  uint32_t size() override { return 0; }
  bool read(uint32_t, uint8_t*, size_t) override { return false; }
};

// Un viaggio inventato fino a una sosta: la domanda si apre con le regole vere.
static void stopAtStation(RefuelPrompt& prompt) {
  MotionTracker motion;
  double metres = 0;
  for (uint32_t second = 0; second < 600; ++second) {
    const bool driving = second < 300;
    const int32_t speed = !driving ? 0 : second < 10 ? static_cast<int32_t>(second) * 2000 : 20000;
    metres += speed / 1000.0;
    const MotionTracker::Sample sample = {second * 1000, true, {0, static_cast<int32_t>(metres * 90)}, speed, 9, 120};
    motion.update(sample);
    RefuelPrompt::Input in = {};
    in.nowMs = sample.timeMs;
    in.now.utcSeconds = 1782036672u;
    in.now.hasPosition = true;
    in.now.position = sample.position;
    in.stationMetres = 10;
    prompt.update(motion, in);
  }
}

struct NoVictronKeys : public victron::KeyStorage {
  bool load(victron::Slot, uint8_t (&)[victron::kKeySize]) override { return false; }
  bool save(victron::Slot, const uint8_t (&)[victron::kKeySize]) override { return true; }
  bool remove(victron::Slot) override { return true; }
};

int main(int argc, char** argv) {
  const std::string out = argc > 1 ? argv[1] : ".";
  lgfx::LGFX_Sprite screen;
  screen.setColorDepth(16);
  if (screen.createSprite(320, 240) == nullptr) return 1;
  Display display(screen);

  BmsSnapshot s;
  GpsView g = {};
  MemoryCard card, emptyCard;
  MemoryKeys keys, noKeys;
  Vault vault(card, keys), off(emptyCard, noKeys);
  DiaryWriter diary(vault);
  NoVictronKeys victronKeys;
  victron::VictronWatch watch(victronKeys);
  const uint8_t entropy[kEntropySize] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};  // di prova
  vault.begin();
  off.begin();
  vault.activate(entropy);
  memset(&s, 0, sizeof(s));
  s.state = LinkState::Scanning;
  display.render(s, g, vault, watch, Page::Battery, 1000);
  save(screen, out + "/1-scansione.ppm");

  s.state = LinkState::Retrying;
  strcpy(s.detail, "BMS non trovato");
  s.retryAtMs = 9000;
  display.render(s, g, vault, watch, Page::Battery, 5000);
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
  display.render(s, g, vault, watch, Page::Battery, 11000);
  save(screen, out + "/3-batteria.ppm");
  display.render(s, g, vault, watch, Page::Cells, 11000);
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
  display.render(s, g, vault, watch, Page::Battery, 11000);
  save(screen, out + "/5-valori-larghi.ppm");

  s.basic.fetStatus = 1;
  s.basic.protection = 1u << 1 | 1u << 9;
  s.cells.mv[1] = 2480;
  display.render(s, g, vault, watch, Page::Cells, 12500);
  save(screen, out + "/7-allarme-celle.ppm");

  s.state = LinkState::Connected;
  display.render(s, g, vault, watch, Page::Battery, 18000);
  save(screen, out + "/8-dati-vecchi-connesso.ppm");

  s.state = LinkState::Retrying;
  strcpy(s.detail, "Connessione persa");
  s.retryAtMs = 10000 + 740000;
  display.render(s, g, vault, watch, Page::Battery, 10000 + 725000);
  save(screen, out + "/6-dati-vecchi.ppm");
  s.state = LinkState::Connected;
  s.basicMs = 900000;
  s.basic.protection = 0;
  s.basic.fetStatus = 3;
  display.render(s, g, vault, watch, Page::Gps, 900500);
  save(screen, out + "/9-gps-spento.ppm");
  g.enabled = g.receiving = true;
  display.render(s, g, vault, watch, Page::Gps, 900500);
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
  display.render(s, g, vault, watch, Page::Gps, 900500);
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
    display.render(s, g, vault, watch, Page::Gps, g.fixMs);
    save(screen, out + "/b" + std::to_string(i + 1) + "-gps-prova.ppm");
  }
  g.fixMs = 900000;
  s.basic.protection = 1;
  display.render(s, g, vault, watch, Page::Gps, 925000);
  save(screen, out + "/c-gps-perso-allarme.ppm");
  s.basic.protection = 0;
  const Moment moment = {1782036672u, true, g.position, 287000000u};
  display.render(s, g, off, watch, Page::Diary, 901000);
  save(screen, out + "/e-diario-spento.ppm");
  display.render(s, g, vault, watch, Page::Diary, 901000);
  save(screen, out + "/f-diario-attivo.ppm");
  {
    display.render(s, g, vault, watch, Page::Victron, 901000);
    save(screen, out + "/vi1-senza-chiavi.ppm");
    watch.setKey(victron::Slot::Shunt, victron::kFakeKey);
    watch.setKey(victron::Slot::Orion, victron::kFakeKey);
    for (uint16_t i = 0; i < 3; ++i) {
      const victron::SyntheticAdvert a = victron::shuntAdvert(victron::kFakeKey, i, 1460, -200000, 1000);
      const victron::SyntheticAdvert b = victron::orionAdvert(victron::kFakeKey, i, 4);
      watch.onAdvertisement(1, a.data, a.length, 900000);
      watch.onAdvertisement(2, b.data, b.length, 900000);
    }
    display.render(s, g, vault, watch, Page::Victron, 901000);
    save(screen, out + "/vi2-valori.ppm");
    VictronMenu keysMenu(watch);
    MenuView view;
    keysMenu.start();
    keysMenu.view(view);
    display.renderMenu(view, NumberEditor());
    save(screen, out + "/vi3-menu.ppm");
  }
  DiaryMenu menu(vault, diary);
  const auto menuShot = [&](const char* name) {
    MenuView view;
    menu.view(view);
    display.renderMenu(view, menu.editor());
    save(screen, out + "/" + name + ".ppm");
  };
  menu.start();
  menu.pressB(moment);
  menuShot("g-salvato");
  menu.start();
  menu.pressB(moment);
  menuShot("h-salvato-secondo");
  display.render(s, g, vault, watch, Page::Diary, 901000);
  save(screen, out + "/i-da-completare.ppm");
  menu.start();
  menuShot("j-menu");
  menu.pressC();
  menu.pressB(moment);
  menuShot("k-litri");
  menu.pressB(moment);
  menu.pressB(moment);
  menuShot("l-km");
  menu.pressB(moment);
  menuShot("l2-km-valore");
  menu.pressB(moment);
  menuShot("l3-pieno");
  menu.pressB(moment);
  menuShot("l4-in-parte");
  {
    SetupMenu setup(off);
    const auto shot = [&](const char* name) {
      display.renderSetup(setup);
      save(screen, out + "/" + name + ".ppm");
    };
    setup.start();
    shot("m-avvio");
    setup.pressB();
    const char* pages[] = {"n1-spiega", "n2-spiega", "n3-spiega", "n4-spiega"};
    for (const char* name : pages) {
      shot(name);
      setup.pressC();
    }
    shot("o-consenso");
    setup.pressC();
    setup.pressB();
    shot("q-avviso-codice");
    setup.pressC();
    shot("r-qr");
    // Il codice e' casuale e di prova: serve solo a controllare che il QR si legga.
    printf("QR: %s\n", setup.qrText());
    setup.pressA();
    shot("s-parole");
    setup.pressC();
    shot("t-foto");
    setup.pressC();
    setup.pressB();
    shot("u-verifica");
    setup.close();
    setup.startNewDiary();
    shot("v-nuovo");
  }
  {
    SetupMenu setup(vault);
    card.here = false;
    diary.addStop(moment);
    display.render(s, g, vault, watch, Page::Diary, 901000);
    save(screen, out + "/w-senza-scheda.ppm");
    display.render(s, g, vault, watch, Page::Battery, 901000);
    save(screen, out + "/x-batteria-sospeso.ppm");
    card.here = true;
    card.file.clear();
    vault.refresh();
    display.render(s, g, vault, watch, Page::Diary, 901000);
    save(screen, out + "/y-non-trovato.ppm");
    setup.start();
    display.renderSetup(setup);
    save(screen, out + "/z-non-trovato-menu.ppm");
  }
  {
    const char kSource[] = "(c) OpenStreetMap contributors ODbL openstreetmap.org/copyright";
    RefuelPrompt prompt;
    stopAtStation(prompt);
    s.basicMs = 901000;
    s.basic.protection = 1u << 1;
    display.renderQuestion(prompt, kSource, s, true, 901000);
    save(screen, out + "/m4-domanda.ppm");
    s.basic.protection = 0;
    NoStations none;
    StationFinder stations(none);
    stations.check();
    display.renderStations(stations, true);
    save(screen, out + "/m4-elenco-assente.ppm");
  }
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
