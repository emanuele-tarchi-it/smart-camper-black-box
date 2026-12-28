// Cifratura del diario. Solo costruzioni di libsodium, nessuna inventata, e solo
// il lato che SCRIVE: la decifratura sta in lib/diary_reader, fuori dal firmware.
// Formato, chiavi e limiti: docs/m3-privacy.md
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "RecoveryWords.h"

// Tutto cio' che resta nel M5Stack dopo l'attivazione. Non permette di leggere.
struct WriteKeys {
  uint8_t box[32];  // chiave pubblica X25519
  uint8_t mac[32];  // HMAC-SHA-512-256: riconosce righe rovinate o estranee
  uint8_t id[4];    // nome del file, ricavato dalla chiave pubblica
};
const size_t kWriteKeysSize = 4 + 32 + 32 + 4;

bool cryptoReady();  // da chiamare all'avvio: false = nessuna scrittura
// Le due chiavi derivate dal codice. seed e' segreto: genera anche la chiave
// privata, che chi scrive non conserva.
void deriveSeeds(const uint8_t (&entropy)[kEntropySize], uint8_t (&seed)[32], uint8_t (&mac)[32]);
void writeKeysFrom(const uint8_t (&entropy)[kEntropySize], WriteKeys& keys);
void storeWriteKeys(const WriteKeys& keys, uint8_t (&bytes)[kWriteKeysSize]);
bool loadWriteKeys(const uint8_t (&bytes)[kWriteKeysSize], WriteKeys& keys);

// Riga cifrata: E1;<numero>;<base64 del testo sigillato>;<base64 del MAC>
const size_t kMaxPlain = 160;
const size_t kPadBlock = 128;  // la lunghezza non deve rivelare il tipo di evento
const size_t kMaxPadded = (kMaxPlain / kPadBlock + 1) * kPadBlock;
const size_t kMaxWide = kMaxPadded - 1;  // righe del registro energia: stesso ingombro, testo piu' lungo
const size_t kMaxRecord = 480;
// Restituisce la lunghezza, 0 se il testo non ci sta.
// tag: "E1" per il diario, "W1" per il registro energia. Il MAC copre anche il tag:
// una riga di un tipo non passa mai per l'altro.
size_t sealRecord(const WriteKeys& keys, uint32_t number, const char* text, size_t length, char (&out)[kMaxRecord],
                  const char (&tag)[3] = "E1");
// Controlla il MAC. body e bodyLength indicano il testo ancora sigillato.
bool verifyRecord(const WriteKeys& keys, const char* line, size_t length, uint32_t& number,
                  const char** body = nullptr, size_t* bodyLength = nullptr, const char (&tag)[3] = "E1");
