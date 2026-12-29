// Righe in arrivo dal cavo USB. Una riga troppo lunga si scarta per intero.
#pragma once
#include <Arduino.h>

#include "Aes128.h"

class SerialLine {
 public:
  SerialLine() : text_(), length_(0), overflow_(false) {}
  // Restituisce una riga completa, o nullptr. Vale fino alla chiamata successiva.
  char* poll() {
    if (length_ == 0 && !overflow_) text_[0] = '\0';
    while (Serial.available() > 0) {
      const char c = static_cast<char>(Serial.read());
      if (c != '\n' && c != '\r') {
        if (length_ + 1 < sizeof(text_)) {
          text_[length_++] = c;
        } else {
          overflow_ = true;
        }
        continue;
      }
      const bool complete = length_ > 0 && !overflow_;
      text_[complete ? length_ : 0] = '\0';
      length_ = 0;
      overflow_ = false;
      if (complete) return text_;
    }
    return nullptr;
  }
  // Butta cio' che e' arrivato quando nessuno lo aspettava.
  void discard() {
    while (Serial.available() > 0) Serial.read();
    if (length_ > 0 || overflow_) victron::wipe(text_, sizeof(text_));
    length_ = 0;
    overflow_ = false;
  }

 private:
  char text_[64];
  size_t length_;
  bool overflow_;
};
