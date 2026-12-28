#include "RecordOpener.h"

#include <sodium.h>
#include <string.h>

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

void readKeysFrom(const uint8_t (&entropy)[kEntropySize], ReadKeys& keys) {
  uint8_t seed[crypto_box_SEEDBYTES];
  writeKeysFrom(entropy, keys.write);
  deriveSeeds(entropy, seed, keys.write.mac);
  crypto_box_seed_keypair(keys.write.box, keys.secret, seed);
  sodium_memzero(seed, sizeof(seed));
}

namespace {
size_t openAs(const ReadKeys& keys, const char* line, size_t length, uint32_t& number, char* text, size_t maximum,
              const char (&tag)[3]) {
  const char* body = nullptr;
  size_t bodyLength = 0;
  uint8_t sealed[kMaxPadded + crypto_box_SEALBYTES];
  uint8_t plain[kMaxPadded];
  size_t size = 0;
  size_t plainSize = 0;
  if (!verifyRecord(keys.write, line, length, number, &body, &bodyLength, tag)) return 0;
  if (sodium_base642bin(sealed, sizeof(sealed), body, bodyLength, nullptr, &size, nullptr,
                        sodium_base64_VARIANT_URLSAFE_NO_PADDING) != 0 ||
      size <= crypto_box_SEALBYTES ||
      crypto_box_seal_open(plain, sealed, size, keys.write.box, keys.secret) != 0 ||
      sodium_unpad(&plainSize, plain, size - crypto_box_SEALBYTES, kPadBlock) != 0 || plainSize > maximum) {
    return 0;
  }
  memcpy(text, plain, plainSize);
  text[plainSize] = '\0';
  sodium_memzero(plain, sizeof(plain));
  return plainSize;
}
}  // namespace

size_t openRecord(const ReadKeys& keys, const char* line, size_t length, uint32_t& number, char (&text)[kMaxPlain + 1]) {
  return openAs(keys, line, length, number, text, kMaxPlain, "E1");
}

size_t openEnergyRecord(const ReadKeys& keys, const char* line, size_t length, uint32_t& number, char (&text)[kMaxWide + 1]) {
  return openAs(keys, line, length, number, text, kMaxWide, "W1");
}
