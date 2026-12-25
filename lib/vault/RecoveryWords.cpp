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

void recoveryText(const uint16_t (&words)[kWordCount], char* out, size_t size) {
  snprintf(out, size, "SCBB1");
  for (size_t i = 0; i < kWordCount; ++i) {
    const size_t used = strlen(out);
    snprintf(out + used, size - used, " %s", kRecoveryWords[words[i] % 2048]);
  }
}
