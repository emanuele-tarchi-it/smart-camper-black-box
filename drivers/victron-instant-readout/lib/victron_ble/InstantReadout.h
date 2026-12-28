// Victron Instant Readout: legge gli annunci Bluetooth, non si collega e non
// trasmette nulla. In questa libreria non esiste alcuna funzione che invia.
// Fonti, incertezze e differenze: docs/instant-readout.md
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "PowerReading.h"

namespace victron {

const size_t kKeySize = 16;
// Esattamente 32 cifre esadecimali; altrimenti false e out resta com'era.
bool parseKeyHex(const char* hex, uint8_t (&out)[kKeySize]);

// Chiave di un dispositivo. Non si copia, non si stampa, non si rilegge.
class InstantKey {
 public:
  InstantKey() : bytes_(), set_(false) {}
  ~InstantKey() { clear(); }
  InstantKey(const InstantKey&) = delete;
  InstantKey& operator=(const InstantKey&) = delete;

  // Esattamente 32 cifre esadecimali. Se non valida, quella precedente resta.
  bool parse(const char* hex);
  void set(const uint8_t (&bytes)[kKeySize]);
  void clear();
  bool isSet() const { return set_; }
  // Solo il primo byte viaggia nell'annuncio: false = chiave sbagliata di
  // sicuro, true = forse giusta.
  bool mayMatch(uint8_t firstByte) const { return set_ && bytes_[0] == firstByte; }

 private:
  friend void decryptRecord(const InstantKey&, uint16_t, const uint8_t*, size_t, uint8_t*);
  uint8_t bytes_[16];
  bool set_;
};

const uint16_t kCompanyId = 0x02E1;  // Victron Energy nel registro Bluetooth SIG
const size_t kMaxRecord = 16;        // un blocco AES: basta per i campi noti

enum class RecordType : uint8_t { SolarCharger = 0x01, BatteryMonitor = 0x02, DcDcConverter = 0x04, AcCharger = 0x08 };

struct Advertisement {
  uint16_t productId;
  uint8_t recordType;
  uint16_t counter;   // usato come nonce
  uint8_t keyCheck;   // primo byte della chiave
  uint8_t encrypted[kMaxRecord];
  size_t length;      // byte cifrati copiati; l'eventuale resto si ignora
};

enum class Outcome : uint8_t {
  Ok,
  Repeated,           // stesso annuncio di prima, ritrasmesso
  NotInstantReadout,  // altro produttore o altro tipo di annuncio Victron
  TooShort,
  UnsupportedRecord,
  NoKey,
  KeyMismatch,
  Implausible         // decifrato, ma con valori impossibili: di solito chiave errata
};
const char* toString(Outcome outcome);

// data comincia dai due byte del produttore (E1 02), come li consegna NimBLE.
Outcome parseAdvertisement(const uint8_t* data, size_t length, Advertisement& out);

// Se non restituisce Ok, out non viene modificato.
Outcome decode(const Advertisement& advertisement, const InstantKey& key, uint32_t nowMs, vanlibre::PowerReading& out);

// AES-CTR su un solo blocco. out ha posto per length byte, al massimo 16.
void decryptRecord(const InstantKey& key, uint16_t counter, const uint8_t* in, size_t length, uint8_t* out);

const char* alarmText(uint8_t bit);      // nullptr se il bit non e' documentato
const char* offReasonText(uint8_t bit);  // idem

// Un dispositivo seguito nel tempo. Chi chiama filtra gli annunci per indirizzo:
// l'indirizzo non entra mai qui, quindi non puo' finire in un log.
class InstantReadoutSource {
 public:
  enum class Status : uint8_t {
    NoKey,
    Waiting,      // nessun annuncio ancora
    WrongKey,     // il primo byte non corrisponde: chiave cambiata o errata
    SuspectKey,   // il primo byte corrisponde ma i valori non hanno senso
    Confirming,   // valori sensati, ma ancora pochi per fidarsi
    Fresh,
    Stale
  };
  // Dopo quanti annunci diversi e coerenti si mostrano i valori.
  static const uint8_t kConfirmations = 3;
  static const uint8_t kSuspectAfter = 5;

  explicit InstantReadoutSource(uint32_t staleMs = 10000);

  bool setKey(const char* hex);
  void setKey(const uint8_t (&bytes)[kKeySize]);
  void forgetKey();
  void forgetReadings() { restart(); }  // la chiave resta
  bool keyMayMatch(uint8_t firstByte) const { return key_.mayMatch(firstByte); }
  Outcome onAdvertisement(const uint8_t* data, size_t length, uint32_t nowMs);

  Status status(uint32_t nowMs) const;
  // nullptr finche' non e' confermata. Puo' essere vecchia: controllare status().
  const vanlibre::PowerReading* reading() const { return confirmed_ ? &reading_ : nullptr; }

 private:
  void restart();
  InstantKey key_;
  uint32_t staleMs_;
  Advertisement last_;
  vanlibre::PowerReading candidate_;
  vanlibre::PowerReading reading_;
  bool heard_;
  bool mismatch_;
  bool confirmed_;
  uint8_t streak_;
  uint8_t implausible_;
};
const char* toString(InstantReadoutSource::Status status);

}  // namespace victron
