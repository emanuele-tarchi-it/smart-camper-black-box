#include "UiText.h"

#include <stdio.h>
#include <string.h>

Flow flowOf(int32_t currentMa, int32_t idleMa) {
  if (currentMa >= idleMa) return Flow::Charging;
  if (currentMa <= -idleMa) return Flow::Discharging;
  return Flow::Idle;
}

const char* toString(Flow flow) {
  switch (flow) {
    case Flow::Idle: return "FERMO";
    case Flow::Charging: return "CARICA";
    case Flow::Discharging: return "SCARICA";
  }
  return "?";
}

const char* stateTitle(LinkState state) {
  switch (state) {
    case LinkState::Scanning: return "CERCO IL BMS";
    case LinkState::Found: return "BMS TROVATO";
    case LinkState::Connecting: return "MI COLLEGO";
    case LinkState::WaitingData: return "ATTENDO DATI";
    case LinkState::Connected: return "CONNESSO";
    case LinkState::Disconnected: return "DISCONNESSO";
    case LinkState::Retrying: return "RIPROVO";
  }
  return "?";
}

StatusView statusView(const BmsSnapshot& s, uint32_t nowMs, uint32_t staleMs) {
  StatusView view;
  view.health = Health::Busy;
  snprintf(view.title, sizeof(view.title), "%s", stateTitle(s.state));
  switch (s.state) {
    case LinkState::Connected:
      view.health = Health::Good;
      if (!s.hasBasic || nowMs - s.basicMs > staleMs) {
        view.health = Health::Bad;
        snprintf(view.title, sizeof(view.title), "DATI VECCHI");
      }
      break;
    case LinkState::Retrying: {
      view.health = Health::Bad;
      const int32_t left = static_cast<int32_t>(s.retryAtMs - nowMs);
      snprintf(view.title, sizeof(view.title), "%s %ld s", stateTitle(s.state), left > 0 ? (left + 999L) / 1000 : 0L);
      break;
    }
    case LinkState::Disconnected: view.health = Health::Bad; break;
    default: break;
  }
  return view;
}

void formatMilli(char* out, size_t size, int32_t value, uint8_t decimals, bool plusSign) {
  static const uint32_t kDivisor[] = {1000, 100, 10, 1};
  static const uint32_t kScale[] = {1, 10, 100, 1000};
  if (decimals > 3) decimals = 3;
  const bool negative = value < 0;
  const uint32_t magnitude = negative ? 0u - static_cast<uint32_t>(value) : static_cast<uint32_t>(value);
  const uint32_t divisor = kDivisor[decimals];
  const uint32_t units = magnitude / divisor + (magnitude % divisor >= (divisor + 1) / 2 ? 1 : 0);
  const char* sign = units == 0 ? "" : negative ? "-" : plusSign ? "+" : "";
  const unsigned long whole = units / kScale[decimals];
  const unsigned long fraction = units % kScale[decimals];
  if (decimals == 0) {
    snprintf(out, size, "%s%lu", sign, whole);
  } else {
    snprintf(out, size, "%s%lu.%0*lu", sign, whole, static_cast<int>(decimals), fraction);
  }
}

void formatAge(char* out, size_t size, uint32_t ageMs) {
  const unsigned long seconds = ageMs / 1000;
  if (seconds < 60) {
    snprintf(out, size, "%lu s", seconds);
  } else if (seconds < 3600) {
    snprintf(out, size, "%lu min", seconds / 60);
  } else {
    snprintf(out, size, "%lu h", seconds / 3600);
  }
}

void maskAddress(char* out, size_t size, const char* address) {
  const size_t length = strlen(address);
  snprintf(out, size, "..%s", length == 17 ? address + 12 : "?");
}

void formatHex(char* out, size_t size, const uint8_t* data, size_t length) {
  static const char kDigits[] = "0123456789ABCDEF";
  if (size == 0) return;
  size_t used = 0;
  for (size_t i = 0; i < length && used + 3 < size; ++i) {
    if (i > 0) out[used++] = ' ';
    out[used++] = kDigits[data[i] >> 4];
    out[used++] = kDigits[data[i] & 0x0F];
  }
  out[used] = '\0';
}
