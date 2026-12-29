#include "VictronMenu.h"

#include <stdio.h>
#include <string.h>

#include "Aes128.h"

using victron::Slot;
using victron::VictronWatch;

void VictronMenu::go(Screen screen) {
  screen_ = screen;
  selected_ = 0;
}

void VictronMenu::message(const char* title, const char* first, const char* second) {
  go(Screen::Message);
  snprintf(message_[0], sizeof(message_[0]), "%s", title);
  snprintf(message_[1], sizeof(message_[1]), "%s", first);
  snprintf(message_[2], sizeof(message_[2]), "%s", second);
}

size_t VictronMenu::buildItems(Item (&items)[kMaxItems]) const {
  size_t count = 0;
  items[count++] = Item::ShuntKey;
  items[count++] = Item::OrionKey;
  if (watch_.hasKeys()) items[count++] = Item::Forget;
  items[count++] = Item::Exit;
  return count;
}

size_t VictronMenu::choices() const {
  Item items[kMaxItems];
  return screen_ == Screen::Main ? buildItems(items) : screen_ == Screen::Forget ? 2 : 0;
}

void VictronMenu::move(bool forward) {
  const size_t count = choices();
  if (count > 0) selected_ = (selected_ + (forward ? 1 : count - 1)) % count;
}

void VictronMenu::pressA() {
  if (screen_ == Screen::Warning || screen_ == Screen::Receiving) {
    close();
  } else {
    move(false);
  }
}

void VictronMenu::pressC() {
  if (screen_ == Screen::Warning) {
    go(Screen::Receiving);
  } else {
    move(true);
  }
}

void VictronMenu::pressB() {
  if (screen_ == Screen::Main) {
    Item items[kMaxItems];
    const size_t count = buildItems(items);
    const Item item = items[selected_ < count ? selected_ : count - 1];
    if (item == Item::Exit) {
      close();
    } else if (item == Item::Forget) {
      go(Screen::Forget);
    } else {
      slot_ = item == Item::ShuntKey ? Slot::Shunt : Slot::Orion;
      go(Screen::Warning);
    }
  } else if (screen_ == Screen::Forget) {
    if (selected_ == 0) {
      close();
    } else if (watch_.forgetKeys()) {
      message("CHIAVI DIMENTICATE", "Per sicurezza cambia il PIN", "in VictronConnect.");
    } else {
      message("NON CANCELLATE", "Memoria interna: riprova.");
    }
  } else if (screen_ == Screen::Message) {
    close();
  }
}

VictronMenu::Line VictronMenu::onLine(char* line) {
  static const char kPrefix[] = "VKEY ";
  const size_t length = strlen(line);
  Line result = Line::Ignored;
  if (receiving() && strncmp(line, kPrefix, sizeof(kPrefix) - 1) == 0) {
    switch (watch_.setKey(slot_, line + sizeof(kPrefix) - 1)) {
      case VictronWatch::KeyResult::Saved:
        result = Line::Saved;
        message("CHIAVE SALVATA", victron::slotName(slot_), "Ora la verifico dal vivo.");
        break;
      case VictronWatch::KeyResult::Invalid: result = Line::Invalid; break;  // si puo' rimandare subito
      case VictronWatch::KeyResult::NotSaved:
        result = Line::NotSaved;
        message("NON SALVATA", "Memoria interna: riprova.");
        break;
    }
  }
  victron::wipe(line, static_cast<unsigned>(length));
  return result;
}

void VictronMenu::view(MenuView& v) const {
  memset(&v, 0, sizeof(v));
  v.unit = "";
  v.buttonA = "SU";
  v.buttonB = "OK";
  v.buttonC = "GIU";
  v.selected = MenuView::kLines;
  const char* title = "";
  const char* hint = "";
  const char* lines[MenuView::kLines] = {"", "", "", "", ""};
  switch (screen_) {
    case Screen::Closed: break;
    case Screen::Main: {
      title = "VICTRON";
      hint = "Solo ascolto: non comanda nulla";
      Item items[kMaxItems];
      const size_t count = buildItems(items);
      const char* names[] = {watch_.hasKey(Slot::Shunt) ? "Cambia chiave SmartShunt" : "Chiave SmartShunt",
                             watch_.hasKey(Slot::Orion) ? "Cambia chiave Orion-Tr" : "Chiave Orion-Tr", "Dimentica le chiavi",
                             "Esci"};
      for (size_t i = 0; i < count; ++i) lines[i] = names[static_cast<size_t>(items[i])];
      v.selected = selected_;
      break;
    }
    case Screen::Warning:
      title = "PRIMA DI INSERIRLA";
      lines[0] = "La chiave resta qui dentro,";
      lines[1] = "non protetta: chi prende il";
      lines[2] = "M5Stack la puo' leggere.";
      lines[3] = "Serve solo a vedere i dati.";
      v.buttonA = "ANNULLA";
      v.buttonB = "";
      v.buttonC = "AVANTI";
      break;
    case Screen::Receiving:
      title = victron::slotName(slot_);
      lines[0] = "Aspetto la chiave dal cavo.";
      lines[1] = "Sul computer avvia";
      lines[2] = "tools/victron_key.py";
      hint = "3 minuti, poi si chiude";
      v.buttonA = "ANNULLA";
      v.buttonB = v.buttonC = "";
      break;
    case Screen::Forget:
      title = "DIMENTICO LE CHIAVI?";
      lines[0] = "No";
      lines[1] = "Si', tutte e due";
      v.selected = selected_;
      break;
    case Screen::Message:
      title = message_[0];
      lines[0] = message_[1];
      lines[1] = message_[2];
      v.buttonA = v.buttonC = "";
      break;
  }
  snprintf(v.title, sizeof(v.title), "%s", title);
  snprintf(v.hint, sizeof(v.hint), "%s", hint);
  for (size_t i = 0; i < MenuView::kLines; ++i) {
    snprintf(v.lines[i], sizeof(v.lines[i]), "%s", lines[i]);
    if (lines[i][0] != '\0') v.lineCount = i + 1;
  }
}
