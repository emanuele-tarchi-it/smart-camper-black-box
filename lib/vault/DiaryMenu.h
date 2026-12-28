// Menu del diario mentre registra. Aggiunge soltanto: non mostra ne' viaggi, ne'
// soste, ne' rifornimenti passati. Decide e salva; disegnare spetta al display.
#pragma once
#include "MenuView.h"
#include "NumberEditor.h"
#include "Vault.h"

class DiaryMenu {
 public:
  DiaryMenu(Vault& vault, DiaryWriter& diary);

  bool open() const { return screen_ != Screen::Closed; }
  void start();
  void close();
  void pressA();
  void pressC();
  // now serve per "rifornimento adesso" e come punto di partenza dei chilometri.
  void pressB(const Moment& now);
  // Salva un rifornimento, lo segna da completare e mostra l'esito. Usato anche
  // dalla domanda accanto a un distributore. false = non salvato.
  bool saveRefuel(const Moment& when);
  void view(MenuView& out) const;
  const NumberEditor& editor() const { return editor_; }
  // true una volta sola, se e' stato scelto "Codice perso".
  bool takeNewDiaryRequest() {
    const bool wanted = newDiary_;
    newDiary_ = false;
    return wanted;
  }

  // true una volta sola, dopo un "Rifornimento adesso" salvato.
  bool takeManualRefuel() {
    const bool saved = manualRefuel_;
    manualRefuel_ = false;
    return saved;
  }
  // true una volta sola, se e' stato scelto "Distributori".
  bool takeStationsRequest() {
    const bool wanted = stations_;
    stations_ = false;
    return wanted;
  }

 private:
  enum class Screen : uint8_t { Closed, Main, Litres, Cost, AskOdometer, Odometer, FullTank, Message };
  enum class Item : uint8_t { RefuelNow, Complete, Stations, NewDiary, Exit };
  static const size_t kMaxItems = 5;
  size_t buildItems(Item (&items)[kMaxItems]) const;
  size_t choices() const;
  bool editingNumber() const { return screen_ == Screen::Litres || screen_ == Screen::Cost || screen_ == Screen::Odometer; }
  void go(Screen screen);
  void message(const char* title, const char* first, const char* second = "");

  Vault& vault_;
  DiaryWriter& diary_;
  Screen screen_;
  size_t selected_;
  RefuelDetails details_;
  NumberEditor editor_;
  bool newDiary_, manualRefuel_, stations_;
  char message_[3][32];
};
