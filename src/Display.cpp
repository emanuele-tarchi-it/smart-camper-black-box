#include "Display.h"

#include <stdio.h>
#include <string.h>

#include "Config.h"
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

void Display::render(const BmsSnapshot& s, Page page, uint32_t nowMs) {
  const bool cellsPage = page == Page::Cells;
  const uint32_t dataMs = cellsPage ? s.cellsMs : s.basicMs;
  const bool hasData = s.hasBasic && (!cellsPage || s.hasCells);
  const bool stale = nowMs - dataMs > (cellsPage ? config::kStaleMs + config::kCellsPeriodMs : config::kStaleMs);

  gfx_.startWrite();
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
  drawHeader(s, hasData, dataMs, nowMs);
  drawFooter(page, s.hasBasic);
  if (s.hasBasic) drawNotice(s, nowMs - s.basicMs > config::kStaleMs, nowMs);
  gfx_.endWrite();
}

void Display::drawHeader(const BmsSnapshot& s, bool hasData, uint32_t dataMs, uint32_t nowMs) {
  const StatusView view = statusView(s, nowMs, config::kStaleMs);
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
  field(kAge, 314, 5, 148, &fonts::DejaVu18, lgfx::top_right, ink, color, text);
}

void Display::drawFooter(Page page, bool pagesAvailable) {
  if (!pagesAvailable) return;
  const bool battery = page == Page::Battery;
  const FieldId ids[] = {kButtonA, kButtonC};
  const int centers[] = {kButtonX[0], kButtonX[2]};
  const char* labels[] = {"BATTERIA", "CELLE"};
  const bool active[] = {battery, !battery};
  for (int i = 0; i < 2; ++i) {
    const uint16_t background = active[i] ? kCyan : kDark;
    if (!fields_[ids[i]].drawn || fields_[ids[i]].background != background) {
      gfx_.fillRect(centers[i] - 58, kFooterTop, 116, 240 - kFooterTop, background);
    }
    field(ids[i], centers[i], kFooterTop + 5, 0, &fonts::DejaVu18, lgfx::top_center, active[i] ? kBlack : kWhite,
          background, labels[i]);
  }
  if (!fields_[kButtonB].drawn) gfx_.fillRect(kButtonX[1] - 33, kFooterTop, 66, 240 - kFooterTop, kDark);
  field(kButtonB, kButtonX[1], kFooterTop + 5, 0, &fonts::DejaVu18, lgfx::top_center, kWhite, kDark, "LUCE");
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
  field(kFirstBody, 160, 52, 316, &fonts::DejaVu18, lgfx::top_center, kWhite, kBlack, title);
  field(kFirstBody + 1, 160, 82, 316, &fonts::DejaVu18, lgfx::top_center, kCyan, kBlack, BMS_NAME);
  const char* hints[] = {"Chiudi l'app BMS sul telefono:", "la batteria accetta un solo", "collegamento alla volta."};
  for (int i = 0; i < 3; ++i) {
    field(kFirstBody + 2 + i, 160, 132 + i * 26, 316, &fonts::DejaVu18, lgfx::top_center, kAmber, kBlack, hints[i]);
  }
  field(kFirstBody + 5, 160, 222, 0, &fonts::DejaVu12, lgfx::top_center, kGrey, kBlack, "SCBB " SCBB_VERSION);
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
