// Menu del diario con tre pulsanti. Decide e salva; disegnare spetta al display.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "Diary.h"
#include "NumberEditor.h"

struct MenuView {
  static const size_t kLines = 5;
  char title[32];
  char lines[kLines][32];
  size_t lineCount;
  size_t selected;       // riga evidenziata
  bool editing;          // mostra l'editor invece delle righe
  const char* unit;
  char hint[40];
  const char* buttonA;
  const char* buttonB;
  const char* buttonC;
};

class DiaryMenu {
 public:
  explicit DiaryMenu(Diary& diary);

  bool open() const { return screen_ != Screen::Closed; }
  void start();
  void close() { screen_ = Screen::Closed; }
  void pressA();
  void pressC();
  // now serve per "rifornimento adesso".
  void pressB(const Moment& now);
  void view(MenuView& out) const;
  const NumberEditor& editor() const { return editor_; }

 private:
  enum class Screen : uint8_t { Closed, Main, PickPending, PickStop, Litres, Cost, AskOdometer, Odometer, FullTank, Message };
  enum class Item : uint8_t { RefuelNow, Complete, FromStop, Exit };
  size_t buildItems(Item (&items)[4]) const;
  size_t choices() const;
  size_t openStops() const;
  const Stop* stopChoice(size_t index) const;
  void edit(Screen screen);
  void message(const char* title, const char* text);

  Diary& diary_;
  Screen screen_;
  size_t selected_;
  uint32_t refuelId_;
  RefuelDetails details_;
  NumberEditor editor_;
  char messageTitle_[32];
  char messageText_[32];
};

// "22/12 14:05" in ora UTC, o "ora ignota".
void formatDateTime(char* out, size_t size, uint32_t utcSeconds);
