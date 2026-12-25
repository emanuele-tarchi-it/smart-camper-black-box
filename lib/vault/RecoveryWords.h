// Codice di recupero: 128 bit casuali scritti come 12 parole italiane (BIP-39).
#pragma once
#include <stddef.h>
#include <stdint.h>

const size_t kEntropySize = 16;
const size_t kWordCount = 12;
const size_t kMaxWordLength = 9;
extern const char* const kRecoveryWords[2048];

void wordsFromEntropy(const uint8_t (&entropy)[kEntropySize], uint16_t (&words)[kWordCount]);
// false se il controllo finale non torna: parola sbagliata o fuori posto.
bool entropyFromWords(const uint16_t (&words)[kWordCount], uint8_t (&entropy)[kEntropySize]);

// Testo del QR: "SCBB " e le 12 parole. Il telefono lo mostra cosi' com'e'.
const size_t kQrTextSize = 5 + kWordCount * (kMaxWordLength + 1) + 1;
void recoveryText(const uint16_t (&words)[kWordCount], char* out, size_t size);

// Scelta di una parola lettera per lettera: si propongono solo lettere possibili.
class WordPicker {
 public:
  static const size_t kListAt = 4;  // con cosi' poche parole possibili si passa all'elenco
  WordPicker() { clear(); }
  void clear();
  const char* prefix() const { return prefix_; }
  bool listing() const { return last_ - first_ <= kListAt; }
  // Voci: lettere, oppure parole intere. L'ultima e' sempre "correggi".
  size_t choices() const;
  void label(size_t choice, char* out, size_t size) const;
  // Restituisce l'indice della parola scelta, o -1 se si continua.
  // back diventa true se si e' tornati indietro senza lettere da togliere.
  int choose(size_t choice, bool& back);

 private:
  char letter(size_t choice) const;
  void narrow();
  char prefix_[kMaxWordLength + 1];
  size_t length_;
  size_t first_;  // parole che iniziano cosi': [first_, last_)
  size_t last_;
};
