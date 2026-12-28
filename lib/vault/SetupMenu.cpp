#include "SetupMenu.h"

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
     {"Qui non si rilegge: il", "M5Stack sa solo scrivere.", "Si leggera' con un'app,", "non ancora disponibile,",
      "e il codice di recupero."}},
    {"SE PERDI IL CODICE 3/4",
     {"Il diario e' perso per", "sempre: nemmeno questo", "M5Stack puo' aprirlo.", "Se si rompe la microSD il",
      "codice non serve a nulla."}},
    {"DOVE TENERLO 4/4",
     {"Codice + microSD = si legge", "tutto il diario.", "In un cloud personale e'", "sicuro quanto l'account:",
      "usa la doppia verifica."}},
};

// "Controlla la microSD" solo quando il problema e' davvero la scheda.
const char* failureText(ActivationStep step) {
  switch (step) {
    case ActivationStep::Mount: return "Controlla la microSD.";
    case ActivationStep::Create: return "microSD: file non creato.";
    case ActivationStep::ReadBack: return "microSD: file non riletto.";
    case ActivationStep::LastNumber:
    case ActivationStep::PendingRefuel:
    case ActivationStep::Keys: return "Errore memoria interna.";
    case ActivationStep::Crypto:
    case ActivationStep::Cleanup:
    case ActivationStep::None: break;
  }
  return "Errore interno.";
}

const uint32_t kCodeTimeoutMs = 600000;
const uint32_t kTimeoutMs = 120000;
}  // namespace

SetupMenu::SetupMenu(Vault& vault)
    : vault_(vault), screen_(Screen::Closed), selected_(0), step_(0), entropy_(), words_(), qrText_(), quizWord_(),
      quizOption_(), message_() {}

void SetupMenu::wipe() {
  sodium_memzero(entropy_, sizeof(entropy_));
  sodium_memzero(words_, sizeof(words_));
  sodium_memzero(qrText_, sizeof(qrText_));
  sodium_memzero(quizWord_, sizeof(quizWord_));
  sodium_memzero(quizOption_, sizeof(quizOption_));
}

void SetupMenu::close() {
  wipe();
  go(Screen::Closed);
}

void SetupMenu::go(Screen screen) {
  screen_ = screen;
  selected_ = 0;
}

void SetupMenu::start() {
  wipe();
  // Unico momento in cui si ritenta la scheda: puo' richiedere qualche istante.
  if (vault_.suspended()) vault_.refresh();
  if (vault_.recording()) {
    message("DIARIO RIPRESO", "Registro di nuovo.");
  } else if (vault_.state() == VaultState::NoCard) {
    message("SENZA microSD", "Non registro nulla.", "Inseriscila e riprova.");
  } else {
    go(Screen::Start);
  }
}

void SetupMenu::startNewDiary() {
  wipe();
  go(Screen::Replace);
}

void SetupMenu::message(const char* title, const char* first, const char* second) {
  wipe();
  go(Screen::Message);
  snprintf(message_[0], sizeof(message_[0]), "%s", title);
  snprintf(message_[1], sizeof(message_[1]), "%s", first);
  snprintf(message_[2], sizeof(message_[2]), "%s", second);
}

size_t SetupMenu::buildItems(Item (&items)[kMaxItems]) const {
  size_t count = 0;
  if (!vault_.configured()) {
    items[count++] = Item::Activate;
  } else {
    if (vault_.state() != VaultState::KeyError) items[count++] = Item::Continue;
    items[count++] = Item::Replace;
  }
  items[count++] = Item::Exit;
  return count;
}

size_t SetupMenu::choices() const {
  Item items[kMaxItems];
  switch (screen_) {
    case Screen::Start: return buildItems(items);
    case Screen::Continue:
    case Screen::Replace:
    case Screen::Consent:
    case Screen::CodeSaved: return 2;
    case Screen::Quiz: return kQuizOptions;
    default: return 0;
  }
}

uint32_t SetupMenu::timeoutMs() const {
  return screen_ == Screen::CodeWarning || screen_ == Screen::ShowQr || screen_ == Screen::ShowWords ||
                 screen_ == Screen::CodeSaved || screen_ == Screen::Quiz
             ? kCodeTimeoutMs
             : kTimeoutMs;
}

SetupMenu::Special SetupMenu::special() const {
  return screen_ == Screen::ShowQr ? Special::Qr : screen_ == Screen::ShowWords ? Special::Words : Special::None;
}

void SetupMenu::explain() {
  if (!vault_.cardReady()) {
    message("SENZA microSD", "Inseriscila e riprova.");
    return;
  }
  step_ = 0;
  go(Screen::Info);
}

void SetupMenu::newCode() {
  randombytes_buf(entropy_, sizeof(entropy_));
  wordsFromEntropy(entropy_, words_);
  recoveryText(words_, qrText_, sizeof(qrText_));
}

// Tre parole diverse, a caso. Da qui il codice non si rivede piu'.
void SetupMenu::startQuiz() {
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

void SetupMenu::nextQuestion() {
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

void SetupMenu::finish() {
  if (vault_.activate(entropy_)) {
    message("DIARIO ATTIVO", "Da ora registro, cifrato.", "Tieni al sicuro il codice.");
  } else {
    const ActivationStep step = vault_.failedStep();
    char title[24];
    snprintf(title, sizeof(title), "NON ATTIVATO (E%u)", static_cast<unsigned>(step));
    message(title, failureText(step), "Quel codice non vale.");
  }
}

void SetupMenu::pressA() {
  switch (screen_) {
    case Screen::Info:
    case Screen::CodeWarning:
    case Screen::Message: close(); break;
    case Screen::ShowQr: go(Screen::ShowWords); break;
    case Screen::ShowWords: go(Screen::ShowQr); break;
    default:
      if (choices() > 0) selected_ = (selected_ + choices() - 1) % choices();
  }
}

void SetupMenu::pressC() {
  switch (screen_) {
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

// Nelle domande la voce gia' evidenziata e' sempre quella prudente.
void SetupMenu::pressB() {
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
        case Item::Continue: go(Screen::Continue); break;
        case Item::Replace: go(Screen::Replace); break;
        case Item::Exit: close(); break;
      }
      break;
    }
    case Screen::Continue:
      if (selected_ == 0) {
        close();
      } else if (vault_.acceptLoss()) {
        message("DIARIO RIPRESO", "La perdita e' annotata.");
      } else {
        message("NON RIUSCITO", "Controlla la microSD.");
      }
      break;
    case Screen::Replace:
      if (selected_ == 0) {
        close();
      } else {
        explain();
      }
      break;
    case Screen::Consent:
      go(selected_ == 0 ? Screen::Closed : Screen::CodeWarning);
      break;
    case Screen::CodeSaved:
      if (selected_ == 0) {
        go(Screen::ShowQr);
      } else {
        startQuiz();
      }
      break;
    case Screen::Quiz:
      if (quizOption_[selected_] != words_[quizWord_[step_]]) {
        message("PAROLA SBAGLIATA", "Nulla e' cambiato.", "Quel codice non vale piu'.");
      } else if (++step_ == kQuizCount) {
        finish();
      } else {
        nextQuestion();
      }
      break;
  }
}

void SetupMenu::view(MenuView& v) const {
  memset(&v, 0, sizeof(v));
  v.unit = "";
  v.buttonA = "SU";
  v.buttonB = "OK";
  v.buttonC = "GIU";
  v.selected = selected_;
  const auto text = [&v](const char* line) { snprintf(v.lines[v.lineCount++], sizeof(v.lines[0]), "%s", line); };
  const auto pair = [&text](const char* first, const char* second) {
    text(first);
    text(second);
  };
  const auto plain = [&v](const char* a, const char* c) {  // solo testo, nessuna scelta
    v.selected = MenuView::kLines;
    v.buttonA = a;
    v.buttonB = "";
    v.buttonC = c;
  };
  const char* title = "";
  const char* hint = "";
  char question[32];
  switch (screen_) {
    case Screen::Closed: break;
    case Screen::Start: {
      Item items[kMaxItems];
      const size_t count = buildItems(items);
      const char* names[] = {"Attiva il diario cifrato", "Prosegui lo stesso", "Diario nuovo", "Esci"};
      for (size_t i = 0; i < count; ++i) text(names[static_cast<size_t>(items[i])]);
      switch (vault_.state()) {
        case VaultState::NotConfigured: title = "DIARIO NON ATTIVO"; hint = "Non sto salvando nulla"; break;
        case VaultState::KeyError: title = "CHIAVE ILLEGGIBILE"; hint = "Non registro: serve un diario nuovo"; break;
        case VaultState::FileMissing: title = "DIARIO NON TROVATO"; hint = "Non registro: microSD diversa?"; break;
        default: title = "MANCANO DELLE RIGHE"; hint = "Non registro: file accorciato"; break;
      }
      break;
    }
    case Screen::Continue:
      title = "PROSEGUIRE LO STESSO?";
      hint = "Le righe perse non tornano";
      pair("No, controllo la microSD", "Si', prosegui");
      break;
    case Screen::Replace:
      title = "INIZIARE UN DIARIO NUOVO?";
      hint = "Il vecchio file resta com'e'";
      pair("No, tengo quello di adesso", "Si', con un codice nuovo");
      break;
    case Screen::Info: {
      const InfoPage& page = kInfo[step_ < kInfoPages ? step_ : 0];
      title = page.title;
      for (const char* line : page.lines) text(line);
      plain("ESCI", "AVANTI");
      break;
    }
    case Screen::Consent:
      title = "ATTIVARE IL DIARIO?";
      hint = "Senza codice non c'e' recupero";
      pair("No, non adesso", "Si', attiva il diario");
      break;
    case Screen::CodeWarning:
      title = "CODICE DI RECUPERO";
      text("Lo vedi solo adesso.");
      text("Fai una FOTO del QR.");
      text("Non aprire link e non");
      text("cercarlo sul web.");
      text("Nessuno deve guardare.");
      plain("ESCI", "MOSTRA");
      break;
    case Screen::ShowQr: plain("PAROLE", "FATTO"); break;
    case Screen::ShowWords: plain("QR", "FATTO"); break;
    case Screen::CodeSaved:
      title = "FOTO LEGGIBILE?";
      hint = "Dopo non lo rivedrai piu'";
      pair("Fammi rivedere il codice", "Si', verifica");
      break;
    case Screen::Quiz:
      snprintf(question, sizeof(question), "QUAL E' LA PAROLA %u?",
               static_cast<unsigned>(quizWord_[step_ < kQuizCount ? step_ : 0] % kWordCount + 1));
      title = question;
      hint = "Leggila dalla foto del codice";
      for (uint16_t option : quizOption_) text(kRecoveryWords[option % 2048]);
      break;
    case Screen::Message:
      title = message_[0];
      pair(message_[1], message_[2]);
      plain("", "");
      v.buttonB = "OK";
      break;
  }
  snprintf(v.title, sizeof(v.title), "%s", title);
  snprintf(v.hint, sizeof(v.hint), "%s", hint);
}
