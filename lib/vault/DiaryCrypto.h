// Cifratura del diario. Solo costruzioni di libsodium, nessuna inventata:
// formato, chiavi e limiti in docs/m3-privacy.md
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "RecoveryWords.h"

const size_t kPinDigits = 6;

// Cio' che serve per SCRIVERE. Sta sempre nel M5Stack e non permette di leggere.
struct WriteKeys {
  uint8_t box[32];  // chiave pubblica X25519
  uint8_t mac[32];  // HMAC-SHA-512-256: riconosce righe rovinate o estranee
  uint8_t id[4];    // nome del file; non rivela le chiavi
};

// Tutto cio' che resta nella memoria interna. Il codice di recupero c'e' solo
// cifrato: per aprirlo servono insieme il PIN e deviceSecret.
struct KeyRecord {
  WriteKeys keys;
  uint8_t deviceSecret[32];
  uint8_t salt[16];
  uint8_t nonce[24];
  uint8_t sealedEntropy[kEntropySize + 16];
  uint32_t opsLimit;
  uint32_t memLimit;
};
const size_t kKeyRecordSize = 4 + 32 + 32 + 32 + 16 + 24 + kEntropySize + 16 + 4 + 4 + 4;

enum class PinResult : uint8_t { Ok, Wrong, NoMemory };

bool cryptoReady();  // da chiamare all'avvio: false = nessuna scrittura
void deriveKeys(const uint8_t (&entropy)[kEntropySize], WriteKeys& keys, uint8_t (&secretBox)[32]);

// false se manca memoria per il calcolo: niente ripieghi piu' deboli.
bool protectEntropy(const uint8_t (&entropy)[kEntropySize], const char* pin, KeyRecord& out);
PinResult openEntropy(const KeyRecord& record, const char* pin, uint8_t (&entropy)[kEntropySize]);
void storeKeyRecord(const KeyRecord& record, uint8_t (&bytes)[kKeyRecordSize]);
bool loadKeyRecord(const uint8_t* bytes, size_t size, KeyRecord& record);

// Riga cifrata: E1;<numero>;<base64 del testo sigillato>;<base64 del MAC>
const size_t kMaxPlain = 256;
const size_t kMaxRecord = 672;
// Restituisce la lunghezza, 0 se il testo non ci sta.
size_t sealRecord(const WriteKeys& keys, uint32_t number, const char* text, size_t length, char (&out)[kMaxRecord]);
// Controlla il MAC senza decifrare.
bool verifyRecord(const WriteKeys& keys, const char* line, size_t length, uint32_t& number);
// Verifica e decifra; restituisce la lunghezza del testo, 0 se non e' valida.
size_t openRecord(const WriteKeys& keys, const uint8_t (&secretBox)[32], const char* line, size_t length,
                  char (&text)[kMaxPlain + 1]);
