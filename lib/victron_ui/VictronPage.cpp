#include "VictronPage.h"

#include <stdio.h>
#include <string.h>

using vanlibre::ChargeStage;
using vanlibre::PowerReading;
using vanlibre::Value;
using victron::Slot;
using victron::VictronWatch;
typedef victron::VictronWatch::Status Status;

namespace {

// Un valore sconosciuto e' "--", mai zero.
void number(char (&out)[12], const Value& value, uint8_t decimals, bool sign = false) {
  if (value.known()) {
    formatMilli(out, sizeof(out), value.amount, decimals, sign);
  } else {
    snprintf(out, sizeof(out), "--");
  }
}

const char* stageText(ChargeStage stage) {
  switch (stage) {
    case ChargeStage::Unknown: return "STATO SCONOSCIUTO";
    case ChargeStage::Off: return "SPENTO";
    case ChargeStage::LowPower: return "BASSO CONSUMO";
    case ChargeStage::Fault: return "GUASTO";
    case ChargeStage::Bulk: return "CARICA: BULK";
    case ChargeStage::Absorption: return "CARICA: ABSORPTION";
    case ChargeStage::Float: return "CARICA: FLOAT";
    case ChargeStage::Storage: return "CARICA: STORAGE";
    case ChargeStage::Equalize: return "EQUALIZZAZIONE";
    case ChargeStage::Inverting: return "INVERTER";
    case ChargeStage::PowerSupply: return "ALIMENTATORE";
    case ChargeStage::Starting: return "IN AVVIO";
    case ChargeStage::Recondition: return "RECONDITION";
    case ChargeStage::BatterySafe: return "BATTERY SAFE";
    case ChargeStage::ExternalControl: return "CONTROLLO ESTERNO";
  }
  return "?";
}

const char* firstBit(uint32_t bits, const char* (*text)(uint8_t)) {
  for (uint8_t bit = 0; bit < 32; ++bit) {
    if (bits >> bit & 1u) return text(bit) != nullptr ? text(bit) : "MOTIVO SCONOSCIUTO";
  }
  return nullptr;
}

void shuntText(const PowerReading& r, VictronBlock& b) {
  char soc[12], volt[12], ampere[12], watt[12];
  const Value percent = {r.socPermille.amount * 100, r.socPermille.origin};
  number(soc, percent, 1);
  number(volt, r.voltageMv, 2);
  number(ampere, r.currentMa, 1, true);
  number(watt, r.powerMw, 0, true);
  snprintf(b.values, sizeof(b.values), "%s%%  %s V", soc, volt);
  const char* alarm = r.alarmReported ? firstBit(r.alarmBits, victron::alarmText) : nullptr;
  if (alarm != nullptr) {
    snprintf(b.detail, sizeof(b.detail), "%s", alarm);
    b.health = Health::Bad;
  } else {
    snprintf(b.detail, sizeof(b.detail), "%s A  %s W", ampere, watt);
  }
}

void orionText(const PowerReading& r, VictronBlock& b) {
  char in[12], out[12];
  number(in, r.inputVoltageMv, 2);
  number(out, r.voltageMv, 2);
  snprintf(b.values, sizeof(b.values), "%s > %s V", in, out);
  const char* reason = r.offReasonReported ? firstBit(r.offReasonBits, victron::offReasonText) : nullptr;
  if (r.errorReported && r.errorCode != 0) {
    snprintf(b.detail, sizeof(b.detail), "ERRORE %u", r.errorCode);
    b.health = Health::Bad;
  } else if (reason != nullptr) {
    snprintf(b.detail, sizeof(b.detail), "%s", reason);
  } else {
    snprintf(b.detail, sizeof(b.detail), "%s", r.stageReported ? stageText(r.stage) : "--");
  }
}

}  // namespace

void buildVictronPage(const VictronWatch& watch, uint32_t nowMs, VictronPageView& out) {
  memset(&out, 0, sizeof(out));
  bool anyFresh = false;
  bool anyStale = false;
  for (uint8_t i = 0; i < victron::kSlotCount; ++i) {
    const Slot slot = static_cast<Slot>(i);
    const Status status = watch.status(slot, nowMs);
    VictronBlock& b = out.blocks[i];
    snprintf(b.status, sizeof(b.status), "%s", victron::toString(status));
    b.health = status == Status::Fresh ? Health::Good
               : status == Status::NoKey || status == Status::NotHeard || status == Status::Confirming ? Health::Busy
                                                                                                      : Health::Bad;
    b.dim = status != Status::Fresh;
    anyFresh = anyFresh || status == Status::Fresh;
    anyStale = anyStale || status == Status::Stale;
    const PowerReading* reading = watch.reading(slot);
    if (reading != nullptr) {
      if (slot == Slot::Shunt) shuntText(*reading, b); else orionText(*reading, b);
      if (!out.hasData || reading->ageMs(nowMs) > nowMs - out.dataMs) out.dataMs = reading->receivedMs;
      out.hasData = true;
    } else if (status == Status::NoKey) {
      snprintf(b.detail, sizeof(b.detail), "MENU per la chiave");
    } else if (status == Status::NotHeard) {
      snprintf(b.detail, sizeof(b.detail), "Instant Readout attivo?");
    }
  }
  out.header.health = anyStale ? Health::Bad : anyFresh ? Health::Good : Health::Busy;
  snprintf(out.header.title, sizeof(out.header.title), "%s",
           anyStale ? "DATI VECCHI" : anyFresh ? "VICTRON" : watch.hasKeys() ? "IN ASCOLTO" : "SENZA CHIAVI");
}

bool victronLogLine(const VictronWatch& watch, Slot slot, char* out, size_t size) {
  const PowerReading* reading = watch.reading(slot);
  if (reading == nullptr) return false;
  const PowerReading& r = *reading;
  char a[12], b[12], c[12], d[12];
  if (slot == Slot::Shunt) {
    const Value percent = {r.socPermille.amount * 100, r.socPermille.origin};
    number(a, percent, 1);
    number(b, r.voltageMv, 2);
    number(c, r.currentMa, 3, true);
    number(d, r.consumedMah, 1);
    snprintf(out, size, "SmartShunt: SOC %s%%  %s V  %s A  consumati %s Ah  allarmi 0x%04X", a, b, c, d, r.alarmBits);
  } else {
    number(a, r.inputVoltageMv, 2);
    number(b, r.voltageMv, 2);
    snprintf(out, size, "Orion-Tr: ingresso %s V  uscita %s V  %s (codice %u)  errore %u  spento 0x%08lX", a, b,
             stageText(r.stage), r.stageCode, r.errorCode, static_cast<unsigned long>(r.offReasonBits));
  }
  return true;
}
