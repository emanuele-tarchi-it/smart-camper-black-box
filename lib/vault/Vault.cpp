#include "Vault.h"

#include <stdio.h>
#include <string.h>

namespace {
const char kHeader[] = "SCBB-DIARIO;1;";

const size_t kHeaderSize = 32;

size_t headerLine(const WriteKeys& keys, char (&out)[kHeaderSize]) {
  snprintf(out, sizeof(out), "%s%02x%02x%02x%02x\n", kHeader, keys.id[0], keys.id[1], keys.id[2], keys.id[3]);
  return strlen(out);
}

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
      tailDirty_(false),
      activations_(0),
      failed_(ActivationStep::None),
      report_(nullptr) {}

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
  char header[kHeaderSize];
  fileName(keys, name, sizeof(name));
  const size_t length = headerLine(keys, header);
  return card_.append(name, header, length);
}

// Il file appena creato deve contenere la sua prima riga, e nient'altro.
bool Vault::checkNewFile(const WriteKeys& keys) {
  char name[24];
  char header[kHeaderSize];
  char found[kHeaderSize + 1];
  fileName(keys, name, sizeof(name));
  const size_t length = headerLine(keys, header);
  if (!card_.open(name)) return false;
  size_t used = 0;
  int count = 0;
  while (used < sizeof(found) && (count = card_.read(found + used, sizeof(found) - used)) > 0) {
    used += static_cast<size_t>(count);
  }
  card_.close();
  return count == 0 && used == length && memcmp(found, header, length) == 0;
}

bool Vault::step(ActivationStep step, bool ok) {
  if (report_ != nullptr) report_(step, ok);
  if (!ok) failed_ = step;
  return ok;
}

// Le chiavi per ultime: finche' non ci sono, il diario nuovo non e' attivo.
bool Vault::storeNewDiary(const WriteKeys& keys) {
  uint8_t bytes[kWriteKeysSize];
  const uint32_t oldNumber = store_.lastNumber();
  const uint32_t oldPending = store_.pendingRefuel();
  storeWriteKeys(keys, bytes);
  if (step(ActivationStep::LastNumber, store_.saveLastNumber(0)) &&
      step(ActivationStep::PendingRefuel, store_.savePendingRefuel(0)) &&
      step(ActivationStep::Keys, store_.save(bytes))) {
    return true;
  }
  if (name_[0] != '\0') {  // c'era gia' un diario: resta quello
    storeWriteKeys(keys_, bytes);
    store_.save(bytes);
    store_.saveLastNumber(oldNumber);
    store_.savePendingRefuel(oldPending);
  }
  return false;
}

bool Vault::activate(const uint8_t (&entropy)[kEntropySize]) {
  WriteKeys keys;
  char name[24];
  failed_ = ActivationStep::None;
  if (!step(ActivationStep::Crypto, cryptoReady()) || !step(ActivationStep::Mount, card_.mount())) return false;
  writeKeysFrom(entropy, keys);
  fileName(keys, name, sizeof(name));
  // Un file con questo nome non e' nostro: non si tocca e non si toglie.
  if (card_.exists(name)) return step(ActivationStep::Create, false);
  if (!step(ActivationStep::Create, createFile(keys)) || !step(ActivationStep::ReadBack, checkNewFile(keys)) ||
      !storeNewDiary(keys)) {
    // Contiene solo la prima riga: nessun evento va perso.
    if (!card_.mounted()) card_.mount();
    const bool removed = card_.mounted() && (!card_.exists(name) || card_.remove(name));
    if (report_ != nullptr) report_(ActivationStep::Cleanup, removed);
    return false;
  }
  // Da qui il diario e' attivo: nessun passaggio puo' piu' fallire, altrimenti si
  // direbbe che il codice non vale mentre le chiavi sono salvate.
  ++activations_;
  keys_ = keys;
  memcpy(name_, name, sizeof(name_));
  pending_ = good_ = bad_ = lastInFile_ = 0;
  nextNumber_ = 1;
  tailDirty_ = false;
  state_ = VaultState::Recording;
  return true;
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
