#include "Vault.h"

#include <stdio.h>
#include <string.h>

namespace {
const char kHeader[] = "SCBB-DIARIO;1;";

void fileName(const WriteKeys& keys, char* out, size_t size) {
  snprintf(out, size, "/scbb/%02x%02x%02x%02x.dia", keys.id[0], keys.id[1], keys.id[2], keys.id[3]);
}
}  // namespace

Vault::Vault(CardStore& card, KeyStore& store)
    : card_(card),
      store_(store),
      state_(VaultState::NotConfigured),
      keys_(),
      name_(),
      good_(0),
      bad_(0),
      lastInFile_(0),
      nextNumber_(1),
      pending_(0),
      tailDirty_(false) {}

void Vault::begin() {
  uint8_t bytes[kWriteKeysSize];
  state_ = VaultState::KeyError;
  if (!cryptoReady()) return;
  const KeyStore::Status status = store_.load(bytes);
  if (status == KeyStore::Status::Missing) {
    state_ = VaultState::NotConfigured;
  } else if (status == KeyStore::Status::Found && loadWriteKeys(bytes, keys_)) {
    fileName(keys_, name_, sizeof(name_));
    pending_ = store_.pendingRefuel();
    refresh();
  }
}

void Vault::refresh() {
  if (name_[0] == '\0') return;  // non configurato, o chiavi illeggibili
  state_ = VaultState::NoCard;
  good_ = bad_ = lastInFile_ = 0;
  tailDirty_ = false;
  if (!card_.mount()) return;
  const uint32_t last = store_.lastNumber();
  nextNumber_ = last + 1;
  if (!card_.exists(name_)) {
    state_ = VaultState::FileMissing;
    return;
  }
  if (!scan()) return;
  if (lastInFile_ < last) {
    state_ = VaultState::FileShortened;
    return;
  }
  // Corrente mancata tra la riga e il suo numero: il file ha ragione.
  if (lastInFile_ > last) store_.saveLastNumber(lastInFile_);
  nextNumber_ = lastInFile_ + 1;
  state_ = VaultState::Recording;
}

void Vault::scanLine(const char* line, size_t length, bool tooLong) {
  uint32_t number = 0;
  if (!tooLong && verifyRecord(keys_, line, length, number)) {
    if (number > lastInFile_) {
      lastInFile_ = number;
      ++good_;
    }
  } else if (length > 0 && (length < sizeof(kHeader) - 1 || memcmp(line, kHeader, sizeof(kHeader) - 1) != 0)) {
    ++bad_;
  }
}

// Controlla le righe con il MAC, senza poterle leggere.
bool Vault::scan() {
  if (!card_.open(name_)) return false;
  char chunk[128];
  char line[kMaxRecord];
  size_t length = 0;
  bool tooLong = false;
  int count;
  while ((count = card_.read(chunk, sizeof(chunk))) > 0) {
    for (int i = 0; i < count; ++i) {
      if (chunk[i] == '\n') {
        scanLine(line, length, tooLong);
        length = 0;
        tooLong = false;
      } else if (length < sizeof(line)) {
        line[length++] = chunk[i];
      } else {
        tooLong = true;
      }
    }
  }
  card_.close();
  tailDirty_ = length > 0;
  if (tailDirty_) scanLine(line, length, tooLong);
  return count == 0;
}

bool Vault::createFile(const WriteKeys& keys) {
  char name[24];
  char header[32];
  fileName(keys, name, sizeof(name));
  snprintf(header, sizeof(header), "%s%02x%02x%02x%02x\n", kHeader, keys.id[0], keys.id[1], keys.id[2], keys.id[3]);
  return card_.append(name, header, strlen(header));
}

bool Vault::activate(const uint8_t (&entropy)[kEntropySize]) {
  WriteKeys keys;
  uint8_t bytes[kWriteKeysSize];
  if (!cryptoReady() || !card_.mount()) return false;
  writeKeysFrom(entropy, keys);
  storeWriteKeys(keys, bytes);
  // Le chiavi per ultime: finche' non ci sono, il diario non e' attivo.
  if (!createFile(keys) || !store_.saveLastNumber(0) || !store_.savePendingRefuel(0) || !store_.save(bytes)) return false;
  keys_ = keys;
  fileName(keys_, name_, sizeof(name_));
  pending_ = 0;
  refresh();
  return recording();
}

bool Vault::acceptLoss() {
  if (state_ != VaultState::FileMissing && state_ != VaultState::FileShortened) return false;
  if (state_ == VaultState::FileMissing && !createFile(keys_)) return false;
  const VaultState before = state_;
  state_ = VaultState::Recording;
  if (DiaryWriter(*this).markLoss() != 0) return true;
  if (state_ == VaultState::Recording) state_ = before;
  return false;
}

void Vault::setPendingRefuel(uint32_t number) {
  pending_ = number;
  store_.savePendingRefuel(number);
}

bool Vault::append(uint32_t number, const char* text, size_t length) {
  char line[kMaxRecord + 2];
  char record[kMaxRecord];
  if (!recording() || number != nextNumber_) return false;
  const size_t size = sealRecord(keys_, number, text, length, record);
  if (size == 0) return false;
  if (!card_.exists(name_)) {  // scheda tolta o scambiata: mai iniziare un file a meta'
    state_ = card_.mount() ? VaultState::FileMissing : VaultState::NoCard;
    return false;
  }
  size_t used = 0;
  if (tailDirty_) line[used++] = '\n';  // isola una riga spezzata
  memcpy(line + used, record, size);
  used += size;
  line[used++] = '\n';
  ++nextNumber_;  // anche se fallisce: potrebbe essere passata intera
  if (!card_.append(name_, line, used)) {
    tailDirty_ = true;
    if (!card_.mounted()) state_ = VaultState::NoCard;
    return false;
  }
  tailDirty_ = false;
  store_.saveLastNumber(number);
  return true;
}
