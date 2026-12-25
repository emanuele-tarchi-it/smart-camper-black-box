// Interfaccia 320x240. Ridisegna solo i campi cambiati: niente sfarfallio e
// niente buffer a schermo intero, che senza PSRAM costerebbe 150 KB.
// Dipende da M5GFX ma non dal BLE: tools/ui_preview la disegna anche su PC.
#pragma once
#include <M5GFX.h>

#include "BmsSnapshot.h"
#include "Diary.h"
#include "DiaryMenu.h"
#include "GpsView.h"
#include "NumberEditor.h"
#include "VaultMenu.h"

enum class Page : uint8_t { Battery, Cells, Gps, Diary };
const uint8_t kPageCount = 4;
// Il diario mostra anche quanti rifornimenti restano da completare.
// Un "!" avvisa che il diario e' attivo ma non sta registrando.
void pageName(char* out, size_t size, Page page, size_t pendingRefuels, bool suspended);
Page nextPage(Page page);
Page previousPage(Page page);

class Display {
 public:
  explicit Display(lgfx::LovyanGFX& gfx) : gfx_(gfx), layout_(Layout::None), fields_() {}
  void render(const BmsSnapshot& snapshot, const GpsView& gps, const Diary& diary, const Vault& vault, Page page,
              uint32_t nowMs);
  void renderMenu(const MenuView& menu, const NumberEditor& editor);
  void renderVaultMenu(const VaultMenu& menu, uint32_t nowMs);
  // Inserimento di un numero. hint spiega che cosa si sta scrivendo.
  void renderEditor(const char* title, const char* unit, const char* hint, const NumberEditor& editor,
                    bool masked = false);
  void fatal(const char* message);

 private:
  enum class Layout : uint8_t { None, Status, Battery, Cells, GpsOff, Gps, Diary, DiaryClosed, Menu, Editor, Qr, Words };
  static const uint8_t kFieldCount = 20;
  struct Field {
    char text[40];
    uint16_t color;
    uint16_t background;
    bool drawn;
  };

  void useLayout(Layout layout);
  void drawHeader(const StatusView& view, bool hasData, uint32_t dataMs, uint32_t nowMs);
  void drawFooter(const char* a, const char* b, const char* c);
  void drawDiary(const Diary& diary, const GpsView& gps);
  void drawDiaryClosed(const Vault& vault);
  void drawGps(const GpsView& gps, uint32_t nowMs);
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
