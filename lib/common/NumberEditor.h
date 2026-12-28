// Inserimento di un numero con tre pulsanti: A cambia la cifra, C passa alla
// successiva, B conferma.
#pragma once
#include <stddef.h>
#include <stdint.h>

class NumberEditor {
 public:
  static const uint8_t kMaxDigits = 8;
  NumberEditor() : digits_(), count_(0), decimals_(0), cursor_(0) {}
  // decimals: quante delle cifre stanno dopo la virgola.
  void begin(uint32_t value, uint8_t digits, uint8_t decimals);
  void increment() { digits_[cursor_] = static_cast<uint8_t>((digits_[cursor_] + 1) % 10); }
  void nextDigit() { cursor_ = static_cast<uint8_t>((cursor_ + 1) % count_); }
  uint32_t value() const;
  // Testo con la virgola e, se cursorText non e' nullo, la riga del cursore.
  void format(char* out, char* cursorText, size_t size) const;

 private:
  uint8_t digits_[kMaxDigits];
  uint8_t count_;
  uint8_t decimals_;
  uint8_t cursor_;
};
