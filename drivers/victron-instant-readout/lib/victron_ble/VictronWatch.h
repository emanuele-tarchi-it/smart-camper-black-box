// Lo SmartShunt e l'Orion-Tr Smart di un camper: a ciascuno la sua chiave, e gli
// annunci giusti fra tutti quelli che passano nell'aria.
//
// L'utente inserisce solo la chiave. Quale trasmettitore sia il suo si capisce
// da se': stesso tipo di record, primo byte della chiave, poi valori sensati.
// Il trasmettitore resta un numero opaco, in RAM: non si salva e non si stampa.
#pragma once
#include "InstantReadout.h"

namespace victron {

enum class Slot : uint8_t { Shunt, Orion };
const uint8_t kSlotCount = 2;
const char* slotName(Slot slot);

// Dove restano le chiavi a dispositivo spento.
class KeyStorage {
 public:
  virtual ~KeyStorage() {}
  virtual bool load(Slot slot, uint8_t (&key)[kKeySize]) = 0;
  virtual bool save(Slot slot, const uint8_t (&key)[kKeySize]) = 0;
  virtual bool remove(Slot slot) = 0;
};

class VictronWatch {
 public:
  enum class Status : uint8_t {
    NoKey,
    NotHeard,    // nessun apparecchio di questo tipo nelle vicinanze
    OtherKey,    // sentito uno di questo tipo, ma con un'altra chiave
    CheckKey,    // primo byte giusto e valori assurdi: chiave copiata male
    Confirming,
    Fresh,
    Stale
  };
  enum class KeyResult : uint8_t { Saved, Invalid, NotSaved };

  static const uint32_t kReleaseMs = 60000;    // silenzio dopo cui un altro trasmettitore puo' subentrare
  static const uint32_t kCandidateMs = 10000;  // lo stesso, se i valori non erano ancora confermati

  // Misurato il 28/12/2026: un misuratore vero cambia annuncio circa ogni secondo, ma
  // con segnale debole ne arriva uno ogni 3-10 secondi.
  static const uint32_t kStaleMs = 20000;

  explicit VictronWatch(KeyStorage& storage) : storage_(storage), heard_(0) {}
  void begin();

  KeyResult setKey(Slot slot, const char* hex);
  // false = almeno una e' rimasta nella memoria permanente. In RAM spariscono comunque.
  bool forgetKeys();
  bool hasKey(Slot slot) const { return at(slot).hasKey; }
  bool hasKeys() const { return hasKey(Slot::Shunt) || hasKey(Slot::Orion); }

  // transmitter: un numero qualsiasi, purche' uguale per lo stesso apparecchio.
  void onAdvertisement(uint64_t transmitter, const uint8_t* data, size_t length, uint32_t nowMs);

  Status status(Slot slot, uint32_t nowMs) const;
  // nullptr finche' non e' confermata. Puo' essere vecchia: vedi status().
  const vanlibre::PowerReading* reading(Slot slot) const { return at(slot).source.reading(); }
  // Annunci Instant Readout ricevuti dall'avvio, di chiunque siano.
  uint32_t heard() const { return heard_; }

 private:
  struct Device {
    Device() : source(kStaleMs), hasKey(false), bound(false), typeHeard(false), transmitter(0), lastMs(0), typeMs(0) {}
    InstantReadoutSource source;
    bool hasKey, bound, typeHeard;
    uint64_t transmitter;
    uint32_t lastMs;  // ultimo annuncio dal trasmettitore scelto
    uint32_t typeMs;  // ultimo annuncio di questo tipo, di chiunque
  };
  const Device& at(Slot slot) const { return devices_[static_cast<uint8_t>(slot)]; }
  bool canSwitch(const Device& device, uint32_t nowMs) const;

  KeyStorage& storage_;
  Device devices_[kSlotCount];
  uint32_t heard_;
};
const char* toString(VictronWatch::Status status);

}  // namespace victron
