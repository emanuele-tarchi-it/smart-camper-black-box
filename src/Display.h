// Interfaccia 320x240. Ridisegna solo i campi cambiati: niente sfarfallio e
// niente buffer a schermo intero, che senza PSRAM costerebbe 150 KB.
// Dipende da M5GFX ma non dal BLE: tools/ui_preview la disegna anche su PC.
#pragma once
#include <M5GFX.h>

#include "BmsSnapshot.h"
#include "DiaryMenu.h"
#include "EnergyLog.h"
#include "GpsView.h"
#include "NumberEditor.h"
#include "RefuelPrompt.h"
#include "SetupMenu.h"
#include "StationFinder.h"

enum class Page : uint8_t { Battery, Cells, Energy, Gps, Diary };
const uint8_t kPageCount = 5;
// "DIARIO 1": c'e' un rifornimento da completare. "DIARIO !": attivo, ma non registra.
void pageName(char* out, size_t size, Page page, const Vault& vault);
Page nextPage(Page page);
Page previousPage(Page page);

class Display {
 public:
  explicit Display(lgfx::LovyanGFX& gfx) : gfx_(gfx), layout_(Layout::None), fields_() {}
  void render(const BmsSnapshot& snapshot, const GpsView& gps, const Vault& vault, Page page, uint32_t nowMs);
  // Energia passata dalla batteria: sessione in corso e totale dall'accensione.
  void renderEnergy(const BmsSnapshot& snapshot, const EnergyMeter& meter, const EnergyLog& log, const Vault& vault, uint32_t nowMs);
  void renderMenu(const MenuView& menu, const NumberEditor& editor);
  void renderSetup(const SetupMenu& menu);
  // Inserimento di un numero. hint spiega che cosa si sta scrivendo.
  void renderEditor(const char* title, const char* unit, const char* hint, const NumberEditor& editor);
  // Impostazione dell'ora legale, con l'ora che ne risulta.
  void renderClock(const GpsView& gps);
  // "Hai fatto rifornimento?", con la fonte dei dati e gli avvisi della batteria.
  void renderQuestion(const RefuelPrompt& prompt, const char* attribution, const BmsSnapshot& snapshot,
                      bool automaticSummerTime, uint32_t nowMs);
  // Stato, data, fonte e licenza del file dei distributori.
  void renderStations(const StationFinder& stations, bool automaticSummerTime);
  void fatal(const char* message);

 private:
  enum class Layout : uint8_t { None, Status, Battery, Cells, GpsOff, Gps, Diary, Menu, Editor, Qr, Words, Clock, Question, Stations, Energy };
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
  void drawPageFooter(const Vault& vault, Page page);
  void drawDiary(const Vault& vault);
  void drawGps(const GpsView& gps, uint32_t nowMs);
  void drawAttribution(uint8_t id, int y, const char* attribution);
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
