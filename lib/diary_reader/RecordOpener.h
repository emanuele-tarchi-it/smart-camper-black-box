// Decifratura di riferimento. NON fa parte del firmware: il M5Stack non contiene
// questo codice ne' la chiave che richiede. Procedura: docs/m3-privacy.md
#pragma once
#include "DiaryCrypto.h"

struct ReadKeys {
  WriteKeys write;
  uint8_t secret[32];
};

// false se il controllo finale non torna: parola sbagliata o fuori posto.
bool entropyFromWords(const uint16_t (&words)[kWordCount], uint8_t (&entropy)[kEntropySize]);
void readKeysFrom(const uint8_t (&entropy)[kEntropySize], ReadKeys& keys);
// Verifica e decifra. Restituisce la lunghezza del testo, 0 se la riga non vale.
size_t openRecord(const ReadKeys& keys, const char* line, size_t length, uint32_t& number, char (&text)[kMaxPlain + 1]);
// Lo stesso per una riga del registro energia.
size_t openEnergyRecord(const ReadKeys& keys, const char* line, size_t length, uint32_t& number, char (&text)[kMaxWide + 1]);
