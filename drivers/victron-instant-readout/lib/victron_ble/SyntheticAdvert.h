// Costruisce annunci INVENTATI per test e anteprime. Non serve al firmware.
#pragma once
#include <string.h>

#include "InstantReadout.h"

namespace victron {

const char kFakeKey[] = "00112233445566778899aabbccddeeff";

struct SyntheticAdvert {
  uint8_t data[26];
  size_t length;
};

// Mette count bit a partire da start, con la numerazione del documento Victron.
inline void putBits(uint8_t (&plain)[16], unsigned start, unsigned count, uint32_t value) {
  for (unsigned i = 0; i < count; ++i) {
    const unsigned at = start - 32 + i;
    const uint8_t mask = static_cast<uint8_t>(1u << (at % 8));
    if (value >> i & 1u) plain[at / 8] |= mask; else plain[at / 8] &= static_cast<uint8_t>(~mask);
  }
}

inline SyntheticAdvert seal(const char* hexKey, uint8_t type, uint16_t counter, const uint8_t (&plain)[16], size_t length) {
  SyntheticAdvert out;
  uint8_t key[kKeySize] = {};
  parseKeyHex(hexKey, key);
  InstantKey sealed;
  sealed.set(key);
  const uint8_t head[10] = {0xE1, 0x02, 0x10, 0x00, 0x89, 0xA3, type, static_cast<uint8_t>(counter & 0xFF),
                            static_cast<uint8_t>(counter >> 8), key[0]};
  memcpy(out.data, head, sizeof(head));
  decryptRecord(sealed, counter, plain, length, out.data + sizeof(head));  // CTR e' simmetrico
  out.length = sizeof(head) + length;
  return out;
}

inline SyntheticAdvert shuntAdvert(const char* key, uint16_t counter, int32_t centivolt = 1328, int32_t milliampere = -12345,
                                   uint32_t socPermille = 870, uint32_t alarms = 0) {
  uint8_t plain[16];
  memset(plain, 0xFF, sizeof(plain));
  putBits(plain, 32, 16, 1353);
  putBits(plain, 48, 16, static_cast<uint32_t>(centivolt));
  putBits(plain, 64, 16, alarms);
  putBits(plain, 98, 22, static_cast<uint32_t>(milliampere));
  putBits(plain, 120, 20, 416);
  putBits(plain, 140, 10, socPermille);
  return seal(key, 0x02, counter, plain, 15);
}

inline SyntheticAdvert orionAdvert(const char* key, uint16_t counter, uint8_t state = 3, uint8_t error = 0, uint32_t output = 1395,
                                   uint32_t offReason = 0) {
  uint8_t plain[16];
  memset(plain, 0xFF, sizeof(plain));
  putBits(plain, 32, 8, state);
  putBits(plain, 40, 8, error);
  putBits(plain, 48, 16, 1412);
  putBits(plain, 64, 16, output);
  putBits(plain, 80, 32, offReason);
  return seal(key, 0x04, counter, plain, 10);
}

}  // namespace victron
