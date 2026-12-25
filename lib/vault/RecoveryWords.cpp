#include "RecoveryWords.h"

#include <sodium.h>
#include <stdio.h>
#include <string.h>

// BIP-39: 128 bit piu' 4 di controllo (inizio di SHA-256) = 12 gruppi da 11 bit.
void wordsFromEntropy(const uint8_t (&entropy)[kEntropySize], uint16_t (&words)[kWordCount]) {
  uint8_t bits[kEntropySize + 1];
  uint8_t hash[crypto_hash_sha256_BYTES];
  crypto_hash_sha256(hash, entropy, kEntropySize);
  memcpy(bits, entropy, kEntropySize);
  bits[kEntropySize] = hash[0];
  for (size_t w = 0; w < kWordCount; ++w) {
    uint16_t value = 0;
    for (size_t b = w * 11; b < (w + 1) * 11; ++b) {
      value = static_cast<uint16_t>(value << 1 | (bits[b / 8] >> (7 - b % 8) & 1));
    }
    words[w] = value;
  }
  sodium_memzero(bits, sizeof(bits));
  sodium_memzero(hash, sizeof(hash));
}

bool entropyFromWords(const uint16_t (&words)[kWordCount], uint8_t (&entropy)[kEntropySize]) {
  uint8_t bits[kEntropySize + 1] = {};
  for (size_t b = 0; b < kWordCount * 11; ++b) {
    if (words[b / 11] >= 2048) return false;
    if (words[b / 11] >> (10 - b % 11) & 1) bits[b / 8] = static_cast<uint8_t>(bits[b / 8] | 0x80 >> b % 8);
  }
  uint8_t hash[crypto_hash_sha256_BYTES];
  crypto_hash_sha256(hash, bits, kEntropySize);
  const bool ok = (hash[0] & 0xF0) == bits[kEntropySize];
  if (ok) memcpy(entropy, bits, kEntropySize);
  sodium_memzero(bits, sizeof(bits));
  sodium_memzero(hash, sizeof(hash));
  return ok;
}

void recoveryText(const uint16_t (&words)[kWordCount], char* out, size_t size) {
  snprintf(out, size, "SCBB");
  for (size_t i = 0; i < kWordCount; ++i) {
    const size_t used = strlen(out);
    snprintf(out + used, size - used, " %s", kRecoveryWords[words[i] % 2048]);
  }
}

void WordPicker::clear() {
  sodium_memzero(prefix_, sizeof(prefix_));
  length_ = 0;
  first_ = 0;
  last_ = 2048;
}

void WordPicker::narrow() {
  first_ = 0;
  while (first_ < 2048 && strncmp(kRecoveryWords[first_], prefix_, length_) != 0) ++first_;
  last_ = first_;
  while (last_ < 2048 && strncmp(kRecoveryWords[last_], prefix_, length_) == 0) ++last_;
}

// Le lettere diverse che possono seguire, in ordine; '\0' se non ce ne sono altre.
char WordPicker::letter(size_t choice) const {
  char previous = '\0';
  for (size_t i = first_; i < last_; ++i) {
    const char c = kRecoveryWords[i][length_];
    if (c == previous || c == '\0') continue;
    previous = c;
    if (choice-- == 0) return c;
  }
  return '\0';
}

size_t WordPicker::choices() const {
  if (listing()) return last_ - first_ + 1;
  size_t count = 0;
  while (letter(count) != '\0') ++count;
  return count + 1;
}

void WordPicker::label(size_t choice, char* out, size_t size) const {
  if (choice + 1 >= choices()) {
    snprintf(out, size, "Correggi");
  } else if (listing()) {
    snprintf(out, size, "%s", kRecoveryWords[first_ + choice]);
  } else {
    snprintf(out, size, "%s%c...", prefix_, letter(choice));
  }
}

int WordPicker::choose(size_t choice, bool& back) {
  back = false;
  if (choice + 1 >= choices()) {
    back = length_ == 0;
    if (length_ > 0) prefix_[--length_] = '\0';
  } else if (listing()) {
    return static_cast<int>(first_ + choice);
  } else {
    prefix_[length_] = letter(choice);
    prefix_[++length_] = '\0';
  }
  narrow();
  return -1;
}
