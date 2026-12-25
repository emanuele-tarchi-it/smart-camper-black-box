#include "Vault.h"

#include <sodium.h>
#include <stdio.h>
#include <string.h>

namespace {
const char kHeader[] = "SCBB-DIARIO;1;";
const uint8_t kFreeTries = 5;
const uint32_t kFirstWaitMs = 30000;
const uint32_t kMaxWaitMs = 900000;

void fileName(const WriteKeys& keys, char* out, size_t size) {
  snprintf(out, size, "/scbb/%02x%02x%02x%02x.dia", keys.id[0], keys.id[1], keys.id[2], keys.id[3]);
}
}  // namespace

Vault::Vault(CardStore& card, KeyStore& store)
    : card_(card),
      store_(store),
      state_(VaultState::NotConfigured),
      record_(),
      name_(),
      secretBox_(),
      good_(0),
      bad_(0),
      lastInFile_(0),
      nextNumber_(1),
      tailDirty_(false),
      failures_(0),
      lastFailureMs_(0),
      chunk_(),
      chunkAt_(0),
      chunkSize_(0),
      line_(),
      lineLength_(0),
      lineTooLong_(false),
      lineEnded_(false) {}

void Vault::adopt(const KeyRecord& record) {
  record_ = record;
  fileName(record_.keys, name_, sizeof(name_));
}

void Vault::dropSecrets() { sodium_memzero(secretBox_, sizeof(secretBox_)); }

uint32_t Vault::missingLines() const { return lastInFile_ > good_ ? lastInFile_ - good_ : 0; }

void Vault::begin(Diary& diary) {
  uint8_t bytes[kKeyRecordSize];
  KeyRecord record;
  diary.beginBlind(1);
  if (!cryptoReady()) {
    state_ = VaultState::KeyError;
    return;
  }
  const KeyStore::Status status = store_.load(bytes);
  if (status == KeyStore::Status::Missing) {
    state_ = VaultState::NotConfigured;
    return;
  }
  if (status == KeyStore::Status::Error || !loadKeyRecord(bytes, sizeof(bytes), record)) {
    state_ = VaultState::KeyError;
    return;
  }
  adopt(record);
  failures_ = store_.failures();
  refresh(diary);
}

void Vault::refresh(Diary& diary) {
  if (state_ == VaultState::KeyError && name_[0] == '\0') return;
  if (name_[0] == '\0') return;  // non configurato
  dropSecrets();
  state_ = VaultState::NoCard;
  if (card_.mount()) {
    const uint32_t last = store_.lastNumber();
    if (!card_.exists(name_)) {
      state_ = VaultState::FileMissing;
      good_ = bad_ = lastInFile_ = 0;
      tailDirty_ = false;
      nextNumber_ = last + 1;
    } else if (scan(record_.keys, name_)) {
      nextNumber_ = (lastInFile_ > last ? lastInFile_ : last) + 1;
      if (lastInFile_ < last) {
        state_ = VaultState::FileShortened;
      } else {
        // Corrente mancata tra la riga e il suo numero: il file ha ragione.
        if (lastInFile_ > last) store_.saveLastNumber(lastInFile_);
        state_ = VaultState::Locked;
      }
    }
  }
  diary.beginBlind(nextNumber_);
}

void Vault::rewind() {
  chunkAt_ = chunkSize_ = 0;
  lineLength_ = 0;
  lineTooLong_ = lineEnded_ = false;
}

Vault::Next Vault::nextLine() {
  lineLength_ = 0;
  lineTooLong_ = lineEnded_ = false;
  for (;;) {
    if (chunkAt_ == chunkSize_) {
      const int count = card_.read(chunk_, sizeof(chunk_));
      if (count < 0) return Next::Error;
      if (count == 0) return lineLength_ > 0 || lineTooLong_ ? Next::Line : Next::End;
      chunkAt_ = 0;
      chunkSize_ = static_cast<size_t>(count);
    }
    const char c = chunk_[chunkAt_++];
    if (c == '\n') {
      lineEnded_ = true;
      return Next::Line;
    }
    if (lineLength_ < sizeof(line_)) {
      line_[lineLength_++] = c;
    } else {
      lineTooLong_ = true;
    }
  }
}

bool Vault::scan(const WriteKeys& keys, const char* name) {
  good_ = bad_ = lastInFile_ = 0;
  tailDirty_ = false;
  if (!card_.open(name)) return false;
  rewind();
  for (;;) {
    const Next next = nextLine();
    if (next == Next::Error) {
      card_.close();
      return false;
    }
    if (next == Next::End) break;
    tailDirty_ = !lineEnded_;
    uint32_t number = 0;
    if (!lineTooLong_ && verifyRecord(keys, line_, lineLength_, number)) {
      if (number > lastInFile_) {
        lastInFile_ = number;
        ++good_;
      }
    } else if (lineLength_ > 0 && (lineLength_ < sizeof(kHeader) - 1 || memcmp(line_, kHeader, sizeof(kHeader) - 1) != 0)) {
      ++bad_;
    }
  }
  card_.close();
  return true;
}

bool Vault::createFile(const WriteKeys& keys) {
  char name[24];
  char header[32];
  fileName(keys, name, sizeof(name));
  snprintf(header, sizeof(header), "%s%02x%02x%02x%02x\n", kHeader, keys.id[0], keys.id[1], keys.id[2], keys.id[3]);
  return card_.append(name, header, strlen(header));
}

bool Vault::activate(const uint8_t (&entropy)[kEntropySize], const char* pin, Diary& diary) {
  KeyRecord record;
  uint8_t bytes[kKeyRecordSize];
  if (!cryptoReady() || !card_.mount() || !protectEntropy(entropy, pin, record)) return false;
  storeKeyRecord(record, bytes);
  // Le chiavi per ultime: finche' non ci sono, il diario non e' attivo.
  if (!createFile(record.keys) || !store_.saveLastNumber(0) || !store_.saveFailures(0) || !store_.save(bytes)) return false;
  failures_ = 0;
  adopt(record);
  refresh(diary);
  return state_ == VaultState::Locked;
}

bool Vault::hasDiaryFor(const uint8_t (&entropy)[kEntropySize]) {
  WriteKeys keys;
  uint8_t secretBox[32];
  char name[24];
  deriveKeys(entropy, keys, secretBox);
  sodium_memzero(secretBox, sizeof(secretBox));
  fileName(keys, name, sizeof(name));
  return card_.mount() && card_.exists(name);
}

bool Vault::restore(const uint8_t (&entropy)[kEntropySize], const char* pin, Diary& diary) {
  KeyRecord record;
  uint8_t bytes[kKeyRecordSize];
  if (!cryptoReady() || !hasDiaryFor(entropy) || !protectEntropy(entropy, pin, record)) return false;
  // Stesso diario: il numero gia' noto resta, cosi' un file accorciato si vede.
  const bool same = name_[0] != '\0' && memcmp(record.keys.box, record_.keys.box, sizeof(record.keys.box)) == 0;
  storeKeyRecord(record, bytes);
  if (!same && !store_.saveLastNumber(0)) return false;
  if (!store_.saveFailures(0) || !store_.save(bytes)) return false;
  failures_ = 0;
  adopt(record);
  refresh(diary);
  return state_ != VaultState::NoCard;
}

uint32_t Vault::waitMs(uint32_t nowMs) const {
  if (failures_ < kFreeTries) return 0;
  const unsigned steps = failures_ - kFreeTries;
  const uint32_t wait = steps >= 5 ? kMaxWaitMs : kFirstWaitMs << steps;
  const uint32_t passed = nowMs - lastFailureMs_;  // dopo un riavvio si riparte da zero
  return passed >= wait ? 0 : wait - passed;
}

UnlockResult Vault::check(const char* pin, uint32_t nowMs, uint8_t (&entropy)[kEntropySize]) {
  if (waitMs(nowMs) > 0) return UnlockResult::Wait;
  // Il tentativo si conta prima di provare: spegnere non lo cancella.
  const uint8_t before = failures_;
  if (failures_ < UINT8_MAX) ++failures_;
  if (!store_.saveFailures(failures_)) {
    failures_ = before;
    return UnlockResult::NotNow;
  }
  const PinResult result = openEntropy(record_, pin, entropy);
  if (result == PinResult::Wrong) {
    lastFailureMs_ = nowMs;
    return UnlockResult::WrongPin;
  }
  failures_ = result == PinResult::Ok ? 0 : before;
  store_.saveFailures(failures_);
  return result == PinResult::Ok ? UnlockResult::Ok : UnlockResult::NoMemory;
}

UnlockResult Vault::unlock(const char* pin, uint32_t nowMs, Diary& diary) {
  uint8_t entropy[kEntropySize];
  if (state_ != VaultState::Locked) return UnlockResult::NotNow;
  const UnlockResult result = check(pin, nowMs, entropy);
  if (result != UnlockResult::Ok) return result;
  WriteKeys keys;
  deriveKeys(entropy, keys, secretBox_);
  sodium_memzero(entropy, sizeof(entropy));
  if (!card_.open(name_)) {
    dropSecrets();
    refresh(diary);
    return UnlockResult::NotNow;
  }
  rewind();
  good_ = bad_ = lastInFile_ = 0;
  diary.beginLoad();
  state_ = VaultState::Reading;
  return UnlockResult::Ok;
}

bool Vault::readStep(Diary& diary, size_t maxLines) {
  if (state_ != VaultState::Reading) return false;
  char text[kMaxPlain + 1];
  for (size_t i = 0; i < maxLines; ++i) {
    const Next next = nextLine();
    if (next == Next::Line) {
      uint32_t number = 0;
      const size_t length = lineTooLong_ ? 0 : openRecord(record_.keys, secretBox_, line_, lineLength_, text);
      if (length > 0 && verifyRecord(record_.keys, line_, lineLength_, number)) {
        if (number > lastInFile_) {
          lastInFile_ = number;
          ++good_;
          diary.load(text, length);
          diary.load("\n", 1);
        }
      } else if (lineLength_ > 0 &&
                 (lineLength_ < sizeof(kHeader) - 1 || memcmp(line_, kHeader, sizeof(kHeader) - 1) != 0)) {
        ++bad_;
      }
      continue;
    }
    card_.close();
    dropSecrets();
    sodium_memzero(text, sizeof(text));
    if (next == Next::Error) {
      refresh(diary);
    } else {
      diary.finishLoad();
      diary.skipTo(nextNumber_);
      state_ = VaultState::Unlocked;
    }
    return false;
  }
  sodium_memzero(text, sizeof(text));
  return true;
}

void Vault::lock(Diary& diary) {
  if (state_ == VaultState::Reading) card_.close();
  dropSecrets();
  if (state_ == VaultState::Reading || state_ == VaultState::Unlocked) state_ = VaultState::Locked;
  diary.beginBlind(nextNumber_);
}

UnlockResult Vault::acceptLoss(const char* pin, uint32_t nowMs, Diary& diary) {
  uint8_t entropy[kEntropySize];
  if (state_ != VaultState::FileMissing && state_ != VaultState::FileShortened) return UnlockResult::NotNow;
  const UnlockResult result = check(pin, nowMs, entropy);
  sodium_memzero(entropy, sizeof(entropy));
  if (result != UnlockResult::Ok) return result;
  const VaultState before = state_;
  if (state_ == VaultState::FileMissing && !createFile(record_.keys)) return UnlockResult::NotNow;
  state_ = VaultState::Locked;
  diary.beginBlind(nextNumber_);
  if (diary.markLoss() == 0) {
    if (state_ == VaultState::Locked) state_ = before;
    return UnlockResult::NotNow;
  }
  return UnlockResult::Ok;
}

bool Vault::append(const char* data, size_t length) {
  if (!recording()) return false;
  // Diary isola le righe spezzate con un "a capo": qui serve quello del file cifrato.
  if (length > 0 && data[0] == '\n') ++data, --length;
  if (length > 0 && data[length - 1] == '\n') --length;
  char line[kMaxRecord + 2];
  char record[kMaxRecord];
  // Il numero e' quello di Diary: "S1;<numero>;..."
  uint32_t number = 0;
  if (length < 4 || memcmp(data, "S1;", 3) != 0) return false;
  for (size_t i = 3; i < length && data[i] >= '0' && data[i] <= '9'; ++i) number = number * 10 + static_cast<uint32_t>(data[i] - '0');
  if (number < nextNumber_) return false;  // un numero non si riusa mai
  const size_t size = sealRecord(record_.keys, number, data, length, record);
  if (size == 0) return false;
  size_t used = 0;
  if (!card_.exists(name_)) {  // scheda tolta o scambiata: mai iniziare un file a meta'
    state_ = card_.mount() ? VaultState::FileMissing : VaultState::NoCard;
    return false;
  }
  if (tailDirty_) line[used++] = '\n';
  memcpy(line + used, record, size);
  used += size;
  line[used++] = '\n';
  nextNumber_ = number + 1;
  if (!card_.append(name_, line, used)) {
    tailDirty_ = true;
    if (!card_.mounted()) state_ = VaultState::NoCard;
    return false;
  }
  tailDirty_ = false;
  store_.saveLastNumber(number);
  return true;
}
