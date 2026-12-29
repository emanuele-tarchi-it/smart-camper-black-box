#include "InstantReadout.h"

#include <string.h>

#include "Aes128.h"

using vanlibre::ChargeStage;
using vanlibre::Confidence;
using vanlibre::Origin;
using vanlibre::PowerReading;
using vanlibre::SourceKind;
using vanlibre::Value;

namespace victron {
namespace {

const size_t kHeader = 10;        // produttore 2, prefisso 2, prodotto 2, tipo 1, contatore 2, chiave 1
const uint8_t kProductAdvertisement = 0x10;
const uint32_t kMaxPlausibleMv = 100000;  // limite nostro, non di Victron

// Campi numerati come nel documento Victron: il bit 32 e' il primo cifrato.
// Un campo che non entra nel record vale "assente", mai zero.
class Fields {
 public:
  Fields(const uint8_t* data, size_t length) : data_(data), bits_(length * 8) {}

  bool raw(unsigned start, unsigned count, uint32_t& out) const {
    const unsigned from = start - 32;
    if (from + count > bits_) return false;
    out = 0;
    for (unsigned i = 0; i < count; ++i) {
      const unsigned at = from + i;
      out |= static_cast<uint32_t>(data_[at / 8] >> (at % 8) & 1u) << i;
    }
    return true;
  }

  Value number(unsigned start, unsigned count, uint32_t notAvailable, int32_t scale, Origin origin,
               bool isSigned = false) const {
    uint32_t bits;
    if (!raw(start, count, bits) || bits == notAvailable) return Value{0, Origin::Unknown};
    int32_t value = static_cast<int32_t>(bits);
    if (isSigned && (bits >> (count - 1) & 1u)) value -= static_cast<int32_t>(1) << count;
    return Value{value * scale, origin};
  }

 private:
  const uint8_t* data_;
  size_t bits_;
};

const uint32_t kNoSuchValue = 0xFFFFFFFFu;  // per i campi senza valore "non disponibile"

ChargeStage stageFrom(uint8_t code) {
  switch (code) {
    case 0: return ChargeStage::Off;
    case 1: return ChargeStage::LowPower;
    case 2: return ChargeStage::Fault;
    case 3: return ChargeStage::Bulk;
    case 4: return ChargeStage::Absorption;
    case 5: return ChargeStage::Float;
    case 6: return ChargeStage::Storage;
    case 7: return ChargeStage::Equalize;
    case 9: return ChargeStage::Inverting;
    case 11: return ChargeStage::PowerSupply;
    case 245: return ChargeStage::Starting;
    case 246: return ChargeStage::Absorption;  // "repeated absorption"
    case 247: return ChargeStage::Recondition;
    case 248: return ChargeStage::BatterySafe;
    case 252: return ChargeStage::ExternalControl;
    default: return ChargeStage::Unknown;
  }
}

void readCharger(const Fields& f, PowerReading& r) {
  uint32_t bits;
  if (f.raw(32, 8, bits) && bits != 0xFF) {
    r.stageReported = true;
    r.stageCode = static_cast<uint8_t>(bits);
    r.stage = stageFrom(r.stageCode);
  }
  if (f.raw(40, 8, bits) && bits != 0xFF) {
    r.errorReported = true;
    r.errorCode = static_cast<uint8_t>(bits);
  }
}

void addPower(PowerReading& r) {
  if (!r.voltageMv.known() || !r.currentMa.known()) return;
  const int64_t mw = static_cast<int64_t>(r.voltageMv.amount) * r.currentMa.amount / 1000;
  if (mw > INT32_MAX || mw < INT32_MIN) return;
  r.powerMw = Value{static_cast<int32_t>(mw), Origin::Calculated};
}

void readBatteryMonitor(const Fields& f, PowerReading& r) {
  r.kind = SourceKind::BatteryMonitor;
  r.remainingMinutes = f.number(32, 16, 0xFFFF, 1, Origin::Estimated);
  r.voltageMv = f.number(48, 16, 0x7FFF, 10, Origin::Measured, true);
  uint32_t bits;
  if (f.raw(64, 16, bits)) {
    r.alarmReported = true;
    r.alarmBits = static_cast<uint16_t>(bits);
  }
  uint32_t aux = 3;
  f.raw(96, 2, aux);
  if (aux == 0) r.starterVoltageMv = f.number(80, 16, kNoSuchValue, 10, Origin::Measured, true);
  if (aux == 1) r.midpointVoltageMv = f.number(80, 16, kNoSuchValue, 10, Origin::Measured);
  if (aux == 2 && f.raw(80, 16, bits)) {
    // Centesimi di kelvin -> decimi di grado, arrotondando al piu' vicino.
    const int32_t centi = static_cast<int32_t>(bits) - 27315;
    r.temperatureDeciC = Value{(centi + (centi >= 0 ? 5 : -5)) / 10, Origin::Measured};
  }
  r.currentMa = f.number(98, 22, 0x3FFFFF, 1, Origin::Measured, true);
  r.consumedMah = f.number(120, 20, 0xFFFFF, 100, Origin::Estimated);  // consumati: positivo
  r.socPermille = f.number(140, 10, 0x3FF, 1, Origin::Estimated);
  addPower(r);
}

void readDcDc(const Fields& f, PowerReading& r) {
  r.kind = SourceKind::DcDcCharger;
  readCharger(f, r);
  r.inputVoltageMv = f.number(48, 16, 0xFFFF, 10, Origin::Measured);
  r.voltageMv = f.number(64, 16, 0x7FFF, 10, Origin::Measured, true);
  uint32_t bits;
  if (f.raw(80, 32, bits)) {
    r.offReasonReported = true;
    r.offReasonBits = bits;
  }
  // Il documento non prevede correnti: corrente e potenza restano sconosciute.
}

void readSolar(const Fields& f, PowerReading& r) {
  r.kind = SourceKind::SolarCharger;
  readCharger(f, r);
  r.voltageMv = f.number(48, 16, 0x7FFF, 10, Origin::Measured, true);
  r.currentMa = f.number(64, 16, 0x7FFF, 100, Origin::Measured, true);
  r.yieldTodayWh = f.number(80, 16, 0xFFFF, 10, Origin::Measured);
  r.inputPowerMw = f.number(96, 16, 0xFFFF, 1000, Origin::Measured);
  r.loadCurrentMa = f.number(112, 9, 0x1FF, 100, Origin::Measured);
  addPower(r);
}

void readAcCharger(const Fields& f, PowerReading& r) {
  r.kind = SourceKind::AcCharger;
  r.confidence = Confidence::Provisional;
  readCharger(f, r);
  // Solo la prima uscita: le altre due esistono su pochi modelli.
  r.voltageMv = f.number(48, 13, 0x1FFF, 10, Origin::Measured);
  r.currentMa = f.number(61, 11, 0x7FF, 100, Origin::Measured);
  uint32_t bits;
  if (f.raw(120, 7, bits) && bits != 0x7F) {
    r.temperatureDeciC = Value{(static_cast<int32_t>(bits) - 40) * 10, Origin::Measured};
  }
  addPower(r);
}

bool plausibleVoltage(const Value& v) {
  return !v.known() || (v.amount >= -1000 && v.amount <= static_cast<int32_t>(kMaxPlausibleMv));
}

bool plausible(const PowerReading& r) {
  if (!plausibleVoltage(r.voltageMv) || !plausibleVoltage(r.inputVoltageMv)) return false;
  if (r.socPermille.known() && r.socPermille.amount > 1000) return false;
  return r.voltageMv.known() || r.inputVoltageMv.known() || r.stageReported;
}

bool near(const Value& a, const Value& b, int32_t limit) {
  if (!a.known() || !b.known()) return true;
  const int32_t delta = a.amount - b.amount;
  return delta <= limit && delta >= -limit;
}

// Due letture vicine nel tempo devono somigliarsi: con una chiave sbagliata
// ogni annuncio produce numeri nuovi a caso.
bool coherent(const PowerReading& a, const PowerReading& b) {
  if (a.kind != b.kind) return false;
  if (b.stageReported && b.stage == ChargeStage::Unknown && b.stageCode != a.stageCode) return false;
  return near(a.voltageMv, b.voltageMv, 3000) && near(a.socPermille, b.socPermille, 50);
}

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

}  // namespace

// --- Chiave -------------------------------------------------------------------------

bool parseKeyHex(const char* hex, uint8_t (&out)[kKeySize]) {
  if (hex == nullptr) return false;
  uint8_t parsed[16];
  bool ok = true;
  for (int i = 0; ok && i < 32; ++i) {
    const int digit = hexDigit(hex[i]);  // il terminatore non e' una cifra: ci si ferma
    ok = digit >= 0;
    if (ok) parsed[i / 2] = static_cast<uint8_t>(i % 2 ? (parsed[i / 2] << 4 | digit) : digit);
  }
  ok = ok && hex[32] == '\0';
  if (ok) memcpy(out, parsed, sizeof(out));
  wipe(parsed, sizeof(parsed));
  return ok;
}

bool InstantKey::parse(const char* hex) {
  if (!parseKeyHex(hex, bytes_)) return false;
  set_ = true;
  return true;
}

void InstantKey::set(const uint8_t (&bytes)[kKeySize]) {
  memcpy(bytes_, bytes, sizeof(bytes_));
  set_ = true;
}

void InstantKey::clear() {
  wipe(bytes_, sizeof(bytes_));
  set_ = false;
}

// --- Annuncio -----------------------------------------------------------------------

Outcome parseAdvertisement(const uint8_t* data, size_t length, Advertisement& out) {
  if (length < 3) return Outcome::TooShort;
  if ((data[0] | data[1] << 8) != kCompanyId || data[2] != kProductAdvertisement) return Outcome::NotInstantReadout;
  // Il byte 3 varia tra i dispositivi e il suo significato non e' documentato.
  if (length <= kHeader) return Outcome::TooShort;
  out.productId = static_cast<uint16_t>(data[4] | data[5] << 8);
  out.recordType = data[6];
  out.counter = static_cast<uint16_t>(data[7] | data[8] << 8);
  out.keyCheck = data[9];
  out.length = length - kHeader < kMaxRecord ? length - kHeader : kMaxRecord;
  memset(out.encrypted, 0, sizeof(out.encrypted));
  memcpy(out.encrypted, data + kHeader, out.length);
  return Outcome::Ok;
}

void decryptRecord(const InstantKey& key, uint16_t counter, const uint8_t* in, size_t length, uint8_t* out) {
  uint8_t block[16] = {static_cast<uint8_t>(counter & 0xFF), static_cast<uint8_t>(counter >> 8)};
  uint8_t stream[16];
  aes128EncryptBlock(key.bytes_, block, stream);
  for (size_t i = 0; i < length && i < kMaxRecord; ++i) out[i] = in[i] ^ stream[i];
  wipe(stream, sizeof(stream));
}

Outcome decode(const Advertisement& a, const InstantKey& key, uint32_t nowMs, PowerReading& out) {
  void (*read)(const Fields&, PowerReading&) = nullptr;
  switch (static_cast<RecordType>(a.recordType)) {
    case RecordType::BatteryMonitor: read = readBatteryMonitor; break;
    case RecordType::DcDcConverter: read = readDcDc; break;
    case RecordType::SolarCharger: read = readSolar; break;
    case RecordType::AcCharger: read = readAcCharger; break;
  }
  if (read == nullptr) return Outcome::UnsupportedRecord;
  if (!key.isSet()) return Outcome::NoKey;
  if (!key.mayMatch(a.keyCheck)) return Outcome::KeyMismatch;

  uint8_t plain[kMaxRecord];
  decryptRecord(key, a.counter, a.encrypted, a.length, plain);
  PowerReading r = PowerReading();
  r.protocol = vanlibre::Protocol::VictronInstantReadout;
  r.confidence = Confidence::Documented;
  r.receivedMs = nowMs;
  read(Fields(plain, a.length), r);
  if (!plausible(r)) return Outcome::Implausible;
  out = r;
  return Outcome::Ok;
}

// --- Dispositivo nel tempo ------------------------------------------------------------

InstantReadoutSource::InstantReadoutSource(uint32_t staleMs) : staleMs_(staleMs) { restart(); }

void InstantReadoutSource::restart() {
  last_ = Advertisement();
  candidate_ = reading_ = PowerReading();
  heard_ = mismatch_ = confirmed_ = false;
  streak_ = implausible_ = 0;
}

bool InstantReadoutSource::setKey(const char* hex) {
  if (!key_.parse(hex)) return false;
  restart();
  return true;
}

void InstantReadoutSource::setKey(const uint8_t (&bytes)[kKeySize]) {
  key_.set(bytes);
  restart();
}

void InstantReadoutSource::forgetKey() {
  key_.clear();
  restart();
}

Outcome InstantReadoutSource::onAdvertisement(const uint8_t* data, size_t length, uint32_t nowMs) {
  Advertisement a = Advertisement();
  Outcome outcome = parseAdvertisement(data, length, a);
  if (outcome != Outcome::Ok) return outcome;

  // Una ritrasmissione non rinfresca l'eta': i dati sono quelli di prima.
  if (heard_ && a.counter == last_.counter && a.length == last_.length &&
      memcmp(a.encrypted, last_.encrypted, a.length) == 0) {
    return Outcome::Repeated;
  }

  PowerReading r;
  outcome = decode(a, key_, nowMs, r);
  // Un annuncio con la chiave diversa puo' essere falso: si segnala, ma non si
  // cancellano ne' la chiave ne' l'ultima lettura buona, che invecchia da sola.
  if (outcome == Outcome::KeyMismatch) mismatch_ = true;
  if (outcome == Outcome::Implausible) {
    mismatch_ = false;
    streak_ = 0;
    if (implausible_ < 255) ++implausible_;
  }
  if (outcome == Outcome::Ok || outcome == Outcome::Implausible) {
    last_ = a;  // cosi' la stessa trasmissione ripetuta conta una volta sola
    heard_ = true;
  }
  if (outcome != Outcome::Ok) return outcome;

  mismatch_ = false;
  if (streak_ > 0 && coherent(candidate_, r)) {
    if (streak_ < kConfirmations) ++streak_;
  } else {
    streak_ = 1;
  }
  candidate_ = r;
  if (streak_ >= kConfirmations) {
    implausible_ = 0;  // solo qui: con una chiave errata ogni tanto esce un numero sensato
    reading_ = r;
    confirmed_ = true;
  }
  return Outcome::Ok;
}

InstantReadoutSource::Status InstantReadoutSource::status(uint32_t nowMs) const {
  if (!key_.isSet()) return Status::NoKey;
  if (confirmed_ && reading_.ageMs(nowMs) <= staleMs_) return Status::Fresh;
  if (mismatch_) return Status::WrongKey;
  if (implausible_ >= kSuspectAfter) return Status::SuspectKey;
  if (confirmed_) return Status::Stale;
  return heard_ ? Status::Confirming : Status::Waiting;
}

// --- Testi ----------------------------------------------------------------------------

const char* toString(Outcome outcome) {
  switch (outcome) {
    case Outcome::Ok: return "ok";
    case Outcome::Repeated: return "ripetuto";
    case Outcome::NotInstantReadout: return "altro annuncio";
    case Outcome::TooShort: return "troppo corto";
    case Outcome::UnsupportedRecord: return "tipo non gestito";
    case Outcome::NoKey: return "chiave assente";
    case Outcome::KeyMismatch: return "chiave diversa";
    case Outcome::Implausible: return "valori impossibili";
  }
  return "?";
}

const char* toString(InstantReadoutSource::Status status) {
  typedef InstantReadoutSource::Status Status;
  switch (status) {
    case Status::NoKey: return "CHIAVE ASSENTE";
    case Status::Waiting: return "IN ATTESA";
    case Status::WrongKey: return "CHIAVE DIVERSA";
    case Status::SuspectKey: return "CONTROLLA LA CHIAVE";
    case Status::Confirming: return "VERIFICA IN CORSO";
    case Status::Fresh: return "DATI AGGIORNATI";
    case Status::Stale: return "DATI VECCHI";
  }
  return "?";
}

const char* alarmText(uint8_t bit) {
  static const char* const kTexts[] = {
      "TENSIONE BASSA", "TENSIONE ALTA", "CARICA BASSA", "MOTORE: TENSIONE BASSA", "MOTORE: TENSIONE ALTA",
      "TEMPERATURA BASSA", "TEMPERATURA ALTA", "PUNTO MEDIO", "SOVRACCARICO", "ONDULAZIONE DC",
      "USCITA AC BASSA", "USCITA AC ALTA", "CORTO CIRCUITO", "BLOCCO BMS"};
  return bit < sizeof(kTexts) / sizeof(kTexts[0]) ? kTexts[bit] : nullptr;
}

const char* offReasonText(uint8_t bit) {
  static const char* const kTexts[] = {
      "NESSUNA ALIMENTAZIONE", "SPENTO DA INTERRUTTORE", "SPENTO DA IMPOSTAZIONE", "INGRESSO REMOTO",
      "PROTEZIONE ATTIVA", "PAYGO", "FERMATO DAL BMS", "MOTORE SPENTO", "ANALISI TENSIONE INGRESSO"};
  return bit < sizeof(kTexts) / sizeof(kTexts[0]) ? kTexts[bit] : nullptr;
}

}  // namespace victron
