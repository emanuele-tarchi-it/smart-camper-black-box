#include "Display.h"

#include <stdio.h>
#include <string.h>

#include "Config.h"
#include "GpsView.h"
#include "Notices.h"
#include "UiText.h"

namespace {

const uint16_t kBlack = 0x0000;
const uint16_t kWhite = 0xFFFF;
const uint16_t kGrey = 0x8410;      // dati vecchi
const uint16_t kDark = 0x2945;      // pulsante non attivo
const uint16_t kGreen = 0x07E0;
const uint16_t kAmber = 0xFD20;
const uint16_t kRed = 0xF800;
const uint16_t kCyan = 0x07FF;

const int kHeaderHeight = 28;
const uint32_t kDiagnosticMs = 3000;
const int kFooterTop = 214;
const int kNoticeTop = 186;
const int kNoticeHeight = 25;
// Centri dei pulsanti fisici A, B, C sotto lo schermo del Core Basic.
const int kButtonX[] = {65, 160, 255};

enum FieldId : uint8_t {
  kState, kAge, kButtonA, kButtonB, kButtonC, kNotice,
  kFirstBody  // da qui in poi i campi della pagina corrente
};

uint16_t flowColor(Flow flow) {
  return flow == Flow::Charging ? kGreen : flow == Flow::Discharging ? kAmber : kWhite;
}

}  // namespace

void Display::field(uint8_t id, int x, int y, int width, const lgfx::IFont* font, lgfx::textdatum_t datum,
                    uint16_t color, uint16_t background, const char* text) {
  Field& f = fields_[id];
  if (f.drawn && f.color == color && f.background == background && strcmp(f.text, text) == 0) return;
  snprintf(f.text, sizeof(f.text), "%s", text);
  f.color = color;
  f.background = background;
  f.drawn = true;
  gfx_.setFont(font);
  gfx_.setTextDatum(datum);
  gfx_.setTextColor(color, background);
  gfx_.setTextPadding(width);
  gfx_.drawString(f.text, x, y);
}

void Display::useLayout(Layout layout) {
  if (layout == layout_) return;
  layout_ = layout;
  memset(fields_, 0, sizeof(fields_));
  gfx_.fillScreen(kBlack);
}

void pageName(char* out, size_t size, Page page, const Vault& vault) {
  const char* name = "?";
  switch (page) {
    case Page::Battery: name = "BATTERIA"; break;
    case Page::Cells: name = "CELLE"; break;
    case Page::Energy: name = "ENERGIA"; break;
    case Page::Gps: name = "GPS"; break;
    case Page::Diary: name = vault.suspended() ? "DIARIO !" : vault.pendingRefuel() ? "DIARIO 1" : "DIARIO"; break;
  }
  snprintf(out, size, "%s", name);
}

Page nextPage(Page page) { return static_cast<Page>((static_cast<uint8_t>(page) + 1) % kPageCount); }
Page previousPage(Page page) { return static_cast<Page>((static_cast<uint8_t>(page) + kPageCount - 1) % kPageCount); }

void Display::render(const BmsSnapshot& s, const GpsView& gps, const Vault& vault, Page page, uint32_t nowMs) {
  gfx_.startWrite();
  if (page == Page::Gps) {
    useLayout(gps.enabled ? Layout::Gps : Layout::GpsOff);
    drawGps(gps, nowMs);
    drawHeader(gpsStatus(gps, nowMs), gps.everFixed, gps.fixMs, nowMs);
  } else if (page == Page::Diary) {
    useLayout(Layout::Diary);
    drawDiary(vault);
    StatusView view;
    view.health = vault.recording() ? Health::Good : vault.configured() ? Health::Bad : Health::Busy;
    snprintf(view.title, sizeof(view.title),
             vault.recording() ? "DIARIO CIFRATO" : vault.configured() ? "DIARIO SOSPESO" : "DIARIO SPENTO");
    drawHeader(view, false, 0, nowMs);
  } else {
    const bool cellsPage = page == Page::Cells;
    const uint32_t dataMs = cellsPage ? s.cellsMs : s.basicMs;
    const bool stale = nowMs - dataMs > (cellsPage ? config::kStaleMs + config::kCellsPeriodMs : config::kStaleMs);
    if (!s.hasBasic) {
      useLayout(Layout::Status);
      drawStatus(s);
    } else if (cellsPage) {
      useLayout(Layout::Cells);
      drawCells(s, stale);
    } else {
      useLayout(Layout::Battery);
      drawBattery(s, stale);
    }
    drawHeader(statusView(s, nowMs, config::kStaleMs), s.hasBasic && (!cellsPage || s.hasCells), dataMs, nowMs);
  }
  // Gli avvisi della batteria restano visibili su ogni pagina.
  if (s.hasBasic) drawNotice(s, nowMs - s.basicMs > config::kStaleMs, nowMs);
  drawPageFooter(vault, page);
  gfx_.endWrite();
}

void Display::drawPageFooter(const Vault& vault, Page page) {
  char previous[16];
  char next[16];
  pageName(previous, sizeof(previous), previousPage(page), vault);
  pageName(next, sizeof(next), nextPage(page), vault);
  drawFooter(previous, page == Page::Gps ? "ODO" : page == Page::Diary ? "MENU" : "LUCE", next);
}

// "ENTRATI" e "USCITI" dalla batteria: non e' il consumo degli apparecchi.
void Display::renderEnergy(const BmsSnapshot& s, const EnergyMeter& meter, const EnergyLog& log, const Vault& vault,
                           uint32_t nowMs) {
  const EnergySpan spans[] = {meter.session(), meter.total()};
  const Phase phase = meter.phase();
  const uint16_t phaseColor = phase == Phase::Charge ? kGreen : phase == Phase::Discharge ? kAmber : kWhite;
  char text[40];
  char number[16];
  gfx_.startWrite();
  useLayout(Layout::Energy);
  for (int i = 0; i < 2; ++i) {
    const EnergySpan& e = spans[i];
    const int y = 32 + i * 62;
    const uint8_t id = static_cast<uint8_t>(kFirstBody + i * 4);
    const char* title = i == 1 ? "DALL'ACCENSIONE" : phase == Phase::Charge ? "IN CARICA" : phase == Phase::Discharge ? "IN SCARICA" : "A RIPOSO";
    field(id, 6, y, 190, &fonts::DejaVu18, lgfx::top_left, i == 1 ? kCyan : phaseColor, kBlack, title);
    formatAge(number, sizeof(number), static_cast<uint32_t>((e.endMs - e.startMs) > UINT32_MAX ? UINT32_MAX : e.endMs - e.startMs));
    if (e.coveredMs && e.coveragePercent() < 90) {
      snprintf(text, sizeof(text), "%s, letto %u%%", number, e.coveragePercent());
    } else {
      snprintf(text, sizeof(text), "%s", number);
    }
    field(id + 1, 314, y + 4, 118, &fonts::DejaVu12, lgfx::top_right, kGrey, kBlack, text);
    formatMilli(number, sizeof(number), static_cast<int32_t>(e.inMwh()), e.inMwh() < 1000000 ? 1 : 0);
    snprintf(text, sizeof(text), "+%s Wh", number);
    field(id + 2, 6, y + 24, 152, &fonts::DejaVu24, lgfx::top_left, kWhite, kBlack, text);
    formatMilli(number, sizeof(number), static_cast<int32_t>(e.outMwh()), e.outMwh() < 1000000 ? 1 : 0);
    snprintf(text, sizeof(text), "-%s Wh", number);
    field(id + 3, 314, y + 24, 152, &fonts::DejaVu24, lgfx::top_right, kWhite, kBlack, text);
  }
  const char* state = "";
  uint16_t color = kAmber;
  switch (log.state()) {
    case EnergyLogState::Off: state = "Non salvo: diario non attivo"; break;
    case EnergyLogState::Ready: state = "Salvo, cifrato con il diario"; color = kGreen; break;
    case EnergyLogState::Damaged: state = "Non salvo: file rovinato"; color = kRed; break;
    case EnergyLogState::Failed: state = "Non salvato: microSD?"; color = kRed; break;
  }
  field(kFirstBody + 8, 160, 160, 316, &fonts::DejaVu18, lgfx::top_center, color, kBlack, state);
  drawHeader(statusView(s, nowMs, config::kStaleMs), s.hasBasic, s.basicMs, nowMs);
  if (s.hasBasic) drawNotice(s, nowMs - s.basicMs > config::kStaleMs, nowMs);
  drawPageFooter(vault, Page::Energy);
  gfx_.endWrite();
}

void Display::renderEditor(const char* title, const char* unit, const char* hint, const NumberEditor& editor) {
  char digits[16];
  char cursor[16];
  editor.format(digits, cursor, sizeof(digits));
  gfx_.startWrite();
  useLayout(Layout::Editor);
  field(kFirstBody, 160, 8, 316, &fonts::DejaVu18, lgfx::top_center, kCyan, kBlack, title);
  // Una cifra per campo: la posizione resta fissa e il cursore e' il colore.
  const int count = static_cast<int>(strlen(digits));
  const int step = 32;
  const int left = 160 - count * step / 2 + step / 2;
  for (int i = 0; i < count && i < 9; ++i) {
    const char one[] = {digits[i], '\0'};
    const bool selected = cursor[i] == '^';
    field(kFirstBody + 1 + i, left + i * step, 58, 30, &fonts::DejaVu40, lgfx::top_center, selected ? kBlack : kWhite,
          selected ? kCyan : kBlack, one);
  }
  field(kFirstBody + 10, 160, 112, 316, &fonts::DejaVu24, lgfx::top_center, kWhite, kBlack, unit);
  field(kFirstBody + 11, 160, 156, 316, &fonts::DejaVu12, lgfx::top_center, kAmber, kBlack, hint);
  field(kFirstBody + 12, 160, 180, 316, &fonts::DejaVu12, lgfx::top_center, kGrey, kBlack,
        "30 s senza premere: annulla");
  drawFooter("+1", "OK", "CIFRA");
  gfx_.endWrite();
}

void Display::renderClock(const GpsView& gps) {
  char text[40];
  gfx_.startWrite();
  useLayout(Layout::Clock);
  field(kFirstBody, 160, 8, 316, &fonts::DejaVu18, lgfx::top_center, kCyan, kBlack, "Ora legale automatica");
  field(kFirstBody + 1, 160, 48, 316, &fonts::DejaVu40, lgfx::top_center, kWhite, kBlack,
        gps.automaticSummerTime ? "SI" : "NO");
  if (gps.timeValid) {
    formatLocalTime(text, sizeof(text), gps.utcSeconds, gps.automaticSummerTime);
  } else {
    snprintf(text, sizeof(text), "ora non ancora ricevuta");
  }
  field(kFirstBody + 2, 160, 106, 316, &fonts::DejaVu18, lgfx::top_center, kWhite, kBlack, text);
  field(kFirstBody + 3, 160, 140, 316, &fonts::DejaVu12, lgfx::top_center, kAmber, kBlack,
        gps.automaticSummerTime ? "Cambia da sola a marzo e a ottobre" : "Sempre ora solare, UTC+1");
  field(kFirstBody + 4, 160, 180, 316, &fonts::DejaVu12, lgfx::top_center, kGrey, kBlack, "30 s senza premere: esce");
  drawFooter("CAMBIA", "OK", "");
  gfx_.endWrite();
}

// La licenza ODbL chiede di indicare la fonte dove si usano i dati.
void Display::drawAttribution(uint8_t id, int y, const char* attribution) {
  char lines[2][40];
  splitAttribution(attribution, lines[0], lines[1]);
  for (int i = 0; i < 2; ++i) {
    field(static_cast<uint8_t>(id + i), 160, y + i * 17, 316, &fonts::DejaVu12, lgfx::top_center, kWhite, kBlack, lines[i]);
  }
}

void Display::renderQuestion(const RefuelPrompt& prompt, const char* attribution, const BmsSnapshot& s,
                             bool automaticSummerTime, uint32_t nowMs) {
  const uint32_t utc = prompt.questionMoment().utcSeconds;
  char text[40];
  char clock[8];
  char date[12];
  gfx_.startWrite();
  useLayout(Layout::Question);
  field(kFirstBody, 160, 8, 316, &fonts::DejaVu18, lgfx::top_center, kCyan, kBlack,
        prompt.isReminder() ? "TE LO RICORDO" : "DISTRIBUTORE VICINO");
  field(kFirstBody + 1, 160, 40, 316, &fonts::DejaVu24, lgfx::top_center, kWhite, kBlack, "Hai fatto");
  field(kFirstBody + 2, 160, 70, 316, &fonts::DejaVu24, lgfx::top_center, kWhite, kBlack, "rifornimento?");
  if (utc == 0) {
    snprintf(text, sizeof(text), prompt.isReminder() ? "In una sosta precedente" : "In questa sosta");
  } else {
    formatClock(clock, sizeof(clock), utc, automaticSummerTime);
    formatDate(date, sizeof(date), utc, automaticSummerTime);
    if (prompt.isReminder()) {
      snprintf(text, sizeof(text), "Sosta del %.5s, %s", date, clock);
    } else {
      snprintf(text, sizeof(text), "Sosta delle %s", clock);
    }
  }
  field(kFirstBody + 3, 160, 108, 316, &fonts::DejaVu18, lgfx::top_center, kAmber, kBlack, text);
  drawAttribution(kFirstBody + 4, 143, attribution);
  if (s.hasBasic) drawNotice(s, nowMs - s.basicMs > config::kStaleMs, nowMs);
  drawFooter("NO", "SI", "DOPO");
  gfx_.endWrite();
}

void Display::renderStations(const StationFinder& stations, bool automaticSummerTime) {
  const bool ready = stations.state() == StationFile::Ready;
  const bool damaged = stations.state() == StationFile::Damaged;
  char text[40];
  char date[12];
  gfx_.startWrite();
  useLayout(Layout::Stations);
  field(kFirstBody, 160, 8, 316, &fonts::DejaVu18, lgfx::top_center, kCyan, kBlack, "DISTRIBUTORI");
  if (ready) {
    snprintf(text, sizeof(text), "%lu in elenco", static_cast<unsigned long>(stations.stationCount()));
  } else {
    snprintf(text, sizeof(text), damaged ? "Elenco rovinato" : "Elenco non trovato");
  }
  field(kFirstBody + 1, 160, 46, 316, &fonts::DejaVu24, lgfx::top_center, ready ? kWhite : kAmber, kBlack, text);
  if (ready) {
    formatDate(date, sizeof(date), stations.createdUtc(), automaticSummerTime);
    snprintf(text, sizeof(text), "Dati del %s", date);
  } else {
    snprintf(text, sizeof(text), "Nessuna domanda alle soste.");
  }
  field(kFirstBody + 2, 160, 88, 316, &fonts::DejaVu18, lgfx::top_center, kWhite, kBlack, text);
  if (ready) {
    drawAttribution(kFirstBody + 3, 128, stations.attribution());
  } else {
    field(kFirstBody + 3, 160, 120, 316, &fonts::DejaVu18, lgfx::top_center, kWhite, kBlack, "Il resto funziona. A mano:");
    field(kFirstBody + 4, 160, 146, 316, &fonts::DejaVu18, lgfx::top_center, kWhite, kBlack, "Rifornimento adesso");
  }
  field(kFirstBody + 5, 160, 184, 316, &fonts::DejaVu12, lgfx::top_center, kGrey, kBlack,
        ready ? "Licenza: distributori-licenza.txt" : "Si prepara dal computer");
  drawFooter("", "OK", "");
  gfx_.endWrite();
}

void Display::drawHeader(const StatusView& view, bool hasData, uint32_t dataMs, uint32_t nowMs) {
  const uint16_t color = view.health == Health::Good ? kGreen : view.health == Health::Bad ? kRed : kAmber;
  const uint16_t ink = color == kRed ? kWhite : kBlack;
  if (!fields_[kState].drawn || fields_[kState].background != color) {
    gfx_.fillRect(0, 0, 320, kHeaderHeight, color);
    fields_[kAge].drawn = false;
  }
  char text[40];
  field(kState, 6, 5, 158, &fonts::DejaVu18, lgfx::top_left, ink, color, view.title);

  if (hasData) {
    char age[12];
    formatAge(age, sizeof(age), nowMs - dataMs);
    snprintf(text, sizeof(text), "dato %s fa", age);
  } else {
    text[0] = '\0';
  }
  field(kAge, 314, 5, hasData ? 148 : 0, &fonts::DejaVu18, lgfx::top_right, ink, color, text);
}

void Display::drawFooter(const char* a, const char* b, const char* c) {
  const FieldId ids[] = {kButtonA, kButtonB, kButtonC};
  const char* labels[] = {a, b, c};
  const int widths[] = {116, 66, 116};
  for (int i = 0; i < 3; ++i) {
    // I riquadri hanno sempre lo stesso sfondo: basta pulirli quando cambia il testo.
    if (!fields_[ids[i]].drawn || strcmp(fields_[ids[i]].text, labels[i]) != 0) {
      gfx_.fillRect(kButtonX[i] - widths[i] / 2, kFooterTop, widths[i], 240 - kFooterTop, kDark);
      fields_[ids[i]].drawn = false;
    }
    field(ids[i], kButtonX[i], kFooterTop + 5, 0, &fonts::DejaVu18, lgfx::top_center, kWhite, kDark, labels[i]);
  }
}

void Display::drawDiary(const Vault& vault) {
  const char* title = "";
  const char* lines[3] = {"", "", ""};
  switch (vault.state()) {
    case VaultState::NotConfigured:
      title = "Non salvo nulla";
      lines[0] = "Posizioni e viaggi non";
      lines[1] = "vengono registrati.";
      lines[2] = "MENU per attivarlo";
      break;
    case VaultState::Recording:
      title = "Registro";
      lines[0] = "Viaggi, soste, rifornimenti.";
      lines[1] = "Qui non si rileggono.";
      if (vault.pendingRefuel()) lines[2] = "Rifornimento da completare";
      break;
    case VaultState::NoCard:
      title = "Senza microSD";
      lines[0] = "Non registro nulla.";
      lines[1] = "Inseriscila, poi MENU";
      break;
    case VaultState::FileMissing:
      title = "Diario non trovato";
      lines[0] = "Non registro nulla.";
      lines[1] = "E' la microSD giusta?";
      break;
    case VaultState::FileShortened:
      title = "Mancano delle righe";
      lines[0] = "Non registro nulla.";
      lines[1] = "Apri MENU per decidere";
      break;
    case VaultState::KeyError:
      title = "Chiave illeggibile";
      lines[0] = "Non registro nulla.";
      lines[1] = "Apri MENU per decidere";
      break;
  }
  field(kFirstBody, 160, 48, 316, &fonts::DejaVu24, lgfx::top_center, kWhite, kBlack, title);
  for (int i = 0; i < 3; ++i) {
    field(static_cast<uint8_t>(kFirstBody + 1 + i), 160, 92 + i * 27, 316, &fonts::DejaVu18, lgfx::top_center,
          i == 2 ? kAmber : kGrey, kBlack, lines[i]);
  }
}

void Display::renderSetup(const SetupMenu& menu) {
  MenuView view;
  menu.view(view);
  if (menu.special() == SetupMenu::Special::None) {
    renderMenu(view, NumberEditor());
    return;
  }
  gfx_.startWrite();
  if (menu.special() == SetupMenu::Special::Qr) {
    // Il testo del codice non passa mai da fields_ ne' dal log.
    const bool changed = layout_ != Layout::Qr;
    useLayout(Layout::Qr);
    if (changed) {
      gfx_.fillRect(0, 0, 320, kFooterTop, kWhite);
      gfx_.qrcode(menu.qrText(), 62, 9, 196, 6);
    }
  } else {
    useLayout(Layout::Words);
    char text[16];
    for (size_t i = 0; i < kWordCount; ++i) {
      snprintf(text, sizeof(text), "%2u %s", static_cast<unsigned>(i + 1), menu.word(i));
      field(static_cast<uint8_t>(kFirstBody + i), i < 6 ? 8 : 166, 8 + static_cast<int>(i % 6) * 33, 150,
            &fonts::DejaVu18, lgfx::top_left, kWhite, kBlack, text);
    }
    memset(text, 0, sizeof(text));
  }
  drawFooter(view.buttonA, view.buttonB, view.buttonC);
  gfx_.endWrite();
}

void Display::renderMenu(const MenuView& m, const NumberEditor& editor) {
  if (m.editing) {
    renderEditor(m.title, m.unit, m.hint, editor);
    return;
  }
  gfx_.startWrite();
  useLayout(Layout::Menu);
  field(kFirstBody, 160, 8, 316, &fonts::DejaVu18, lgfx::top_center, kCyan, kBlack, m.title);
  for (size_t i = 0; i < MenuView::kLines; ++i) {
    const int y = 38 + static_cast<int>(i) * 28;
    const bool selected = i < m.lineCount && i == m.selected;
    Field& f = fields_[kFirstBody + 1 + i];
    const uint16_t background = selected ? kCyan : kBlack;
    if (!f.drawn || f.background != background) {
      gfx_.fillRect(4, y - 3, 312, 27, background);
      f.drawn = false;
    }
    field(static_cast<uint8_t>(kFirstBody + 1 + i), 12, y, 300, &fonts::DejaVu18, lgfx::top_left,
          selected ? kBlack : kWhite, background, i < m.lineCount ? m.lines[i] : "");
  }
  field(kFirstBody + 6, 160, 190, 316, &fonts::DejaVu12, lgfx::top_center, kAmber, kBlack, m.hint);
  drawFooter(m.buttonA, m.buttonB, m.buttonC);
  gfx_.endWrite();
}

void Display::drawGps(const GpsView& g, uint32_t nowMs) {
  const bool fresh = gpsFresh(g, nowMs);
  const uint16_t normal = fresh ? kWhite : kGrey;
  char text[40];
  char number[16];
  char other[16];
  if (!g.enabled) {
    const char* lines[] = {"Modulo GPS non configurato", "Vedi docs/m2-gps-odometer.md"};
    field(kFirstBody, 160, 80, 316, &fonts::DejaVu18, lgfx::top_center, kWhite, kBlack, lines[0]);
    field(kFirstBody + 1, 160, 108, 316, &fonts::DejaVu12, lgfx::top_center, kAmber, kBlack, lines[1]);
    return;
  }
  // Velocita' solo se attuale: un numero vecchio qui sarebbe pericoloso.
  if (fresh) {
    snprintf(text, sizeof(text), "%ld", static_cast<long>((g.speedMmS * 36L + 5000) / 10000));
  } else {
    snprintf(text, sizeof(text), "--");
  }
  gfx_.setClipRect(0, kHeaderHeight, 160, 74);
  field(kFirstBody, 154, 28, 150, &fonts::DejaVu72, lgfx::top_right, normal, kBlack, text);
  gfx_.clearClipRect();
  field(kFirstBody + 1, 164, 66, 60, &fonts::DejaVu18, lgfx::top_left, normal, kBlack, "km/h");

  snprintf(text, sizeof(text), "%u sat", g.satellites);
  field(kFirstBody + 2, 314, 34, 90, &fonts::DejaVu18, lgfx::top_right, normal, kBlack, text);
  if (g.hdopCenti > 0) {
    formatMilli(number, sizeof(number), g.hdopCenti * 10, 1);
    snprintf(text, sizeof(text), "HDOP %s", number);
  } else {
    snprintf(text, sizeof(text), "HDOP --");
  }
  field(kFirstBody + 3, 314, 80, 96, &fonts::DejaVu12, lgfx::top_right, normal, kBlack, text);
  if (g.timeValid) {
    formatLocalTime(text, sizeof(text), g.utcSeconds, g.automaticSummerTime);
  } else {
    snprintf(text, sizeof(text), "--:--");
  }
  field(kFirstBody + 4, 314, 58, 90, &fonts::DejaVu12, lgfx::top_right, normal, kBlack, text);

  if (g.odometerSet) {
    snprintf(text, sizeof(text), "Odo ~%lu km", static_cast<unsigned long>(g.odometerMetres / 1000));
  } else {
    snprintf(text, sizeof(text), "Odo da impostare");
  }
  field(kFirstBody + 5, 160, 103, 316, &fonts::DejaVu24, lgfx::top_center, g.odometerSet ? kWhite : kAmber, kBlack, text);
  snprintf(text, sizeof(text), "Da acceso %.1f km", g.sessionMetres / 1000);
  field(kFirstBody + 6, 160, 132, 316, &fonts::DejaVu18, lgfx::top_center, kWhite, kBlack, text);
  // La posizione si alterna ai contatori della prova, uno ogni tre secondi.
  const uint8_t turn = static_cast<uint8_t>(nowMs / kDiagnosticMs % (kDiagnosticLines + 1));
  if (turn > 0) {
    formatDiagnostic(text, sizeof(text), g, turn - 1);
  } else if (g.everFixed) {
    formatDegrees(number, sizeof(number), g.position.latE7, 'N', 'S');
    formatDegrees(other, sizeof(other), g.position.lonE7, 'E', 'W');
    snprintf(text, sizeof(text), "%s  %s", number, other);
  } else {
    snprintf(text, sizeof(text), "posizione sconosciuta");
  }
  field(kFirstBody + 7, 160, 159, 316, &fonts::DejaVu18, lgfx::top_center, turn > 0 ? kWhite : normal, kBlack, text);
}

void Display::drawNotice(const BmsSnapshot& s, bool stale, uint32_t nowMs) {
  const NoticeList notices(s);
  const size_t index = notices.indexAt(nowMs, config::kNoticePeriodMs);
  const bool alarm = notices.count() > 0 && notices.at(index).level == Notice::Level::Alarm;
  const uint16_t background = notices.count() == 0 ? kBlack : stale ? kDark : alarm ? kRed : kAmber;
  const uint16_t ink = background == kAmber ? kBlack : kWhite;
  char text[40] = "";
  if (notices.count() > 1) {
    snprintf(text, sizeof(text), "%s %u/%u", notices.at(index).text, static_cast<unsigned>(index + 1),
             static_cast<unsigned>(notices.count()));
  } else if (notices.count() == 1) {
    snprintf(text, sizeof(text), "%s", notices.at(index).text);
  }
  if (!fields_[kNotice].drawn || fields_[kNotice].background != background || strcmp(fields_[kNotice].text, text) != 0) {
    gfx_.fillRect(0, kNoticeTop, 320, kNoticeHeight, background);
    fields_[kNotice].drawn = false;
  }
  field(kNotice, 160, kNoticeTop + 2, 316, &fonts::DejaVu18, lgfx::top_center, ink, background, text);
}

void Display::drawStatus(const BmsSnapshot& s) {
  const char* title = s.state == LinkState::Retrying || s.state == LinkState::Disconnected ? s.detail : stateTitle(s.state);
  field(kFirstBody, 160, 40, 316, &fonts::DejaVu18, lgfx::top_center, kWhite, kBlack, title);
  field(kFirstBody + 1, 160, 66, 316, &fonts::DejaVu18, lgfx::top_center, kCyan, kBlack, BMS_NAME);
  const char* hints[] = {"Chiudi l'app BMS sul telefono:", "la batteria accetta un solo", "collegamento alla volta."};
  for (int i = 0; i < 3; ++i) {
    field(kFirstBody + 2 + i, 160, 104 + i * 25, 316, &fonts::DejaVu18, lgfx::top_center, kAmber, kBlack, hints[i]);
  }
  field(kFirstBody + 5, 160, 190, 0, &fonts::DejaVu12, lgfx::top_center, kGrey, kBlack, "SCBB " SCBB_VERSION);
}

void Display::drawBattery(const BmsSnapshot& s, bool stale) {
  const jbd::BasicInfo& b = s.basic;
  const Flow flow = flowOf(b.currentMa, config::kIdleCurrentMa);
  const uint16_t normal = stale ? kGrey : kWhite;
  const uint16_t flowInk = stale ? kGrey : flowColor(flow);
  char text[40];
  char number[12];
  char number2[12];

  snprintf(text, sizeof(text), "%u%%", b.socPercent);
  // "100%" nel carattere grande coprirebbe i watt: solo li' si usa il 56.
  const bool full = b.socPercent >= 100;
  Field& soc = fields_[kFirstBody];
  if (soc.drawn && (strlen(soc.text) == 4) != full) {
    gfx_.fillRect(0, kHeaderHeight, 208, 74, kBlack);
    soc.drawn = false;
  }
  gfx_.setClipRect(0, kHeaderHeight, 208, 74);  // il riquadro del carattere e' piu' alto delle cifre
  field(kFirstBody, 6, full ? 37 : 28, 200, full ? &fonts::DejaVu56 : &fonts::DejaVu72, lgfx::top_left, normal, kBlack,
        text);
  gfx_.clearClipRect();

  field(kFirstBody + 1, 314, 38, 98, &fonts::DejaVu18, lgfx::top_right, flowInk, kBlack, toString(flow));
  formatMilli(number, sizeof(number), b.powerMw(), 0, true);
  snprintf(text, sizeof(text), "%s W", number);
  field(kFirstBody + 2, 314, 63, 104, &fonts::DejaVu24, lgfx::top_right, flowInk, kBlack, text);

  formatMilli(number, sizeof(number), b.remainingMah, 1);
  formatMilli(number2, sizeof(number2), b.nominalMah, 0);
  snprintf(text, sizeof(text), "%s / %s Ah", number, number2);
  field(kFirstBody + 3, 160, 103, 312, &fonts::DejaVu24, lgfx::top_center, normal, kBlack, text);

  formatMilli(number, sizeof(number), b.voltageMv, 2);
  snprintf(text, sizeof(text), "%s V", number);
  field(kFirstBody + 4, 6, 130, 150, &fonts::DejaVu24, lgfx::top_left, normal, kBlack, text);

  formatMilli(number, sizeof(number), b.currentMa, 1, true);
  snprintf(text, sizeof(text), "%s A", number);
  field(kFirstBody + 5, 314, 130, 150, &fonts::DejaVu24, lgfx::top_right, flowInk, kBlack, text);

  if (b.tempCount == 0) {
    snprintf(text, sizeof(text), "Temp --");
  } else {
    // Con piu' sensori si mostrano i primi due; gli altri sono nel log.
    formatMilli(number, sizeof(number), b.tempDeciC[0] * 100, 1);
    if (b.tempCount > 1) {
      formatMilli(number2, sizeof(number2), b.tempDeciC[1] * 100, 1);
      snprintf(text, sizeof(text), "Temp %s / %s C", number, number2);
    } else {
      snprintf(text, sizeof(text), "Temp %s C", number);
    }
  }
  field(kFirstBody + 6, 160, 157, 312, &fonts::DejaVu24, lgfx::top_center, normal, kBlack, text);
}

void Display::drawCells(const BmsSnapshot& s, bool stale) {
  const jbd::CellVoltages& c = s.cells;
  const uint16_t normal = stale ? kGrey : kWhite;
  char text[40];
  char number[12];
  for (uint8_t i = 0; i < 4; ++i) {
    const int y = 32 + i * 30;
    const bool present = s.hasCells && i < c.count;
    const bool isMin = present && c.deltaMv() > 0 && i == c.minIndex;
    const bool isMax = present && c.deltaMv() > 0 && i == c.maxIndex;
    const uint16_t ink = stale ? kGrey : isMin ? kAmber : isMax ? kGreen : normal;
    if (present) {
      formatMilli(number, sizeof(number), c.mv[i], 3);
      snprintf(text, sizeof(text), "%u:  %s V", i + 1, number);
    } else {
      snprintf(text, sizeof(text), "%u:  --", i + 1);
    }
    field(kFirstBody + 2 * i, 20, y, 200, &fonts::DejaVu24, lgfx::top_left, ink, kBlack, text);
    field(kFirstBody + 2 * i + 1, 300, y, 70, &fonts::DejaVu24, lgfx::top_right, ink, kBlack,
          isMin ? "MIN" : isMax ? "MAX" : "");
  }
  if (!s.hasCells) {
    snprintf(text, sizeof(text), "Celle non ricevute");
  } else if (c.count > 4) {
    snprintf(text, sizeof(text), "Delta %u mV su %u celle", c.deltaMv(), c.count);
  } else {
    snprintf(text, sizeof(text), "Delta %u mV", c.deltaMv());
  }
  field(kFirstBody + 8, 160, 155, 312, &fonts::DejaVu24, lgfx::top_center, normal, kBlack, text);
}

void Display::fatal(const char* message) {
  layout_ = Layout::None;
  gfx_.fillScreen(kRed);
  gfx_.setFont(&fonts::DejaVu18);
  gfx_.setTextPadding(0);
  gfx_.setTextDatum(lgfx::middle_center);
  gfx_.setTextColor(kWhite, kRed);
  gfx_.drawString(message, 160, 120);
}
