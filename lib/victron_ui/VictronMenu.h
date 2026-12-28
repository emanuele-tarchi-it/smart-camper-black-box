// Menu della pagina VICTRON: inserire le chiavi dal cavo USB, o dimenticarle.
// La chiave si accetta solo mentre qualcuno ha aperto questa schermata con i
// pulsanti. Non appare mai sul display ne' nel log.
#pragma once
#include "MenuView.h"
#include "VictronWatch.h"

class VictronMenu {
 public:
  enum class Line : uint8_t { Ignored, Saved, Invalid, NotSaved };
  static const uint32_t kReceiveTimeoutMs = 180000;  // il tempo di scrivere 32 cifre

  explicit VictronMenu(victron::VictronWatch& watch)
      : watch_(watch), screen_(Screen::Closed), selected_(0), slot_(victron::Slot::Shunt), message_() {}

  bool open() const { return screen_ != Screen::Closed; }
  void start() { go(Screen::Main); }
  void close() { go(Screen::Closed); }
  void pressA();
  void pressB();
  void pressC();
  void view(MenuView& out) const;

  bool receiving() const { return screen_ == Screen::Receiving; }
  victron::Slot slot() const { return slot_; }
  // Una riga "VKEY <32 cifre>" arrivata dal cavo. Viene cancellata in ogni caso.
  Line onLine(char* line);

 private:
  enum class Screen : uint8_t { Closed, Main, Warning, Receiving, Forget, Message };
  enum class Item : uint8_t { ShuntKey, OrionKey, Forget, Exit };
  static const size_t kMaxItems = 4;
  size_t buildItems(Item (&items)[kMaxItems]) const;
  size_t choices() const;
  void move(bool forward);
  void go(Screen screen);
  void message(const char* title, const char* first, const char* second = "");

  victron::VictronWatch& watch_;
  Screen screen_;
  size_t selected_;
  victron::Slot slot_;
  char message_[3][32];
};
