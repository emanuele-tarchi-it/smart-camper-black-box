// Interfaccia 320x240. Ridisegna solo i campi cambiati: niente sfarfallio e
// niente buffer a schermo intero, che senza PSRAM costerebbe 150 KB.
// Dipende da M5GFX ma non dal BLE: tools/ui_preview la disegna anche su PC.
#pragma once
#include <M5GFX.h>

#include "BmsSnapshot.h"

enum class Page : uint8_t { Battery, Cells };

class Display {
 public:
  explicit Display(lgfx::LovyanGFX& gfx) : gfx_(gfx), layout_(Layout::None), fields_() {}
  void render(const BmsSnapshot& snapshot, Page page, uint32_t nowMs);
  void fatal(const char* message);

 private:
  enum class Layout : uint8_t { None, Status, Battery, Cells };
  static const uint8_t kFieldCount = 16;
  struct Field {
    char text[40];
    uint16_t color;
    uint16_t background;
    bool drawn;
  };

  void useLayout(Layout layout);
  void drawHeader(const BmsSnapshot& s, bool hasData, uint32_t dataMs, uint32_t nowMs);
  void drawFooter(Page page, bool pagesAvailable);
  void drawNotice(const BmsSnapshot& s, bool stale, uint32_t nowMs);
  void drawStatus(const BmsSnapshot& s);
  void drawBattery(const BmsSnapshot& s, bool stale);
  void drawCells(const BmsSnapshot& s, bool stale);
  // Scrive in un riquadro; se testo e colori sono gli stessi non fa nulla.
  void field(uint8_t id, int x, int y, int width, const lgfx::IFont* font, lgfx::textdatum_t datum, uint16_t color,
             uint16_t background, const char* text);

  lgfx::LovyanGFX& gfx_;
  Layout layout_;
  Field fields_[kFieldCount];
};
