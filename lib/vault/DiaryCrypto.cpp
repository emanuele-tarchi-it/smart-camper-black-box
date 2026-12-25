#include "DiaryCrypto.h"

#include <sodium.h>
#include <stdio.h>
#include <string.h>

#include "Crc32.h"

namespace {

// Il PIN ha poche combinazioni: a fermare chi ha solo la scheda e' il segreto
// interno. Argon2id rallenta chi ha anche quello, nei limiti di RAM dell'ESP32.
const uint32_t kOpsLimit = 24;
const uint32_t kMemLimit = 32 * 1024;

const size_t kBlock = 128;  // la lunghezza non deve rivelare il tipo di evento
const size_t kMaxPadded = (kMaxPlain / kBlock + 1) * kBlock;
const int kBase64 = sodium_base64_VARIANT_URLSAFE_NO_PADDING;
const char kLabel[] = "SCBB diario chiave v1";

bool wrapKey(const KeyRecord& r, const char* pin, uint8_t (&key)[crypto_secretbox_KEYBYTES]) {
  uint8_t stretched[32];
  if (crypto_pwhash(stretched, sizeof(stretched), pin, strlen(pin), r.salt, r.opsLimit, r.memLimit,
                    crypto_pwhash_ALG_ARGON2ID13) != 0) {
    return false;
  }
  const bool ok = crypto_generichash(key, sizeof(key), stretched, sizeof(stretched), r.deviceSecret,
                                     sizeof(r.deviceSecret)) == 0;
  sodium_memzero(stretched, sizeof(stretched));
  return ok;
}

void nameKeys(WriteKeys& keys) {
  uint8_t id[crypto_generichash_BYTES_MIN];
  crypto_generichash(id, sizeof(id), keys.box, sizeof(keys.box), nullptr, 0);
  memcpy(keys.id, id, sizeof(keys.id));
}

void putU32(uint8_t*& p, uint32_t v) {
  for (int i = 0; i < 4; ++i) *p++ = static_cast<uint8_t>(v >> 8 * i);
}

uint32_t getU32(const uint8_t*& p) {
  uint32_t v = 0;
  for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(*p++) << 8 * i;
  return v;
}

// Divide la riga nei suoi campi; non dice ancora nulla sulla sua autenticita'.
bool split(const char* line, size_t length, uint32_t& number, size_t& bodyStart, size_t& bodyEnd) {
  if (length < 8 || length >= kMaxRecord || memcmp(line, "E1;", 3) != 0) return false;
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

void deriveKeys(const uint8_t (&entropy)[kEntropySize], WriteKeys& keys, uint8_t (&secretBox)[32]) {
  uint8_t master[crypto_kdf_KEYBYTES];
  uint8_t seed[crypto_box_SEEDBYTES];
  crypto_generichash(master, sizeof(master), entropy, kEntropySize, reinterpret_cast<const uint8_t*>(kLabel),
                     sizeof(kLabel) - 1);
  crypto_kdf_derive_from_key(seed, sizeof(seed), 1, "scbbbox1", master);
  crypto_kdf_derive_from_key(keys.mac, sizeof(keys.mac), 2, "scbbmac1", master);
  crypto_box_seed_keypair(keys.box, secretBox, seed);
  nameKeys(keys);
  sodium_memzero(master, sizeof(master));
  sodium_memzero(seed, sizeof(seed));
}

bool protectEntropy(const uint8_t (&entropy)[kEntropySize], const char* pin, KeyRecord& out) {
  uint8_t secretBox[32];
  uint8_t key[crypto_secretbox_KEYBYTES];
  deriveKeys(entropy, out.keys, secretBox);
  sodium_memzero(secretBox, sizeof(secretBox));
  randombytes_buf(out.deviceSecret, sizeof(out.deviceSecret));
  randombytes_buf(out.salt, sizeof(out.salt));
  randombytes_buf(out.nonce, sizeof(out.nonce));
  out.opsLimit = kOpsLimit;
  out.memLimit = kMemLimit;
  if (!wrapKey(out, pin, key)) return false;
  const bool ok = crypto_secretbox_easy(out.sealedEntropy, entropy, kEntropySize, out.nonce, key) == 0;
  sodium_memzero(key, sizeof(key));
  return ok;
}

PinResult openEntropy(const KeyRecord& r, const char* pin, uint8_t (&entropy)[kEntropySize]) {
  uint8_t key[crypto_secretbox_KEYBYTES];
  if (!wrapKey(r, pin, key)) return PinResult::NoMemory;
  const bool ok = crypto_secretbox_open_easy(entropy, r.sealedEntropy, sizeof(r.sealedEntropy), r.nonce, key) == 0;
  sodium_memzero(key, sizeof(key));
  return ok ? PinResult::Ok : PinResult::Wrong;
}

void storeKeyRecord(const KeyRecord& r, uint8_t (&bytes)[kKeyRecordSize]) {
  uint8_t* p = bytes;
  const auto put = [&p](const uint8_t* data, size_t size) {
    memcpy(p, data, size);
    p += size;
  };
  put(reinterpret_cast<const uint8_t*>("SCK1"), 4);
  put(r.keys.box, 32);
  put(r.keys.mac, 32);
  put(r.deviceSecret, 32);
  put(r.salt, sizeof(r.salt));
  put(r.nonce, sizeof(r.nonce));
  put(r.sealedEntropy, sizeof(r.sealedEntropy));
  putU32(p, r.opsLimit);
  putU32(p, r.memLimit);
  putU32(p, crc32(bytes, static_cast<size_t>(p - bytes)));
}

bool loadKeyRecord(const uint8_t* bytes, size_t size, KeyRecord& r) {
  if (size != kKeyRecordSize || memcmp(bytes, "SCK1", 4) != 0) return false;
  const uint8_t* end = bytes + kKeyRecordSize - 4;
  if (getU32(end) != crc32(bytes, kKeyRecordSize - 4)) return false;
  const uint8_t* p = bytes + 4;
  const auto get = [&p](uint8_t* data, size_t count) {
    memcpy(data, p, count);
    p += count;
  };
  get(r.keys.box, 32);
  get(r.keys.mac, 32);
  get(r.deviceSecret, 32);
  get(r.salt, sizeof(r.salt));
  get(r.nonce, sizeof(r.nonce));
  get(r.sealedEntropy, sizeof(r.sealedEntropy));
  r.opsLimit = getU32(p);
  r.memLimit = getU32(p);
  nameKeys(r.keys);
  return true;
}

size_t sealRecord(const WriteKeys& keys, uint32_t number, const char* text, size_t length, char (&out)[kMaxRecord]) {
  if (length == 0 || length > kMaxPlain) return 0;
  uint8_t plain[kMaxPadded];
  uint8_t sealed[kMaxPadded + crypto_box_SEALBYTES];
  uint8_t mac[crypto_auth_BYTES];
  size_t padded = 0;
  memcpy(plain, text, length);
  if (sodium_pad(&padded, plain, length, kBlock, sizeof(plain)) != 0) return 0;
  const bool ok = crypto_box_seal(sealed, plain, padded, keys.box) == 0;
  sodium_memzero(plain, sizeof(plain));
  if (!ok) return 0;
  size_t used = static_cast<size_t>(snprintf(out, sizeof(out), "E1;%lu;", static_cast<unsigned long>(number)));
  sodium_bin2base64(out + used, sizeof(out) - used, sealed, padded + crypto_box_SEALBYTES, kBase64);
  used = strlen(out);
  // Il MAC copre anche versione e numero: le righe non si possono scambiare.
  if (crypto_auth(mac, reinterpret_cast<const uint8_t*>(out), used, keys.mac) != 0) return 0;
  out[used++] = ';';
  sodium_bin2base64(out + used, sizeof(out) - used, mac, sizeof(mac), kBase64);
  return strlen(out);
}

bool verifyRecord(const WriteKeys& keys, const char* line, size_t length, uint32_t& number) {
  size_t start, end;
  uint8_t mac[crypto_auth_BYTES];
  size_t macSize = 0;
  if (!split(line, length, number, start, end)) return false;
  if (sodium_base642bin(mac, sizeof(mac), line + end + 1, length - end - 1, nullptr, &macSize, nullptr, kBase64) != 0 ||
      macSize != sizeof(mac)) {
    return false;
  }
  return crypto_auth_verify(mac, reinterpret_cast<const uint8_t*>(line), end, keys.mac) == 0;
}

size_t openRecord(const WriteKeys& keys, const uint8_t (&secretBox)[32], const char* line, size_t length,
                  char (&text)[kMaxPlain + 1]) {
  uint32_t number;
  size_t start, end;
  uint8_t sealed[kMaxPadded + crypto_box_SEALBYTES];
  uint8_t plain[kMaxPadded];
  size_t size = 0;
  if (!verifyRecord(keys, line, length, number) || !split(line, length, number, start, end)) return 0;
  if (sodium_base642bin(sealed, sizeof(sealed), line + start, end - start, nullptr, &size, nullptr, kBase64) != 0 ||
      size <= crypto_box_SEALBYTES) {
    return 0;
  }
  const size_t padded = size - crypto_box_SEALBYTES;
  size_t plainSize = 0;
  if (crypto_box_seal_open(plain, sealed, size, keys.box, secretBox) == 0 &&
      sodium_unpad(&plainSize, plain, padded, kBlock) == 0 && plainSize <= kMaxPlain) {
    memcpy(text, plain, plainSize);
    text[plainSize] = '\0';
  } else {
    plainSize = 0;
  }
  sodium_memzero(plain, sizeof(plain));
  return plainSize;
}
