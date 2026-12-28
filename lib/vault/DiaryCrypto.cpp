#include "DiaryCrypto.h"

#include <sodium.h>
#include <stdio.h>
#include <string.h>

#include "Crc32.h"

namespace {

const int kBase64 = sodium_base64_VARIANT_URLSAFE_NO_PADDING;
const char kLabel[] = "SCBB diario chiave v1";

void nameKeys(WriteKeys& keys) {
  uint8_t id[crypto_generichash_BYTES_MIN];
  crypto_generichash(id, sizeof(id), keys.box, sizeof(keys.box), nullptr, 0);
  memcpy(keys.id, id, sizeof(keys.id));
}

// Divide la riga nei suoi campi; non dice ancora nulla sulla sua autenticita'.
bool split(const char* line, size_t length, const char* tag, uint32_t& number, size_t& bodyStart, size_t& bodyEnd) {
  if (length < 8 || length >= kMaxRecord || memcmp(line, tag, 2) != 0 || line[2] != ';') return false;
  size_t at = 3;
  uint64_t value = 0;
  while (at < length && line[at] >= '0' && line[at] <= '9') {
    value = value * 10 + static_cast<uint64_t>(line[at++] - '0');
    if (value >= UINT32_MAX) return false;
  }
  if (at == 3 || value == 0 || at >= length || line[at] != ';') return false;
  number = static_cast<uint32_t>(value);
  bodyStart = at + 1;
  bodyEnd = bodyStart;
  while (bodyEnd < length && line[bodyEnd] != ';') ++bodyEnd;
  return bodyEnd < length;
}

}  // namespace

bool cryptoReady() { return sodium_init() >= 0; }

void deriveSeeds(const uint8_t (&entropy)[kEntropySize], uint8_t (&seed)[32], uint8_t (&mac)[32]) {
  uint8_t master[crypto_kdf_KEYBYTES];
  crypto_generichash(master, sizeof(master), entropy, kEntropySize, reinterpret_cast<const uint8_t*>(kLabel),
                     sizeof(kLabel) - 1);
  crypto_kdf_derive_from_key(seed, sizeof(seed), 1, "scbbbox1", master);
  crypto_kdf_derive_from_key(mac, sizeof(mac), 2, "scbbmac1", master);
  sodium_memzero(master, sizeof(master));
}

void writeKeysFrom(const uint8_t (&entropy)[kEntropySize], WriteKeys& keys) {
  uint8_t seed[crypto_box_SEEDBYTES];
  uint8_t secret[crypto_box_SECRETKEYBYTES];  // esiste solo qui, per un istante
  deriveSeeds(entropy, seed, keys.mac);
  crypto_box_seed_keypair(keys.box, secret, seed);
  sodium_memzero(secret, sizeof(secret));
  sodium_memzero(seed, sizeof(seed));
  nameKeys(keys);
}

void storeWriteKeys(const WriteKeys& keys, uint8_t (&bytes)[kWriteKeysSize]) {
  memcpy(bytes, "SCW1", 4);
  memcpy(bytes + 4, keys.box, 32);
  memcpy(bytes + 36, keys.mac, 32);
  const uint32_t crc = crc32(bytes, 68);
  for (int i = 0; i < 4; ++i) bytes[68 + i] = static_cast<uint8_t>(crc >> 8 * i);
}

bool loadWriteKeys(const uint8_t (&bytes)[kWriteKeysSize], WriteKeys& keys) {
  uint32_t crc = 0;
  for (int i = 0; i < 4; ++i) crc |= static_cast<uint32_t>(bytes[68 + i]) << 8 * i;
  if (memcmp(bytes, "SCW1", 4) != 0 || crc != crc32(bytes, 68)) return false;
  memcpy(keys.box, bytes + 4, 32);
  memcpy(keys.mac, bytes + 36, 32);
  nameKeys(keys);
  return true;
}

size_t sealRecord(const WriteKeys& keys, uint32_t number, const char* text, size_t length, char (&out)[kMaxRecord],
                  const char (&tag)[3]) {
  if (length == 0 || length > (tag[0] == 'E' ? kMaxPlain : kMaxWide)) return 0;
  uint8_t plain[kMaxPadded];
  uint8_t sealed[kMaxPadded + crypto_box_SEALBYTES];
  uint8_t mac[crypto_auth_BYTES];
  size_t padded = 0;
  memcpy(plain, text, length);
  if (sodium_pad(&padded, plain, length, kPadBlock, sizeof(plain)) != 0) return 0;
  const bool ok = crypto_box_seal(sealed, plain, padded, keys.box) == 0;
  sodium_memzero(plain, sizeof(plain));
  if (!ok) return 0;
  size_t used = static_cast<size_t>(snprintf(out, sizeof(out), "%s;%lu;", tag, static_cast<unsigned long>(number)));
  sodium_bin2base64(out + used, sizeof(out) - used, sealed, padded + crypto_box_SEALBYTES, kBase64);
  used = strlen(out);
  // Il MAC copre anche versione e numero: le righe non si possono scambiare.
  if (crypto_auth(mac, reinterpret_cast<const uint8_t*>(out), used, keys.mac) != 0) return 0;
  out[used++] = ';';
  sodium_bin2base64(out + used, sizeof(out) - used, mac, sizeof(mac), kBase64);
  return strlen(out);
}

bool verifyRecord(const WriteKeys& keys, const char* line, size_t length, uint32_t& number,
                  const char** body, size_t* bodyLength, const char (&tag)[3]) {
  size_t start, end;
  uint8_t mac[crypto_auth_BYTES];
  size_t macSize = 0;
  if (!split(line, length, tag, number, start, end)) return false;
  if (sodium_base642bin(mac, sizeof(mac), line + end + 1, length - end - 1, nullptr, &macSize, nullptr, kBase64) != 0 ||
      macSize != sizeof(mac)) {
    return false;
  }
  if (crypto_auth_verify(mac, reinterpret_cast<const uint8_t*>(line), end, keys.mac) != 0) return false;
  if (body != nullptr) *body = line + start;
  if (bodyLength != nullptr) *bodyLength = end - start;
  return true;
}
