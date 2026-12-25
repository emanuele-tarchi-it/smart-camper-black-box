// Schermate con tre pulsanti per attivare il diario, o decidere che cosa fare
// quando la registrazione e' sospesa. Disegnare spetta al display.
#pragma once
#include "MenuView.h"
#include "Vault.h"

class SetupMenu {
 public:
  // Che cosa mostrare al posto delle righe.
  enum class Special : uint8_t { None, Qr, Words };

  explicit SetupMenu(Vault& vault);

  bool open() const { return screen_ != Screen::Closed; }
  void start();            // sceglie la prima schermata dallo stato
  void startNewDiary();    // codice perso: diario nuovo, dopo una conferma
  void close();            // cancella dalla memoria il codice non ancora attivo
  void pressA();
  void pressB();
  void pressC();
  void view(MenuView& out) const;
  Special special() const;
  // Validi solo mentre special() non e' None.
  const char* qrText() const { return qrText_; }
  const char* word(size_t index) const { return kRecoveryWords[words_[index]]; }
  uint32_t timeoutMs() const;  // copiare 12 parole richiede tempo

 private:
  enum class Screen : uint8_t {
    Closed, Start, Continue, Replace, Info, Consent, CodeWarning, ShowQr, ShowWords, CodeSaved, Quiz, Message
  };
  enum class Item : uint8_t { Activate, Continue, Replace, Exit };
  static const size_t kMaxItems = 3;
  static const size_t kQuizCount = 3;
  static const size_t kQuizOptions = 5;

  size_t buildItems(Item (&items)[kMaxItems]) const;
  size_t choices() const;
  void go(Screen screen);
  void message(const char* title, const char* first, const char* second = "");
  void explain();
  void newCode();
  void startQuiz();
  void nextQuestion();
  void finish();
  void wipe();

  Vault& vault_;
  Screen screen_;
  size_t selected_;
  size_t step_;  // pagina delle spiegazioni o domanda corrente
  uint8_t entropy_[kEntropySize];
  uint16_t words_[kWordCount];
  char qrText_[kQrTextSize];
  size_t quizWord_[kQuizCount];
  uint16_t quizOption_[kQuizOptions];
  char message_[3][32];
};
