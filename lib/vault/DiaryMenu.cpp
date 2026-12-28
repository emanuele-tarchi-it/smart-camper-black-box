#include "DiaryMenu.h"

#include <stdio.h>
#include <string.h>

DiaryMenu::DiaryMenu(Vault& vault, DiaryWriter& diary)
    : vault_(vault), diary_(diary), screen_(Screen::Closed), selected_(0), details_(), editor_(), newDiary_(false),
      manualRefuel_(false), stations_(false), message_() {}

void DiaryMenu::go(Screen screen) {
  screen_ = screen;
  selected_ = 0;
}

void DiaryMenu::start() { go(Screen::Main); }

void DiaryMenu::close() {
  go(Screen::Closed);
  details_ = RefuelDetails();
}

void DiaryMenu::message(const char* title, const char* first, const char* second) {
  go(Screen::Message);
  snprintf(message_[0], sizeof(message_[0]), "%s", title);
  snprintf(message_[1], sizeof(message_[1]), "%s", first);
  snprintf(message_[2], sizeof(message_[2]), "%s", second);
}

size_t DiaryMenu::buildItems(Item (&items)[kMaxItems]) const {
  size_t count = 0;
  items[count++] = Item::RefuelNow;
  if (vault_.pendingRefuel() != 0) items[count++] = Item::Complete;
  items[count++] = Item::Stations;
  items[count++] = Item::NewDiary;
  items[count++] = Item::Exit;
  return count;
}

size_t DiaryMenu::choices() const {
  Item items[kMaxItems];
  if (screen_ == Screen::Main) return buildItems(items);
  return screen_ == Screen::AskOdometer || screen_ == Screen::FullTank ? 2 : 0;
}

bool DiaryMenu::saveRefuel(const Moment& when) {
  const bool older = vault_.pendingRefuel() != 0;
  const uint32_t number = diary_.addRefuel(when);
  if (number == 0) {
    message("NON SALVATO", "Controlla la microSD.");
    return false;
  }
  vault_.setPendingRefuel(number);
  message("RIFORNIMENTO SALVATO", "Litri e costo quando vuoi.", older ? "Quello prima: con l'app." : "");
  return true;
}

void DiaryMenu::pressA() {
  if (editingNumber()) {
    editor_.increment();
  } else if (screen_ == Screen::Message) {
    close();
  } else if (choices() > 0) {
    selected_ = (selected_ + choices() - 1) % choices();
  }
}

void DiaryMenu::pressC() {
  if (editingNumber()) {
    editor_.nextDigit();
  } else if (screen_ == Screen::Message) {
    close();
  } else if (choices() > 0) {
    selected_ = (selected_ + 1) % choices();
  }
}

void DiaryMenu::pressB(const Moment& now) {
  switch (screen_) {
    case Screen::Closed: break;
    case Screen::Message: close(); break;
    case Screen::Main: {
      Item items[kMaxItems];
      const size_t count = buildItems(items);
      switch (items[selected_ < count ? selected_ : count - 1]) {
        case Item::RefuelNow: manualRefuel_ = saveRefuel(now); break;
        case Item::Complete:
          details_ = RefuelDetails();
          details_.fullTank = -1;
          go(Screen::Litres);
          editor_.begin(0, 5, 2);
          break;
        case Item::Stations:
          stations_ = true;
          close();
          break;
        case Item::NewDiary:
          newDiary_ = true;
          close();
          break;
        case Item::Exit: close(); break;
      }
      break;
    }
    case Screen::Litres:
      details_.centilitres = editor_.value();
      go(Screen::Cost);
      editor_.begin(0, 5, 2);
      break;
    case Screen::Cost:
      details_.costCents = editor_.value();
      go(Screen::AskOdometer);
      break;
    case Screen::AskOdometer:
      if (selected_ == 0) {
        go(Screen::Odometer);
        editor_.begin(now.odometerMetres / 1000, 6, 0);  // il valore di adesso, gia' visibile nella pagina GPS
      } else {
        go(Screen::FullTank);
      }
      break;
    case Screen::Odometer:
      details_.odometerKm = editor_.value();
      go(Screen::FullTank);
      break;
    case Screen::FullTank:
      details_.fullTank = selected_ == 0 ? 1 : 0;
      if (diary_.completeRefuel(vault_.pendingRefuel(), details_) == 0) {
        message("NON SALVATO", "Controlla la microSD.");
      } else if (details_.complete()) {
        vault_.setPendingRefuel(0);
        message("RIFORNIMENTO COMPLETO", "");
      } else {
        message("SALVATO IN PARTE", "Puoi aggiungere il resto.");
      }
      details_ = RefuelDetails();
      break;
  }
}

void DiaryMenu::view(MenuView& v) const {
  memset(&v, 0, sizeof(v));
  v.buttonA = "SU";
  v.buttonB = "OK";
  v.buttonC = "GIU";
  v.unit = "";
  v.selected = selected_;
  const char* title = "";
  const char* hint = "";
  const size_t size = sizeof(v.lines[0]);
  for (size_t i = 0; i < choices(); ++i) {
    char* line = v.lines[v.lineCount++];
    if (screen_ == Screen::Main) {
      Item items[kMaxItems];
      buildItems(items);
      const char* names[] = {"Rifornimento adesso", "Completa l'ultimo", "Distributori", "Ho perso il codice", "Esci"};
      snprintf(line, size, "%s", names[static_cast<size_t>(items[i])]);
    } else if (screen_ == Screen::AskOdometer) {
      snprintf(line, size, i == 0 ? "Li scrivo ora" : "Non li so");
    } else {
      snprintf(line, size, i == 0 ? "Si', pieno" : "No, parziale");
    }
  }
  switch (screen_) {
    case Screen::Closed: break;
    case Screen::Main: title = "DIARIO"; hint = "Qui si aggiunge soltanto"; break;
    case Screen::AskOdometer: title = "KM DEL CRUSCOTTO?"; hint = "Quelli del rifornimento"; break;
    case Screen::FullTank: title = "HAI FATTO IL PIENO?"; break;
    case Screen::Litres: title = "Litri"; v.unit = "litri"; hint = "Non lo sai? Lascia tutto a zero"; break;
    case Screen::Cost: title = "Costo totale"; v.unit = "euro"; hint = "Non lo sai? Lascia tutto a zero"; break;
    case Screen::Odometer: title = "Contachilometri di allora"; v.unit = "km"; hint = "Valore di adesso: correggilo"; break;
    case Screen::Message:
      title = message_[0];
      snprintf(v.lines[0], size, "%s", message_[1]);
      snprintf(v.lines[1], size, "%s", message_[2]);
      v.lineCount = 2;
      v.selected = MenuView::kLines;
      v.buttonA = v.buttonC = "";
      break;
  }
  snprintf(v.title, sizeof(v.title), "%s", title);
  snprintf(v.hint, sizeof(v.hint), "%s", hint);
  if (v.unit[0] != '\0') {
    v.editing = true;
    v.buttonA = "+1";
    v.buttonC = "CIFRA";
  }
}
