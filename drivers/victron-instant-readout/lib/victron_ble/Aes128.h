// AES-128, solo cifratura di un blocco: basta per la modalita' CTR.
// Verificato con gli esempi FIPS-197 e NIST SP 800-38A.
#pragma once
#include <stdint.h>

namespace victron {

void aes128EncryptBlock(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]);

// Cancella dati segreti senza che il compilatore possa saltare l'operazione.
void wipe(void* data, unsigned size);

}  // namespace victron
