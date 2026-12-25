#include "VaultMenu.h"

#include <sodium.h>
#include <stdio.h>
#include <string.h>

namespace {

struct InfoPage {
  const char* title;
  const char* lines[MenuView::kLines];
};
const size_t kInfoPages = 4;
const InfoPage kInfo[kInfoPages] = {
    {"COSA SALVA 1/4",
     {"Su microSD, solo cifrati:", "posizioni, orari, viaggi,", "soste, rifornimenti e km.", "Se non attivi il diario",
      "non viene salvato nulla."}},
    {"COME SI LEGGE 2/4",
     {"Registra da solo. Per", "leggere serve un PIN.", "Chi ruba M5Stack e scheda", "insieme puo' tentare di",
      "indovinare il PIN."}},
    {"SE PERDI IL CODICE 3/4",
     {"PIN perso o M5Stack rotto:", "serve il codice di recupero.", "Senza codice il diario e'", "perso per sempre.",
      "Nessuno puo' aprirlo."}},
    {"DOVE TENERLO 4/4",
     {"Codice + microSD = si legge", "tutto il diario.", "In un cloud personale e'", "sicuro quanto l'account:",
      "usa la doppia verifica."}},
};

const uint32_t kReadTimeoutMs = 600000;
const uint32_t kInputTimeoutMs = 120000;

bool weakPin(const char* pin) {
  bool same = true, up = true, down = true;
  for (size_t i = 1; i < kPinDigits; ++i) {
    same = same && pin[i] == pin[0];
    up = up && pin[i] == pin[i - 1] + 1;
    down = down && pin[i] == pin[i - 1] - 1;
  }
  return same || up || down;
}

}  // namespace

VaultMenu::VaultMenu(Vault& vault, Diary& diary)
    : vault_(vault), diary_(diary), screen_(Screen::Closed), selected_(0), step_(0), recovering_(false), review_(false),
      entropy_(), words_(), pin_(), qrText_(), quizWord_(), quizOption_(), editor_(), picker_(), message_() {}

void VaultMenu::wipe() {
  sodium_memzero(entropy_, sizeof(entropy_));
  sodium_memzero(words_, sizeof(words_));
  sodium_memzero(pin_, sizeof(pin_));
  sodium_memzero(qrText_, sizeof(qrText_));
  sodium_memzero(quizWord_, sizeof(quizWord_));
  sodium_memzero(quizOption_, sizeof(quizOption_));
  editor_.begin(0, kPinDigits, 0);
  picker_.clear();
}

void VaultMenu::close() {
  wipe();
  screen_ = Screen::Closed;
}

void VaultMenu::go(Screen screen) {
  screen_ = screen;
  selected_ = 0;
}

void VaultMenu::start(uint32_t nowMs) {
  (void)nowMs;
  wipe();
  recovering_ = review_ = false;
  memset(message_, 0, sizeof(message_));
  step_ = 0;
  // Unico momento in cui si ritenta la scheda: puo' richiedere qualche istante.
  if (vault_.configured() && !vault_.recording() && vault_.state() != VaultState::Reading) vault_.refresh(diary_);
  if (vault_.state() == VaultState::NoCard) {
    message("SENZA microSD", "Non registro nulla.", "Inseriscila e riprova.");
    return;
  }
  go(Screen::Start);
}

void VaultMenu::message(const char* title, const char* first, const char* second) {
  wipe();
  go(Screen::Message);
  snprintf(message_[0], sizeof(message_[0]), "%s", title);
  snprintf(message_[1], sizeof(message_[1]), "%s", first);
  snprintf(message_[2], sizeof(message_[2]), "%s", second);
}

size_t VaultMenu::buildItems(Item (&items)[kMaxItems]) const {
  size_t count = 0;
  switch (vault_.state()) {
    case VaultState::NotConfigured:
      items[count++] = Item::Activate;
      items[count++] = Item::Recover;
      break;
    case VaultState::Locked:
      items[count++] = Item::RefuelNow;
      items[count++] = Item::Unlock;
      items[count++] = Item::Forgotten;
      break;
    case VaultState::FileMissing:
    case VaultState::FileShortened:
      items[count++] = Item::Accept;
      items[count++] = Item::Forgotten;
      break;
    case VaultState::KeyError: items[count++] = Item::Forgotten; break;
    default: break;
  }
  items[count++] = Item::Exit;
  return count;
}

size_t VaultMenu::choices() const {
  Item items[kMaxItems];
  switch (screen_) {
    case Screen::Start: return buildItems(items);
    case Screen::Consent:
    case Screen::CodeSaved: return 2;
    case Screen::Lost: return 3;
    case Screen::Quiz: return kQuizOptions;
    case Screen::Letters: return picker_.choices();
    case Screen::Review: return kWordCount + 2;
    default: return 0;
  }
}

uint32_t VaultMenu::timeoutMs() const {
  switch (screen_) {
    case Screen::CodeWarning:
    case Screen::ShowQr:
    case Screen::ShowWords:
    case Screen::CodeSaved:
    case Screen::Quiz:
    case Screen::Letters:
    case Screen::Review: return kReadTimeoutMs;
    default: return kInputTimeoutMs;
  }
}

VaultMenu::Special VaultMenu::special() const {
  return screen_ == Screen::ShowQr ? Special::Qr : screen_ == Screen::ShowWords ? Special::Words : Special::None;
}

// --- PIN ---------------------------------------------------------------------------

void VaultMenu::askPin(Screen screen) {
  go(screen);
  editor_.begin(0, kPinDigits, 0);
}

void VaultMenu::readPin(char (&pin)[kPinDigits + 1]) const {
  char digits[16];
  editor_.format(digits, nullptr, sizeof(digits));
  memcpy(pin, digits, kPinDigits);
  pin[kPinDigits] = '\0';
  sodium_memzero(digits, sizeof(digits));
}

void VaultMenu::showUnlockResult(UnlockResult result, uint32_t nowMs) {
  char text[32];
  switch (result) {
    case UnlockResult::Ok: close(); break;
    case UnlockResult::WrongPin: message("PIN ERRATO", "Continuo a registrare.", ""); break;
    case UnlockResult::Wait:
      snprintf(text, sizeof(text), "Riprova tra %lu s", static_cast<unsigned long>(vault_.waitMs(nowMs) / 1000 + 1));
      message("TROPPI TENTATIVI", text);
      break;
    case UnlockResult::NoMemory: message("MEMORIA INSUFFICIENTE", "Riavvia e riprova."); break;
    case UnlockResult::NotNow: message("NON RIUSCITO", "Controlla la microSD."); break;
  }
}

void VaultMenu::pinEntered(uint32_t nowMs) {
  char pin[kPinDigits + 1];
  readPin(pin);
  if (screen_ == Screen::Unlock) {
    showUnlockResult(vault_.unlock(pin, nowMs, diary_), nowMs);
  } else if (screen_ == Screen::Accept) {
    showUnlockResult(vault_.acceptLoss(pin, nowMs, diary_), nowMs);
  } else if (screen_ == Screen::NewPin) {
    if (weakPin(pin)) {
      message("PIN TROPPO SEMPLICE", "Nulla e' stato attivato.", "Riprova con un altro.");
    } else {
      memcpy(pin_, pin, sizeof(pin_));
      askPin(Screen::RepeatPin);
    }
  } else if (sodium_memcmp(pin, pin_, sizeof(pin)) != 0) {
    message("I PIN SONO DIVERSI", "Nulla e' stato attivato.");
  } else if (recovering_) {
    finish();
  } else {
    go(Screen::CodeWarning);
  }
  sodium_memzero(pin, sizeof(pin));
}

// --- Codice di recupero -----------------------------------------------------------------

void VaultMenu::newCode() {
  randombytes_buf(entropy_, sizeof(entropy_));
  wordsFromEntropy(entropy_, words_);
  recoveryText(words_, qrText_, sizeof(qrText_));
}

void VaultMenu::explain() {
  if (!vault_.cardReady()) {
    message("SENZA microSD", "Inseriscila e riprova.");
    return;
  }
  step_ = 0;
  go(Screen::Info);
}

void VaultMenu::nextQuestion() {
  go(Screen::Quiz);
  const uint16_t right = words_[quizWord_[step_]];
  for (size_t i = 0; i < kQuizOptions; ++i) {
    bool repeated;
    do {
      quizOption_[i] = static_cast<uint16_t>(randombytes_uniform(2048));
      repeated = quizOption_[i] == right;
      for (size_t j = 0; j < i; ++j) repeated = repeated || quizOption_[j] == quizOption_[i];
    } while (repeated);
  }
  quizOption_[randombytes_uniform(kQuizOptions)] = right;
}

void VaultMenu::finish() {
  const bool ok = recovering_ ? vault_.restore(entropy_, pin_, diary_) : vault_.activate(entropy_, pin_, diary_);
  if (!ok) {
    message("NON ATTIVATO", "Controlla la microSD.", "Il codice non vale.");
    if (recovering_) message_[2][0] = '\0';
  } else if (recovering_) {
    message("DIARIO RECUPERATO", "Usa il nuovo PIN.");
  } else {
    message("DIARIO ATTIVO", "Da ora registro, cifrato.", "Tieni al sicuro il codice.");
  }
}

// --- Pulsanti ------------------------------------------------------------------------------

void VaultMenu::pressA() {
  switch (screen_) {
    case Screen::NewPin:
    case Screen::RepeatPin:
    case Screen::Unlock:
    case Screen::Accept: editor_.increment(); break;
    case Screen::Info: close(); break;
    case Screen::CodeWarning:
    case Screen::Message: close(); break;
    case Screen::ShowQr: go(Screen::ShowWords); break;
    case Screen::ShowWords: go(Screen::ShowQr); break;
    default:
      if (choices() > 0) selected_ = (selected_ + choices() - 1) % choices();
  }
}

void VaultMenu::pressC() {
  switch (screen_) {
    case Screen::NewPin:
    case Screen::RepeatPin:
    case Screen::Unlock:
    case Screen::Accept: editor_.nextDigit(); break;
    case Screen::Info:
      if (++step_ == kInfoPages) go(Screen::Consent);
      break;
    case Screen::CodeWarning:
      newCode();
      go(Screen::ShowQr);
      break;
    case Screen::ShowQr:
    case Screen::ShowWords: go(Screen::CodeSaved); break;
    case Screen::Message: close(); break;
    default:
      if (choices() > 0) selected_ = (selected_ + 1) % choices();
  }
}

void VaultMenu::pressB(const Moment& now, uint32_t nowMs) {
  switch (screen_) {
    case Screen::Closed:
    case Screen::Info:
    case Screen::CodeWarning:
    case Screen::ShowQr:
    case Screen::ShowWords: break;
    case Screen::Message: close(); break;
    case Screen::Start: {
      Item items[kMaxItems];
      const size_t count = buildItems(items);
      switch (items[selected_ < count ? selected_ : count - 1]) {
        case Item::Activate: explain(); break;
        case Item::Recover:
          recovering_ = true;
          step_ = 0;
          go(Screen::Letters);
          break;
        case Item::RefuelNow:
          if (diary_.addRefuel(now)) {
            message("RIFORNIMENTO SALVATO", "Litri e costo dopo,", "sbloccando con il PIN.");
          } else {
            message("NON SALVATO", "Controlla la microSD.");
          }
          break;
        case Item::Unlock:
          if (vault_.waitMs(nowMs) > 0) {
            showUnlockResult(UnlockResult::Wait, nowMs);
          } else {
            askPin(Screen::Unlock);
          }
          break;
        case Item::Accept: askPin(Screen::Accept); break;
        case Item::Forgotten: go(Screen::Lost); break;
        case Item::Exit: close(); break;
      }
      break;
    }
    case Screen::Consent:
      // La prima voce, gia' evidenziata, e' "No": per attivare bisogna volerlo.
      if (selected_ == 1) {
        askPin(Screen::NewPin);
      } else {
        close();
      }
      break;
    case Screen::Lost:
      if (selected_ == 0) {
        recovering_ = true;
        step_ = 0;
        go(Screen::Letters);
      } else if (selected_ == 1) {
        explain();
      } else {
        close();
      }
      break;
    case Screen::NewPin:
    case Screen::RepeatPin:
    case Screen::Unlock:
    case Screen::Accept: pinEntered(nowMs); break;
    case Screen::CodeSaved:
      if (selected_ == 0) {
        go(Screen::ShowQr);
      } else {
        // Tre parole diverse, a caso. Il codice non si rivede piu'.
        for (size_t i = 0; i < kQuizCount; ++i) {
          bool repeated;
          do {
            quizWord_[i] = randombytes_uniform(kWordCount);
            repeated = false;
            for (size_t j = 0; j < i; ++j) repeated = repeated || quizWord_[j] == quizWord_[i];
          } while (repeated);
        }
        sodium_memzero(qrText_, sizeof(qrText_));
        step_ = 0;
        nextQuestion();
      }
      break;
    case Screen::Quiz:
      if (quizOption_[selected_] != words_[quizWord_[step_]]) {
        message("PAROLA SBAGLIATA", "Nulla e' stato attivato.", "Quel codice non vale piu'.");
      } else if (++step_ == kQuizCount) {
        finish();
      } else {
        nextQuestion();
      }
      break;
    case Screen::Letters: {
      bool back = false;
      const int chosen = picker_.choose(selected_, back);
      selected_ = 0;
      if (chosen >= 0) {
        words_[step_++] = static_cast<uint16_t>(chosen);
        picker_.clear();
        if (review_ || step_ == kWordCount) go(Screen::Review);
      } else if (back) {
        picker_.clear();
        if (review_) {
          go(Screen::Review);
        } else if (step_ > 0) {
          --step_;
        } else {
          close();
        }
      }
      break;
    }
    case Screen::Review:
      if (selected_ == 0) {
        if (!entropyFromWords(words_, entropy_)) {
          // Si resta qui: le parole inserite non vanno perse.
          review_ = true;
          snprintf(message_[0], sizeof(message_[0]), "Una parola non torna");
        } else if (!vault_.hasDiaryFor(entropy_)) {
          message("NESSUN DIARIO TROVATO", "Sulla microSD non c'e'", "il diario di questo codice.");
        } else {
          askPin(Screen::NewPin);
        }
      } else if (selected_ == kWordCount + 1) {
        close();
      } else {
        review_ = true;
        step_ = selected_ - 1;
        go(Screen::Letters);
      }
      break;
  }
}

// --- Che cosa si vede -------------------------------------------------------------------------

void VaultMenu::view(MenuView& v, uint32_t nowMs) const {
  (void)nowMs;
  memset(&v, 0, sizeof(v));
  v.unit = "";
  v.buttonA = "SU";
  v.buttonB = "OK";
  v.buttonC = "GIU";
  const size_t size = sizeof(v.lines[0]);
  const auto text = [&v, size](const char* line) { snprintf(v.lines[v.lineCount++], size, "%s", line); };
  const auto plain = [&v]() { v.selected = MenuView::kLines; };  // nessuna riga evidenziata
  const char* title = "";
  const char* hint = "";

  const size_t total = choices();
  const size_t first = selected_ >= MenuView::kLines ? selected_ - MenuView::kLines + 1 : 0;
  v.selected = selected_ - first;
  for (size_t i = first; i < total && v.lineCount < MenuView::kLines; ++i) {
    char* line = v.lines[v.lineCount++];
    switch (screen_) {
      case Screen::Start: {
        Item items[kMaxItems];
        buildItems(items);
        const char* names[] = {"Attiva il diario cifrato", "Ho un codice di recupero", "Rifornimento adesso",
                               "Sblocca con il PIN", "PIN dimenticato", "Prosegui lo stesso", "Esci"};
        snprintf(line, size, "%s", names[static_cast<size_t>(items[i])]);
        break;
      }
      case Screen::Consent: snprintf(line, size, "%s", i == 0 ? "No, non adesso" : "Si', attiva il diario"); break;
      case Screen::CodeSaved: snprintf(line, size, "%s", i == 0 ? "Fammi rivedere il codice" : "Si', verifica"); break;
      case Screen::Lost: {
        const char* names[] = {"Ho le 12 parole o il QR", "Persi: diario nuovo", "Indietro"};
        snprintf(line, size, "%s", names[i]);
        break;
      }
      case Screen::Quiz: snprintf(line, size, "%s", kRecoveryWords[quizOption_[i] % 2048]); break;
      case Screen::Letters: picker_.label(i, line, size); break;
      case Screen::Review:
        if (i == 0) {
          snprintf(line, size, "Continua");
        } else if (i == kWordCount + 1) {
          snprintf(line, size, "Annulla");
        } else {
          snprintf(line, size, "%u. %s", static_cast<unsigned>(i), kRecoveryWords[words_[i - 1] % 2048]);
        }
        break;
      default: break;
    }
  }

  char numbered[32] = "";
  switch (screen_) {
    case Screen::Closed: break;
    case Screen::Start:
      switch (vault_.state()) {
        case VaultState::NotConfigured: title = "DIARIO NON ATTIVO"; hint = "Non sto salvando nulla"; break;
        case VaultState::KeyError: title = "CHIAVE ILLEGGIBILE"; hint = "Non registro: serve il codice"; break;
        case VaultState::FileMissing: title = "DIARIO NON TROVATO"; hint = "Non registro: microSD diversa?"; break;
        case VaultState::FileShortened: title = "MANCANO DELLE RIGHE"; hint = "Non registro: file accorciato"; break;
        default: title = "DIARIO BLOCCATO"; hint = "La registrazione continua"; break;
      }
      break;
    case Screen::Info:
      title = kInfo[step_ < kInfoPages ? step_ : 0].title;
      for (const char* line : kInfo[step_ < kInfoPages ? step_ : 0].lines) text(line);
      plain();
      v.buttonA = "ESCI";
      v.buttonB = "";
      v.buttonC = "AVANTI";
      break;
    case Screen::Consent: title = "ATTIVARE IL DIARIO?"; hint = "Senza codice non c'e' recupero"; break;
    case Screen::NewPin: title = "Scegli un PIN di 6 cifre"; hint = "Non semplice, e che ricordi"; break;
    case Screen::RepeatPin: title = "Ripeti il PIN"; hint = "Deve essere uguale"; break;
    case Screen::Unlock: title = "PIN del diario"; hint = "La registrazione continua"; break;
    case Screen::Accept: title = "PIN per proseguire"; hint = "Le righe perse non tornano"; break;
    case Screen::CodeWarning:
      title = "CODICE DI RECUPERO";
      text("Lo vedi solo adesso.");
      text("Fai una FOTO del QR.");
      text("Non aprire link e non");
      text("cercarlo sul web.");
      text("Nessuno deve guardare.");
      plain();
      v.buttonA = "ESCI";
      v.buttonB = "";
      v.buttonC = "MOSTRA";
      break;
    case Screen::ShowQr:
      v.buttonA = "PAROLE";
      v.buttonB = "";
      v.buttonC = "FATTO";
      break;
    case Screen::ShowWords:
      v.buttonA = "QR";
      v.buttonB = "";
      v.buttonC = "FATTO";
      break;
    case Screen::CodeSaved: title = "FOTO LEGGIBILE?"; hint = "Dopo non lo rivedrai piu'"; break;
    case Screen::Quiz:
      snprintf(numbered, sizeof(numbered), "QUAL E' LA PAROLA %u?", static_cast<unsigned>(quizWord_[step_ < kQuizCount ? step_ : 0] + 1));
      title = numbered;
      hint = "Leggila dalla foto del codice";
      break;
    case Screen::Lost: title = "PIN DIMENTICATO"; hint = "Il vecchio diario non si cancella"; break;
    case Screen::Letters:
      snprintf(numbered, sizeof(numbered), "PAROLA %u DI 12", static_cast<unsigned>(step_ + 1));
      title = numbered;
      hint = "Scegli una lettera alla volta";
      break;
    case Screen::Review:
      title = "CONTROLLA LE PAROLE";
      hint = review_ && message_[0][0] != '\0' ? message_[0] : "OK su una parola per correggerla";
      break;
    case Screen::Message:
      title = message_[0];
      text(message_[1]);
      text(message_[2]);
      plain();
      v.buttonA = v.buttonC = "";
      break;
  }
  snprintf(v.title, sizeof(v.title), "%s", title);
  snprintf(v.hint, sizeof(v.hint), "%s", hint);
  if (screen_ == Screen::NewPin || screen_ == Screen::RepeatPin || screen_ == Screen::Unlock || screen_ == Screen::Accept) {
    v.editing = v.masked = true;
    v.unit = "PIN";
    v.buttonA = "+1";
    v.buttonC = "CIFRA";
  }
}
