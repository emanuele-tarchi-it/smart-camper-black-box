// Trasforma i dati in testo per display e log. Solo ASCII: i font usati
// non hanno lettere accentate.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "BmsSnapshot.h"

enum class Flow : uint8_t { Idle, Charging, Discharging };

Flow flowOf(int32_t currentMa, int32_t idleMa);
const char* toString(Flow flow);
const char* stateTitle(LinkState state);

enum class Health : uint8_t { Good, Busy, Bad };
struct StatusView {
  char title[24];
  Health health;
};
// Quello che legge chi guida: un collegamento attivo che non porta dati nuovi
// e' "DATI VECCHI", non "CONNESSO".
StatusView statusView(const BmsSnapshot& snapshot, uint32_t nowMs, uint32_t staleMs);

// value in millesimi, arrotondato a `decimals` (0..3). Mai "-0.0".
void formatMilli(char* out, size_t size, int32_t value, uint8_t decimals, bool plusSign = false);
// "3 s", "12 min", "5 h"
void formatAge(char* out, size_t size, uint32_t ageMs);
// Solo la coda di un indirizzo Bluetooth ("..ee:ff"): basta a distinguere due
// BMS omonimi senza lasciare l'indirizzo intero nei log.
void maskAddress(char* out, size_t size, const char* address);
// Byte in esadecimale separati da spazi; tronca se non c'e' posto.
void formatHex(char* out, size_t size, const uint8_t* data, size_t length);
