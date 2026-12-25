// Codice di recupero: 128 bit casuali scritti come 12 parole italiane (BIP-39).
#pragma once
#include <stddef.h>
#include <stdint.h>

const size_t kEntropySize = 16;
const size_t kWordCount = 12;
const size_t kMaxWordLength = 9;
extern const char* const kRecoveryWords[2048];

void wordsFromEntropy(const uint8_t (&entropy)[kEntropySize], uint16_t (&words)[kWordCount]);

// Testo del QR: "SCBB1 " e le 12 parole. Il telefono lo mostra cosi' com'e'.
const size_t kQrTextSize = 6 + kWordCount * (kMaxWordLength + 1) + 1;
void recoveryText(const uint16_t (&words)[kWordCount], char* out, size_t size);
