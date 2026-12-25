// Schermate con tre pulsanti per attivare, sbloccare e recuperare il diario.
// Decide e agisce sulla custodia; disegnare spetta al display.
#pragma once
#include "DiaryMenu.h"
#include "Vault.h"

class VaultMenu {
 public:
  // Che cosa mostrare al posto delle righe.
  enum class Special : uint8_t { None, Qr, Words };

  VaultMenu(Vault& vault, Diary& diary);

  bool open() const { return screen_ != Screen::Closed; }
  void start(uint32_t nowMs);  // sceglie la prima schermata dallo stato
  void close();                // cancella dalla memoria ogni segreto non ancora attivo
  void pressA();
  void pressC();
  void pressB(const Moment& now, uint32_t nowMs);
  void view(MenuView& out, uint32_t nowMs) const;
  const NumberEditor& editor() const { return editor_; }
  Special special() const;
  // Valido solo mentre special() non e' None.
  const char* qrText() const { return qrText_; }
  const char* word(size_t index) const { return kRecoveryWords[words_[index]]; }
  // Copiare 12 parole o fotografare un codice richiede tempo.
  uint32_t timeoutMs() const;

 private:
  enum class Screen : uint8_t {
    Closed, Start, Info, Consent, NewPin, RepeatPin, CodeWarning, ShowQr, ShowWords, CodeSaved, Quiz,
    Unlock, Accept, Lost, Letters, Review, Message
  };
  enum class Item : uint8_t { Activate, Recover, RefuelNow, Unlock, Forgotten, Accept, Exit };
  static const size_t kMaxItems = 5;
  static const size_t kQuizCount = 3;
  static const size_t kQuizOptions = 5;

  size_t buildItems(Item (&items)[kMaxItems]) const;
  size_t choices() const;
  void go(Screen screen);
  void message(const char* title, const char* first, const char* second = "");
  void askPin(Screen screen);
  void readPin(char (&pin)[kPinDigits + 1]) const;
  void pinEntered(uint32_t nowMs);
  void showUnlockResult(UnlockResult result, uint32_t nowMs);
  void newCode();
  void explain();
  void nextQuestion();
  void finish();
  void wipe();

  Vault& vault_;
  Diary& diary_;
  Screen screen_;
  size_t selected_;
  size_t step_;       // pagina delle spiegazioni, domanda o parola corrente
  bool recovering_;   // il codice e' stato inserito, non generato
  bool review_;       // si corregge una sola parola gia' inserita
  uint8_t entropy_[kEntropySize];
  uint16_t words_[kWordCount];
  char pin_[kPinDigits + 1];
  char qrText_[kQrTextSize];
  size_t quizWord_[kQuizCount];
  uint16_t quizOption_[kQuizOptions];
  NumberEditor editor_;
  WordPicker picker_;
  char message_[3][32];
};
