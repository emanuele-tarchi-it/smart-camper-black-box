#include "DiaryMenu.h"

#include <stdio.h>
#include <string.h>

void formatDateTime(char* out, size_t size, uint32_t utc) {
  if (utc == 0) {
    snprintf(out, size, "ora ignota");
    return;
  }
  // Giorni dal 1970 a data civile (algoritmo di Howard Hinnant).
  const uint32_t z = utc / 86400 + 719468;
  const uint32_t era = z / 146097;
  const uint32_t doe = z - era * 146097;
  const uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const uint32_t mp = (5 * doy + 2) / 153;
  const unsigned day = static_cast<unsigned>(doy - (153 * mp + 2) / 5 + 1);
  const unsigned month = static_cast<unsigned>(mp < 10 ? mp + 3 : mp - 9);
  snprintf(out, size, "%02u/%02u %02u:%02u", day, month, static_cast<unsigned>(utc / 3600 % 24),
           static_cast<unsigned>(utc / 60 % 60));
}

DiaryMenu::DiaryMenu(Diary& diary)
    : diary_(diary), screen_(Screen::Closed), selected_(0), refuelId_(0), details_(), lockRequested_(false), messageTitle_(), messageText_() {}

void DiaryMenu::start() {
  screen_ = Screen::Main;
  selected_ = 0;
}

size_t DiaryMenu::openStops() const {
  size_t count = 0;
  for (size_t i = 0; i < diary_.stopCount(); ++i) count += diary_.stop(i).converted ? 0 : 1;
  return count;
}

const Stop* DiaryMenu::stopChoice(size_t index) const {  // dalla piu' recente
  for (size_t i = diary_.stopCount(); i > 0; --i) {
    if (!diary_.stop(i - 1).converted && index-- == 0) return &diary_.stop(i - 1);
  }
  return nullptr;
}

size_t DiaryMenu::buildItems(Item (&items)[kMaxItems]) const {
  size_t count = 0;
  items[count++] = Item::RefuelNow;
  if (diary_.pendingCount() > 0) items[count++] = Item::Complete;
  if (openStops() > 0) items[count++] = Item::FromStop;
  items[count++] = Item::Lock;
  items[count++] = Item::Exit;
  return count;
}

size_t DiaryMenu::choices() const {
  Item items[kMaxItems];
  switch (screen_) {
    case Screen::Main: return buildItems(items);
    case Screen::PickPending: return diary_.pendingCount() + 1;  // l'ultima e' "Indietro"
    case Screen::PickStop: return openStops() + 1;
    case Screen::AskOdometer:
    case Screen::FullTank: return 2;
    default: return 0;
  }
}

void DiaryMenu::edit(Screen screen) {
  screen_ = screen;
  selected_ = 0;
  const Refuel* refuel = diary_.findRefuel(refuelId_);
  if (refuel == nullptr) return;
  if (screen == Screen::Litres) editor_.begin(refuel->details.centilitres, 5, 2);
  if (screen == Screen::Cost) editor_.begin(refuel->details.costCents, 5, 2);
  if (screen == Screen::Odometer) {
    // Si parte dalla stima: di solito bastano poche cifre da cambiare.
    const uint32_t known = refuel->details.odometerKm;
    editor_.begin(known ? known : refuel->moment.odometerMetres / 1000, 6, 0);
  }
}

void DiaryMenu::message(const char* title, const char* text) {
  screen_ = Screen::Message;
  snprintf(messageTitle_, sizeof(messageTitle_), "%s", title);
  snprintf(messageText_, sizeof(messageText_), "%s", text);
}

void DiaryMenu::pressA() {
  if (screen_ == Screen::Litres || screen_ == Screen::Cost || screen_ == Screen::Odometer) {
    editor_.increment();
  } else if (screen_ == Screen::Message) {
    close();
  } else if (choices() > 0) {
    selected_ = (selected_ + choices() - 1) % choices();
  }
}

void DiaryMenu::pressC() {
  if (screen_ == Screen::Litres || screen_ == Screen::Cost || screen_ == Screen::Odometer) {
    editor_.nextDigit();
  } else if (screen_ == Screen::Message) {
    close();
  } else if (choices() > 0) {
    selected_ = (selected_ + 1) % choices();
  }
}

void DiaryMenu::pressB(const Moment& now) {
  const char* kNotSaved = "NON SALVATO";
  const char* kCheckCard = "Controlla la microSD";
  switch (screen_) {
    case Screen::Closed: break;
    case Screen::Message: close(); break;
    case Screen::Main: {
      Item items[kMaxItems];
      const size_t count = buildItems(items);
      switch (items[selected_ < count ? selected_ : count - 1]) {
        case Item::RefuelNow:
          if (diary_.addRefuel(now)) {
            message("RIFORNIMENTO SALVATO", "Litri e costo quando vuoi");
          } else {
            message(kNotSaved, kCheckCard);
          }
          break;
        case Item::Complete:
          screen_ = Screen::PickPending;
          selected_ = 0;
          break;
        case Item::FromStop:
          screen_ = Screen::PickStop;
          selected_ = 0;
          break;
        case Item::Lock:
          lockRequested_ = true;
          close();
          break;
        case Item::Exit: close(); break;
      }
      break;
    }
    case Screen::PickPending: {
      const Refuel* refuel = diary_.pending(selected_);
      if (refuel == nullptr) {
        start();
        break;
      }
      refuelId_ = refuel->id;
      details_ = refuel->details;
      edit(Screen::Litres);
      break;
    }
    case Screen::PickStop: {
      const Stop* stop = stopChoice(selected_);
      if (stop == nullptr) {
        start();
      } else if (diary_.refuelFromStop(stop->id)) {
        message("ORA E' UN RIFORNIMENTO", "Litri e costo quando vuoi");
      } else {
        message(kNotSaved, kCheckCard);
      }
      break;
    }
    case Screen::Litres:
      details_.centilitres = editor_.value();
      edit(Screen::Cost);
      break;
    case Screen::Cost:
      details_.costCents = editor_.value();
      screen_ = Screen::AskOdometer;
      selected_ = 0;
      break;
    case Screen::AskOdometer:
      // La stima fa da punto di partenza, ma diventa "reale" solo se qualcuno
      // dice di conoscere il valore del cruscotto.
      edit(selected_ == 0 ? Screen::Odometer : Screen::FullTank);
      break;
    case Screen::Odometer:
      details_.odometerKm = editor_.value();
      edit(Screen::FullTank);
      break;
    case Screen::FullTank: {
      details_.fullTank = selected_ == 0 ? 1 : 0;
      if (!diary_.completeRefuel(refuelId_, details_)) {
        message(kNotSaved, kCheckCard);
        break;
      }
      const Refuel* refuel = diary_.findRefuel(refuelId_);
      if (refuel != nullptr && refuel->pending()) {
        message("SALVATO IN PARTE", "Resta da completare");
      } else {
        message("RIFORNIMENTO COMPLETO", "");
      }
      break;
    }
  }
}

void DiaryMenu::view(MenuView& v) const {
  memset(&v, 0, sizeof(v));
  v.buttonA = "SU";
  v.buttonB = "OK";
  v.buttonC = "GIU";
  v.unit = "";
  const size_t total = choices();
  // Finestra che scorre: la riga scelta resta sempre visibile.
  const size_t first = selected_ >= MenuView::kLines ? selected_ - MenuView::kLines + 1 : 0;
  v.selected = selected_ - first;
  for (size_t i = first; i < total && v.lineCount < MenuView::kLines; ++i) {
    char* line = v.lines[v.lineCount++];
    const size_t size = sizeof(v.lines[0]);
    char when[16];
    if (screen_ == Screen::Main) {
      Item items[kMaxItems];
      buildItems(items);
      switch (items[i]) {
        case Item::RefuelNow: snprintf(line, size, "Rifornimento adesso"); break;
        case Item::Complete:
          snprintf(line, size, "Da completare: %u", static_cast<unsigned>(diary_.pendingCount()));
          break;
        case Item::FromStop: snprintf(line, size, "Era un rifornimento"); break;
        case Item::Lock: snprintf(line, size, "Blocca adesso"); break;
        case Item::Exit: snprintf(line, size, "Esci"); break;
      }
    } else if (screen_ == Screen::AskOdometer) {
      snprintf(line, size, i == 0 ? "Li scrivo ora" : "Non li so");
    } else if (screen_ == Screen::FullTank) {
      snprintf(line, size, i == 0 ? "Si', pieno" : "No, parziale");
    } else if (i + 1 == total) {
      snprintf(line, size, "Indietro");
    } else {
      const Moment& moment = screen_ == Screen::PickPending ? diary_.pending(i)->moment : stopChoice(i)->moment;
      formatDateTime(when, sizeof(when), moment.utcSeconds);
      snprintf(line, size, "%s  %lu km", when, static_cast<unsigned long>(moment.odometerMetres / 1000));
    }
  }
  const char* title = "";
  switch (screen_) {
    case Screen::Closed: break;
    case Screen::Main: title = "DIARIO"; break;
    case Screen::PickPending: title = "QUALE COMPLETI?"; break;
    case Screen::PickStop: title = "QUALE SOSTA?"; break;
    case Screen::AskOdometer: title = "KM DEL CRUSCOTTO?"; break;
    case Screen::FullTank: title = "HAI FATTO IL PIENO?"; break;
    case Screen::Litres:
      title = "Litri";
      v.unit = "litri";
      break;
    case Screen::Cost:
      title = "Costo totale";
      v.unit = "euro";
      break;
    case Screen::Odometer:
      title = "Contachilometri di allora";
      v.unit = "km";
      break;
    case Screen::Message:
      title = messageTitle_;
      snprintf(v.lines[0], sizeof(v.lines[0]), "%s", messageText_);
      v.lineCount = 1;
      v.selected = MenuView::kLines;  // nessuna riga evidenziata
      v.buttonA = v.buttonC = "";
      break;
  }
  snprintf(v.title, sizeof(v.title), "%s", title);
  if (v.unit[0] != '\0') {
    v.editing = true;
    v.buttonA = "+1";
    v.buttonC = "CIFRA";
    snprintf(v.hint, sizeof(v.hint), "%s",
             screen_ == Screen::Odometer ? "Valore stimato: correggilo" : "Non lo sai? Lascia tutto a zero");
  } else if (screen_ == Screen::PickPending || screen_ == Screen::PickStop) {
    snprintf(v.hint, sizeof(v.hint), "Orari UTC");
  }
}
