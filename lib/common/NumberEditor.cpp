#include "NumberEditor.h"

void NumberEditor::begin(uint32_t value, uint8_t digits, uint8_t decimals) {
  count_ = digits < 1 ? 1 : digits > kMaxDigits ? kMaxDigits : digits;
  decimals_ = decimals < count_ ? decimals : static_cast<uint8_t>(count_ - 1);
  cursor_ = 0;
  for (int i = count_ - 1; i >= 0; --i) {
    digits_[i] = static_cast<uint8_t>(value % 10);
    value /= 10;
  }
}

uint32_t NumberEditor::value() const {
  uint32_t value = 0;
  for (uint8_t i = 0; i < count_; ++i) value = value * 10 + digits_[i];
  return value;
}

void NumberEditor::format(char* out, char* cursorText, size_t size) const {
  size_t used = 0;
  for (uint8_t i = 0; i < count_ && used + 2 < size; ++i) {
    if (decimals_ > 0 && i == count_ - decimals_) {
      if (cursorText != nullptr) cursorText[used] = ' ';
      out[used++] = '.';
    }
    if (cursorText != nullptr) cursorText[used] = i == cursor_ ? '^' : ' ';
    out[used++] = static_cast<char>('0' + digits_[i]);
  }
  out[used] = '\0';
  if (cursorText != nullptr) cursorText[used] = '\0';
}
