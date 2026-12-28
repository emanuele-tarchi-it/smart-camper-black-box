#include "VictronWatch.h"

#include "Aes128.h"

namespace victron {
namespace {

bool slotFor(uint8_t recordType, Slot& slot) {
  if (recordType == static_cast<uint8_t>(RecordType::BatteryMonitor)) {
    slot = Slot::Shunt;
  } else if (recordType == static_cast<uint8_t>(RecordType::DcDcConverter)) {
    slot = Slot::Orion;
  } else {
    return false;
  }
  return true;
}

}  // namespace

const char* slotName(Slot slot) { return slot == Slot::Shunt ? "SmartShunt" : "Orion-Tr"; }

void VictronWatch::begin() {
  for (uint8_t i = 0; i < kSlotCount; ++i) {
    uint8_t key[kKeySize];
    if (storage_.load(static_cast<Slot>(i), key)) {
      devices_[i].source.setKey(key);
      devices_[i].hasKey = true;
    }
    wipe(key, sizeof(key));
  }
}

VictronWatch::KeyResult VictronWatch::setKey(Slot slot, const char* hex) {
  uint8_t key[kKeySize];
  if (!parseKeyHex(hex, key)) return KeyResult::Invalid;
  Device& device = devices_[static_cast<uint8_t>(slot)];
  const bool saved = storage_.save(slot, key);
  if (saved) {
    device.source.setKey(key);
    device.hasKey = true;
    device.bound = false;
  }
  wipe(key, sizeof(key));
  return saved ? KeyResult::Saved : KeyResult::NotSaved;
}

bool VictronWatch::forgetKeys() {
  bool ok = true;
  for (uint8_t i = 0; i < kSlotCount; ++i) {
    ok = storage_.remove(static_cast<Slot>(i)) && ok;
    devices_[i].source.forgetKey();
    devices_[i].hasKey = devices_[i].bound = false;
  }
  return ok;
}

// Un vicino con lo stesso primo byte non deve scalzare un apparecchio gia' riconosciuto.
bool VictronWatch::canSwitch(const Device& device, uint32_t nowMs) const {
  if (!device.bound) return true;
  const uint32_t silence = nowMs - device.lastMs;
  // Valori assurdi uno dopo l'altro: non era il mio, anche se per caso era stato confermato.
  if (device.source.status(nowMs) == InstantReadoutSource::Status::SuspectKey) return true;
  return silence > (device.source.reading() != nullptr ? kReleaseMs : kCandidateMs);
}

void VictronWatch::onAdvertisement(uint64_t transmitter, const uint8_t* data, size_t length, uint32_t nowMs) {
  Advertisement a = Advertisement();
  if (parseAdvertisement(data, length, a) != Outcome::Ok) return;
  ++heard_;
  Slot slot;
  if (!slotFor(a.recordType, slot)) return;
  Device& device = devices_[static_cast<uint8_t>(slot)];
  device.typeHeard = true;
  device.typeMs = nowMs;
  if (!device.hasKey) return;

  if (!device.bound || device.transmitter != transmitter) {
    if (!device.source.keyMayMatch(a.keyCheck) || !canSwitch(device, nowMs)) return;
    device.source.forgetReadings();
    device.bound = true;
    device.transmitter = transmitter;
  }
  device.lastMs = nowMs;
  device.source.onAdvertisement(data, length, nowMs);
}

VictronWatch::Status VictronWatch::status(Slot slot, uint32_t nowMs) const {
  const Device& device = at(slot);
  if (!device.hasKey) return Status::NoKey;
  if (!device.bound) return device.typeHeard && nowMs - device.typeMs <= kReleaseMs ? Status::OtherKey : Status::NotHeard;
  switch (device.source.status(nowMs)) {
    case InstantReadoutSource::Status::NoKey: return Status::NoKey;
    case InstantReadoutSource::Status::Waiting: return Status::NotHeard;
    case InstantReadoutSource::Status::WrongKey: return Status::OtherKey;
    case InstantReadoutSource::Status::SuspectKey: return Status::CheckKey;
    case InstantReadoutSource::Status::Confirming: return nowMs - device.lastMs > kReleaseMs ? Status::NotHeard : Status::Confirming;
    case InstantReadoutSource::Status::Fresh: return Status::Fresh;
    case InstantReadoutSource::Status::Stale: return Status::Stale;
  }
  return Status::NotHeard;
}

const char* toString(VictronWatch::Status status) {
  typedef VictronWatch::Status Status;
  switch (status) {
    case Status::NoKey: return "CHIAVE ASSENTE";
    case Status::NotHeard: return "NON SENTITO";
    case Status::OtherKey: return "CHIAVE DIVERSA";
    case Status::CheckKey: return "CONTROLLA LA CHIAVE";
    case Status::Confirming: return "VERIFICA IN CORSO";
    case Status::Fresh: return "DATI AGGIORNATI";
    case Status::Stale: return "DATI VECCHI";
  }
  return "?";
}

}  // namespace victron
