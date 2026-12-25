// Cifratura del diario. Posizioni SINTETICHE in mezzo all'oceano, codici e PIN di
// prova: nessuna chiave usata davvero.
#include <sodium.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include <map>
#include <string>
#include <vector>

#include "TripRecorder.h"
#include "Vault.h"
#include "VaultMenu.h"

void setUp() {}
void tearDown() {}

class FakeCard : public CardStore {
 public:
  FakeCard() : present(true), failAfter(-1), readError(false), mounted_(false), at_(0) {}
  bool mount() override { return mounted_ = present; }
  bool mounted() const override { return mounted_; }
  bool exists(const char* name) override { return mounted_ && present && files.count(name) > 0; }
  bool append(const char* name, const char* data, size_t length) override {
    if (!present) mounted_ = false;
    if (!mounted_) return false;
    const size_t kept = failAfter < 0 || static_cast<size_t>(failAfter) > length ? length : static_cast<size_t>(failAfter);
    files[name].append(data, kept);
    return failAfter < 0;
  }
  bool open(const char* name) override {
    if (!exists(name)) return false;
    open_ = name;
    at_ = 0;
    return true;
  }
  int read(char* data, size_t size) override {
    if (readError || !present) return -1;
    const std::string& file = files[open_];
    const size_t count = file.size() - at_ < size ? file.size() - at_ : size;
    memcpy(data, file.data() + at_, count);
    at_ += count;
    return static_cast<int>(count);
  }
  void close() override {}
  std::string& only() {
    TEST_ASSERT_EQUAL_UINT32(1, files.size());
    return files.begin()->second;
  }
  std::map<std::string, std::string> files;
  bool present;
  int failAfter;
  bool readError;

 private:
  bool mounted_;
  std::string open_;
  size_t at_;
};

class FakeStore : public KeyStore {
 public:
  FakeStore() : broken(false), number(0), wrong(0) {}
  Status load(uint8_t (&bytes)[kKeyRecordSize]) override {
    if (broken) return Status::Error;
    if (record.empty()) return Status::Missing;
    memcpy(bytes, record.data(), sizeof(bytes));
    return Status::Found;
  }
  bool save(const uint8_t (&bytes)[kKeyRecordSize]) override {
    record.assign(reinterpret_cast<const char*>(bytes), sizeof(bytes));
    return !broken;
  }
  uint32_t lastNumber() override { return number; }
  bool saveLastNumber(uint32_t n) override {
    number = n;
    return !broken;
  }
  uint8_t failures() override { return wrong; }
  bool saveFailures(uint8_t count) override {
    wrong = count;
    return !broken;
  }
  std::string record;
  bool broken;
  uint32_t number;
  uint8_t wrong;
};

// Un M5Stack acceso. Scheda e memoria interna sopravvivono al riavvio, il resto no.
struct Device {
  Vault vault;
  Diary diary;
  Device(FakeCard& card, FakeStore& store) : vault(card, store), diary(vault) { vault.begin(diary); }
  UnlockResult unlock(const char* pin, uint32_t now = 1) {
    const UnlockResult result = vault.unlock(pin, now, diary);
    while (vault.readStep(diary, 1)) {
    }
    return result;
  }
};

static const uint8_t kEntropy[kEntropySize] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
static const char kPin[] = "739204";
static const Moment kHere = {1800000000u, true, {5000000, -12500000}, 287654000u};
static const RefuelDetails kFull = {4550, 8190, 287654, 1};

static bool state(const Device& d, VaultState expected) { return d.vault.state() == expected; }

// --- Prima della scelta ------------------------------------------------------------------
void test_nothing_is_written_before_the_choice() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  TEST_ASSERT_TRUE(state(d, VaultState::NotConfigured));
  TEST_ASSERT_FALSE(d.vault.recording());
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.addRefuel(kHere));
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.depart(kHere, 0));
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.addStop(kHere));
  d.vault.refresh(d.diary);
  TEST_ASSERT_EQUAL_UINT32(0, card.files.size());
  TEST_ASSERT_TRUE(store.record.empty());
}

void test_activation_needs_a_card() {
  FakeCard card;
  FakeStore store;
  card.present = false;
  Device d(card, store);
  TEST_ASSERT_FALSE(d.vault.activate(kEntropy, kPin, d.diary));
  TEST_ASSERT_TRUE(state(d, VaultState::NotConfigured));
  TEST_ASSERT_TRUE(store.record.empty());
}

// --- Nulla in chiaro ----------------------------------------------------------------------
static bool contains(const std::string& where, const void* what, size_t size) {
  return where.find(std::string(static_cast<const char*>(what), size)) != std::string::npos;
}

void test_no_sensitive_data_in_clear() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  TEST_ASSERT_TRUE(d.vault.activate(kEntropy, kPin, d.diary));
  const uint32_t trip = d.diary.depart(kHere, 0);
  TEST_ASSERT_NOT_EQUAL(0, trip);
  TEST_ASSERT_NOT_EQUAL(0, d.diary.addStop(kHere));
  TEST_ASSERT_NOT_EQUAL(0, d.diary.addRefuel(kHere));
  TEST_ASSERT_NOT_EQUAL(0, d.diary.addNote(trip, "campeggio"));
  std::string everything = card.only();
  // Anche dopo aver tolto il base64.
  size_t start = 0;
  while (start < card.only().size()) {
    const size_t end = card.only().find('\n', start);
    const std::string line = card.only().substr(start, end - start);
    start = end + 1;
    const size_t a = line.find(';', 3), b = line.find(';', a + 1);
    if (line[0] != 'E') continue;
    uint8_t raw[600];
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(0, sodium_base642bin(raw, sizeof(raw), line.data() + a + 1, b - a - 1, nullptr, &size, nullptr,
                                               sodium_base64_VARIANT_URLSAFE_NO_PADDING));
    everything.append(reinterpret_cast<char*>(raw), size);
  }
  const char* secrets[] = {"1800000000", "5000000", "12500000", "287654", "S1;", ";RF", ";ST", ";DP", "campeggio", "739204"};
  for (const char* secret : secrets) TEST_ASSERT_TRUE_MESSAGE(!contains(everything, secret, strlen(secret)), secret);
  // Ne' chiavi o codice, sulla scheda o in chiaro nella memoria interna.
  WriteKeys keys;
  uint8_t secretBox[32];
  deriveKeys(kEntropy, keys, secretBox);
  TEST_ASSERT_FALSE(contains(everything, kEntropy, sizeof(kEntropy)));
  TEST_ASSERT_FALSE(contains(everything, secretBox, 32));
  TEST_ASSERT_FALSE(contains(everything, keys.box, 32));
  TEST_ASSERT_FALSE(contains(everything, keys.mac, 32));
  TEST_ASSERT_FALSE(contains(store.record, kEntropy, sizeof(kEntropy)));
  TEST_ASSERT_FALSE(contains(store.record, secretBox, 32));
  TEST_ASSERT_FALSE(contains(store.record, kPin, 6));
}

void test_lines_do_not_reveal_the_kind_of_event() {
  WriteKeys keys;
  uint8_t secretBox[32];
  char a[kMaxRecord], b[kMaxRecord];
  deriveKeys(kEntropy, keys, secretBox);
  const size_t size = sealRecord(keys, 7, "x", 1, a);
  TEST_ASSERT_EQUAL_UINT32(size, sealRecord(keys, 7, std::string(100, 'y').c_str(), 100, b));
  // Lo stesso testo cifrato due volte non e' riconoscibile.
  TEST_ASSERT_EQUAL_UINT32(size, sealRecord(keys, 7, "x", 1, b));
  TEST_ASSERT_NOT_EQUAL(0, strcmp(a, b));
  // Il testo piu' lungo ammesso ci sta; uno piu' lungo viene rifiutato.
  char text[kMaxPlain + 1];
  const std::string longest(kMaxPlain, 'z');
  const size_t full = sealRecord(keys, UINT32_MAX - 1, longest.data(), longest.size(), a);
  TEST_ASSERT_NOT_EQUAL(0, full);
  TEST_ASSERT_EQUAL_UINT32(kMaxPlain, openRecord(keys, secretBox, a, full, text));
  TEST_ASSERT_EQUAL_STRING(longest.c_str(), text);
  TEST_ASSERT_EQUAL_UINT32(0, sealRecord(keys, 1, longest.data(), kMaxPlain + 1, a));
}

// --- Riavvio, PIN, lettura ------------------------------------------------------------------
void test_records_while_locked_and_reads_with_the_pin() {
  FakeCard card;
  FakeStore store;
  uint32_t refuel;
  {
    Device d(card, store);
    TEST_ASSERT_TRUE(d.vault.activate(kEntropy, kPin, d.diary));
    TEST_ASSERT_TRUE(state(d, VaultState::Locked));
    refuel = d.diary.addRefuel(kHere);
    TEST_ASSERT_EQUAL_UINT32(1, refuel);
    TEST_ASSERT_EQUAL_UINT32(0, d.diary.refuelCount());  // bloccato: in memoria non resta nulla
  }
  Device d(card, store);  // riavvio: registra subito, senza PIN
  TEST_ASSERT_TRUE(d.vault.recording());
  TEST_ASSERT_EQUAL_UINT32(2, d.diary.addRefuel(kHere));
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.completeRefuel(refuel, kFull));  // per completare serve il PIN
  TEST_ASSERT_TRUE(d.unlock(kPin) == UnlockResult::Ok);
  TEST_ASSERT_TRUE(state(d, VaultState::Unlocked));
  TEST_ASSERT_EQUAL_UINT32(2, d.diary.pendingCount());
  TEST_ASSERT_EQUAL_INT32(-12500000, d.diary.findRefuel(refuel)->moment.position.lonE7);
  TEST_ASSERT_EQUAL_UINT32(3, d.diary.completeRefuel(refuel, kFull));
  TEST_ASSERT_EQUAL_UINT32(1, d.diary.pendingCount());
  d.vault.lock(d.diary);
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.pendingCount());
  TEST_ASSERT_EQUAL_UINT32(4, d.diary.addStop(kHere));  // la numerazione continua
  TEST_ASSERT_TRUE(d.unlock(kPin) == UnlockResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(1, d.diary.pendingCount());
  TEST_ASSERT_EQUAL_UINT32(1, d.diary.stopCount());
  TEST_ASSERT_EQUAL_UINT32(0, d.vault.badLines() + d.vault.missingLines());
}

void test_wrong_pin_reveals_nothing_and_slows_down() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy, kPin, d.diary);
  d.diary.addRefuel(kHere);
  for (int i = 0; i < 5; ++i) {
    TEST_ASSERT_EQUAL_UINT32(0, d.vault.waitMs(1000));
    TEST_ASSERT_TRUE(d.unlock("739205", 1000) == UnlockResult::WrongPin);
    TEST_ASSERT_TRUE(state(d, VaultState::Locked));
    TEST_ASSERT_EQUAL_UINT32(0, d.diary.refuelCount());
  }
  TEST_ASSERT_TRUE(d.unlock(kPin, 1000) == UnlockResult::Wait);  // anche con quello giusto
  TEST_ASSERT_EQUAL_UINT32(2, d.diary.addRefuel(kHere));         // ma si registra sempre
  Device again(card, store);  // spegnere non azzera i tentativi
  TEST_ASSERT_TRUE(again.unlock(kPin, 1000) == UnlockResult::Wait);
  TEST_ASSERT_TRUE(again.unlock("739205", 31000) == UnlockResult::WrongPin);
  TEST_ASSERT_UINT32_WITHIN(1, 60000, again.vault.waitMs(31000));  // l'attesa raddoppia
  TEST_ASSERT_TRUE(again.unlock(kPin, 100000) == UnlockResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(2, again.diary.pendingCount());
  TEST_ASSERT_EQUAL_UINT8(0, store.wrong);
}

void test_pin_needs_the_secret_inside_the_device() {
  KeyRecord record;
  uint8_t entropy[kEntropySize];
  TEST_ASSERT_TRUE(protectEntropy(kEntropy, kPin, record));
  TEST_ASSERT_TRUE(openEntropy(record, kPin, entropy) == PinResult::Ok);
  TEST_ASSERT_EQUAL_MEMORY(kEntropy, entropy, sizeof(entropy));
  record.deviceSecret[0] ^= 1;
  TEST_ASSERT_TRUE(openEntropy(record, kPin, entropy) == PinResult::Wrong);
  record.deviceSecret[0] ^= 1;
  record.memLimit = 1;  // memoria non utilizzabile: errore, non un calcolo piu' debole
  TEST_ASSERT_TRUE(openEntropy(record, kPin, entropy) == PinResult::NoMemory);
}

// --- File rovinati o manomessi ----------------------------------------------------------------
void test_every_changed_byte_is_noticed() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy, kPin, d.diary);
  for (int i = 0; i < 3; ++i) d.diary.addRefuel(kHere);
  const std::string file = card.only();
  const size_t header = file.find('\n') + 1;
  for (size_t i = header; i < file.size(); ++i) {
    std::string& changed = card.only();
    changed = file;
    changed[i] = static_cast<char>(changed[i] ^ 0x01);
    store.number = 3;
    Device e(card, store);
    TEST_ASSERT_TRUE(e.vault.badLines() >= 1);
    TEST_ASSERT_TRUE(e.vault.goodLines() >= 1);  // "a capo" rovinato: due righe fuse
    TEST_ASSERT_TRUE(e.vault.goodLines() < 3);
  }
}

void test_foreign_swapped_and_copied_lines() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy, kPin, d.diary);
  d.diary.addRefuel(kHere);
  d.diary.addRefuel(kHere);
  std::string& file = card.only();
  const std::string good = file;
  const size_t first = file.find('\n') + 1, second = file.find('\n', first) + 1;
  // Una riga scritta da chi ha un'altra chiave.
  WriteKeys keys;
  uint8_t secretBox[32], other[kEntropySize] = {9};
  char line[kMaxRecord];
  deriveKeys(other, keys, secretBox);
  file += std::string(line, sealRecord(keys, 3, "S1;3;0;RF", 9, line)) + "\n";
  // Una riga copiata cambiandole numero, e una ripetuta uguale.
  std::string renumbered = good.substr(second);
  renumbered[3] = '4';
  file += renumbered + good.substr(first, second - first) + "S1;5;0;RF;*00000000\n";
  Device e(card, store);
  TEST_ASSERT_TRUE(e.unlock(kPin) == UnlockResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(2, e.vault.goodLines());
  TEST_ASSERT_EQUAL_UINT32(3, e.vault.badLines());
  TEST_ASSERT_EQUAL_UINT32(2, e.diary.refuelCount());
}

void test_power_loss_at_every_byte_of_a_write() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy, kPin, d.diary);
  d.diary.addRefuel(kHere);
  const std::string before = card.only();
  d.diary.addRefuel(kHere);
  const std::string after = card.only();
  for (size_t cut = before.size(); cut <= after.size(); ++cut) {
    card.only() = after.substr(0, cut);
    store.number = 1;  // la corrente manca prima di annotare il numero
    Device e(card, store);
    TEST_ASSERT_TRUE(e.vault.recording());
    const uint32_t id = e.diary.addRefuel(kHere);
    TEST_ASSERT_NOT_EQUAL(0, id);
    TEST_ASSERT_TRUE(e.unlock(kPin) == UnlockResult::Ok);
    TEST_ASSERT_TRUE(e.diary.findRefuel(1) != nullptr);
    TEST_ASSERT_TRUE(e.diary.findRefuel(id) != nullptr);
    TEST_ASSERT_TRUE(e.vault.badLines() <= 1);
  }
}

void test_shortened_file_suspends_until_the_owner_decides() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy, kPin, d.diary);
  d.diary.addRefuel(kHere);
  const std::string old = card.only();
  d.diary.addRefuel(kHere);
  d.diary.addRefuel(kHere);
  card.only() = old;  // una copia vecchia rimessa al suo posto
  Device e(card, store);
  TEST_ASSERT_TRUE(state(e, VaultState::FileShortened));
  TEST_ASSERT_EQUAL_UINT32(0, e.diary.addRefuel(kHere));
  TEST_ASSERT_TRUE(card.only() == old);
  TEST_ASSERT_TRUE(e.vault.acceptLoss("111112", 1, e.diary) == UnlockResult::WrongPin);
  TEST_ASSERT_TRUE(state(e, VaultState::FileShortened));
  TEST_ASSERT_TRUE(e.vault.acceptLoss(kPin, 1, e.diary) == UnlockResult::Ok);
  TEST_ASSERT_TRUE(state(e, VaultState::Locked));
  TEST_ASSERT_EQUAL_UINT32(5, e.diary.addRefuel(kHere));  // 2 e 3 non si riusano, 4 segna la perdita
  Device f(card, store);
  TEST_ASSERT_TRUE(f.unlock(kPin) == UnlockResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(2, f.diary.pendingCount());
  TEST_ASSERT_EQUAL_UINT32(2, f.vault.missingLines());
}

void test_line_removed_from_the_middle_is_counted() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy, kPin, d.diary);
  for (int i = 0; i < 3; ++i) d.diary.addRefuel(kHere);
  std::string& file = card.only();
  const size_t first = file.find('\n') + 1;
  const size_t second = file.find('\n', first) + 1;
  file.erase(second, file.find('\n', second) + 1 - second);
  Device e(card, store);
  TEST_ASSERT_TRUE(e.unlock(kPin) == UnlockResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(1, e.vault.missingLines());
  TEST_ASSERT_EQUAL_UINT32(0, e.vault.badLines());
}

// --- microSD e chiavi non disponibili ------------------------------------------------------------
void test_card_missing_removed_and_swapped() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy, kPin, d.diary);
  d.diary.addRefuel(kHere);
  card.present = false;  // tolta mentre registra
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.addRefuel(kHere));
  TEST_ASSERT_TRUE(state(d, VaultState::NoCard));
  TEST_ASSERT_FALSE(d.vault.recording());
  {
    Device off(card, store);  // assente all'avvio
    TEST_ASSERT_TRUE(state(off, VaultState::NoCard));
  }
  card.present = true;
  d.vault.refresh(d.diary);
  TEST_ASSERT_TRUE(d.vault.recording());
  TEST_ASSERT_NOT_EQUAL(0, d.diary.addRefuel(kHere));

  FakeCard blank;  // un'altra scheda, vuota
  Device swapped(blank, store);
  TEST_ASSERT_TRUE(state(swapped, VaultState::FileMissing));
  TEST_ASSERT_EQUAL_UINT32(0, swapped.diary.addRefuel(kHere));
  TEST_ASSERT_EQUAL_UINT32(0, blank.files.size());
  TEST_ASSERT_TRUE(swapped.vault.acceptLoss(kPin, 1, swapped.diary) == UnlockResult::Ok);
  TEST_ASSERT_NOT_EQUAL(0, swapped.diary.addRefuel(kHere));

  card.files.clear();  // file sparito a scheda inserita: non se ne inizia uno a meta'
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.addRefuel(kHere));
  TEST_ASSERT_TRUE(state(d, VaultState::FileMissing));
  TEST_ASSERT_EQUAL_UINT32(0, card.files.size());
}

void test_unreadable_keys_or_card_stop_recording() {
  FakeCard card;
  FakeStore store;
  {
    Device d(card, store);
    d.vault.activate(kEntropy, kPin, d.diary);
    d.diary.addRefuel(kHere);
  }
  const std::string file = card.only();
  store.record[40] = static_cast<char>(store.record[40] ^ 1);
  Device damaged(card, store);
  TEST_ASSERT_TRUE(state(damaged, VaultState::KeyError));
  TEST_ASSERT_EQUAL_UINT32(0, damaged.diary.addRefuel(kHere));
  store.record[40] = static_cast<char>(store.record[40] ^ 1);
  store.broken = true;
  Device broken(card, store);
  TEST_ASSERT_TRUE(state(broken, VaultState::KeyError));
  store.broken = false;
  card.readError = true;
  Device unreadable(card, store);
  TEST_ASSERT_TRUE(state(unreadable, VaultState::NoCard));
  TEST_ASSERT_EQUAL_UINT32(0, unreadable.diary.addRefuel(kHere));
  TEST_ASSERT_TRUE(card.only() == file);
}

void test_card_fails_while_reading() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy, kPin, d.diary);
  for (int i = 0; i < 5; ++i) d.diary.addRefuel(kHere);
  TEST_ASSERT_TRUE(d.vault.unlock(kPin, 1, d.diary) == UnlockResult::Ok);
  TEST_ASSERT_TRUE(d.vault.readStep(d.diary, 2));
  card.present = false;
  while (d.vault.readStep(d.diary, 1)) {
  }
  TEST_ASSERT_TRUE(state(d, VaultState::NoCard));
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.refuelCount());  // niente diario letto a meta'
}

// --- Codice di recupero ------------------------------------------------------------------------------
void test_words_match_the_public_standard() {
  // Vettori BIP-39: 128 bit a zero e a uno, con le posizioni note delle parole.
  uint16_t words[kWordCount];
  uint8_t zero[kEntropySize] = {}, ones[kEntropySize], back[kEntropySize];
  memset(ones, 0xFF, sizeof(ones));
  wordsFromEntropy(zero, words);
  for (size_t i = 0; i < 11; ++i) TEST_ASSERT_EQUAL_UINT16(0, words[i]);
  TEST_ASSERT_EQUAL_UINT16(3, words[11]);  // "about" nell'elenco inglese
  wordsFromEntropy(ones, words);
  for (size_t i = 0; i < 11; ++i) TEST_ASSERT_EQUAL_UINT16(2047, words[i]);
  TEST_ASSERT_EQUAL_UINT16(2037, words[11]);  // "wrong"
  TEST_ASSERT_TRUE(entropyFromWords(words, back));
  TEST_ASSERT_EQUAL_MEMORY(ones, back, sizeof(back));
  words[3] = 5;
  TEST_ASSERT_FALSE(entropyFromWords(words, back));
}

void test_word_list_is_usable() {
  for (size_t i = 0; i < 2048; ++i) {
    TEST_ASSERT_TRUE(strlen(kRecoveryWords[i]) <= kMaxWordLength);
    if (i > 0) TEST_ASSERT_TRUE(strncmp(kRecoveryWords[i - 1], kRecoveryWords[i], 4) < 0);
  }
}

void test_qr_text_is_the_words() {
  uint16_t words[kWordCount];
  char text[kQrTextSize];
  wordsFromEntropy(kEntropy, words);
  recoveryText(words, text, sizeof(text));
  std::string expected = "SCBB";
  for (uint16_t w : words) expected += std::string(" ") + kRecoveryWords[w];
  TEST_ASSERT_EQUAL_STRING(expected.c_str(), text);
}

void test_recovery_on_a_new_device() {
  FakeCard card;
  FakeStore old;
  {
    Device d(card, old);
    d.vault.activate(kEntropy, kPin, d.diary);
    d.diary.addRefuel(kHere);
  }
  FakeStore fresh;  // M5Stack nuovo, stessa microSD
  Device d(card, fresh);
  TEST_ASSERT_TRUE(state(d, VaultState::NotConfigured));
  uint8_t other[kEntropySize] = {7};
  TEST_ASSERT_FALSE(d.vault.restore(other, "482913", d.diary));
  TEST_ASSERT_TRUE(fresh.record.empty());
  TEST_ASSERT_TRUE(d.vault.restore(kEntropy, "482913", d.diary));
  TEST_ASSERT_EQUAL_UINT32(2, d.diary.addRefuel(kHere));
  TEST_ASSERT_TRUE(d.unlock(kPin) == UnlockResult::WrongPin);  // vale solo il PIN nuovo
  TEST_ASSERT_TRUE(d.unlock("482913") == UnlockResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(2, d.diary.pendingCount());
}

// --- Viaggi annotati senza leggere ---------------------------------------------------------------------
void test_trip_across_a_reboot_while_locked() {
  FakeCard card;
  FakeStore store;
  Moment now = kHere;
  const auto drive = [&now](TripRecorder& recorder, uint32_t& ms, uint32_t seconds, int32_t speed) {
    for (uint32_t i = 0; i < seconds; ++i, ms += 1000, ++now.utcSeconds) recorder.update(ms, true, speed, now);
  };
  for (int leg = 0; leg < 3; ++leg) {
    Device d(card, store);
    if (leg == 0) d.vault.activate(kEntropy, kPin, d.diary);
    TripRecorder recorder(d.diary);
    uint32_t ms = 1;
    drive(recorder, ms, 1800, 20000);
    drive(recorder, ms, 400, 0);
    TEST_ASSERT_EQUAL_UINT32(0, recorder.lostEvents());
    now.utcSeconds += leg == 0 ? 600 : 10 * 3600;  // spento: prima poco, poi una notte
  }
  Device d(card, store);
  TEST_ASSERT_TRUE(d.unlock(kPin) == UnlockResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(3, d.diary.stopCount());
  TEST_ASSERT_UINT32_WITHIN(1, 17, d.diary.stop(0).minutes);
  TEST_ASSERT_UINT32_WITHIN(1, 607, d.diary.stop(1).minutes);
  TEST_ASSERT_TRUE(d.diary.trip().open);
  TEST_ASSERT_EQUAL_UINT32(5, d.diary.trip().id);  // il secondo viaggio inizia dopo la notte
}

// --- Con i tre pulsanti ----------------------------------------------------------------------------------
struct Panel {
  Device& d;
  VaultMenu menu;
  explicit Panel(Device& device) : d(device), menu(device.vault, device.diary) {}
  MenuView view() {
    MenuView v;
    menu.view(v, 1);
    return v;
  }
  void b(uint32_t now = 1) { menu.pressB(kHere, now); }
  void pick(const std::string& label) {  // scorre fino alla voce e conferma
    for (int i = 0; i < 40; ++i) {
      const MenuView v = view();
      if (v.selected < v.lineCount && label == v.lines[v.selected]) {
        b();
        return;
      }
      menu.pressC();
    }
    TEST_FAIL_MESSAGE(label.c_str());
  }
  void pin(const char* digits) {
    for (size_t i = 0; i < kPinDigits; ++i) {
      for (char c = '0'; c < digits[i]; ++c) menu.pressA();
      menu.pressC();
    }
    b();
  }
  void title(const char* expected) { TEST_ASSERT_EQUAL_STRING(expected, view().title); }
  std::vector<std::string> untilCode() {  // dall'inizio fino al codice mostrato
    menu.start(1);
    pick("Attiva il diario cifrato");
    for (int i = 0; i < 4; ++i) menu.pressC();
    title("ATTIVARE IL DIARIO?");
    pick("Si', attiva il diario");
    pin(kPin);
    title("Ripeti il PIN");
    pin(kPin);
    title("CODICE DI RECUPERO");
    TEST_ASSERT_TRUE(menu.special() == VaultMenu::Special::None);
    menu.pressC();
    TEST_ASSERT_TRUE(menu.special() == VaultMenu::Special::Qr);
    std::vector<std::string> words;
    std::string text = std::string(menu.qrText()).substr(5) + " ";
    for (size_t at = 0; at < text.size(); at = text.find(' ', at) + 1) words.push_back(text.substr(at, text.find(' ', at) - at));
    TEST_ASSERT_EQUAL_UINT32(kWordCount, words.size());
    return words;
  }
  size_t asked() { return static_cast<size_t>(atoi(view().title + strlen("QUAL E' LA PAROLA "))) - 1; }
};

void test_buttons_activate_only_after_checking_the_code() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  Panel p(d);
  const std::vector<std::string> words = p.untilCode();
  p.menu.pressA();
  TEST_ASSERT_TRUE(p.menu.special() == VaultMenu::Special::Words);
  for (size_t i = 0; i < kWordCount; ++i) TEST_ASSERT_EQUAL_STRING(words[i].c_str(), p.menu.word(i));
  p.menu.pressC();
  p.pick("Fammi rivedere il codice");
  TEST_ASSERT_TRUE(p.menu.special() == VaultMenu::Special::Qr);
  p.menu.pressC();
  p.pick("Si', verifica");
  for (int i = 0; i < 3; ++i) {
    TEST_ASSERT_EQUAL_UINT32(0, card.files.size());  // ancora nulla
    TEST_ASSERT_TRUE(store.record.empty());
    TEST_ASSERT_EQUAL_STRING("", p.menu.qrText());
    p.pick(words[p.asked()]);
  }
  p.title("DIARIO ATTIVO");
  TEST_ASSERT_TRUE(state(d, VaultState::Locked));
  p.b();
  TEST_ASSERT_FALSE(p.menu.open());
  // Sblocco con lo stesso PIN.
  p.menu.start(1);
  p.pick("Rifornimento adesso");
  p.title("RIFORNIMENTO SALVATO");
  p.menu.start(1);
  p.pick("Sblocca con il PIN");
  p.pin(kPin);
  while (d.vault.readStep(d.diary, 5)) {
  }
  TEST_ASSERT_EQUAL_UINT32(1, d.diary.pendingCount());
}

void test_buttons_refuse_and_abandon() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  Panel p(d);
  p.menu.start(1);
  p.pick("Attiva il diario cifrato");
  for (int i = 0; i < 4; ++i) p.menu.pressC();
  p.b();  // la voce gia' evidenziata e' "No"
  TEST_ASSERT_FALSE(p.menu.open());
  // PIN banale, PIN diverso.
  for (int attempt = 0; attempt < 3; ++attempt) {
    p.menu.start(1);
    p.pick("Attiva il diario cifrato");
    for (int i = 0; i < 4; ++i) p.menu.pressC();
    p.pick("Si', attiva il diario");
    p.pin(attempt == 0 ? "000000" : attempt == 1 ? "345678" : kPin);
    if (attempt == 2) p.pin("739205");
    p.title(attempt == 2 ? "I PIN SONO DIVERSI" : "PIN TROPPO SEMPLICE");
    p.b();
  }
  // Verifica sbagliata: quel codice non vale piu'.
  const std::vector<std::string> words = p.untilCode();
  p.menu.pressC();
  p.pick("Si', verifica");
  if (words[p.asked()] == p.view().lines[0]) p.menu.pressC();
  p.b();
  p.title("PAROLA SBAGLIATA");
  p.b();
  // Abbandono a meta', come quando scade il tempo o il camper si muove.
  TEST_ASSERT_TRUE(p.untilCode() != words);
  p.menu.close();
  TEST_ASSERT_EQUAL_STRING("", p.menu.qrText());
  TEST_ASSERT_EQUAL_UINT32(0, card.files.size());
  TEST_ASSERT_TRUE(store.record.empty());
  TEST_ASSERT_TRUE(state(d, VaultState::NotConfigured));
}

static void enterWord(Panel& p, const std::string& word) {
  std::string prefix;
  for (;;) {
    const MenuView v = p.view();
    if (v.lines[0][0] == '\0') TEST_FAIL();
    if (strstr(v.lines[0], "...") == nullptr) break;
    prefix += word[prefix.size()];
    p.pick(prefix + "...");
  }
  p.pick(word);
}

void test_buttons_recover_with_the_words() {
  FakeCard card;
  FakeStore old;
  {
    Device d(card, old);
    d.vault.activate(kEntropy, kPin, d.diary);
    d.diary.addRefuel(kHere);
  }
  FakeStore fresh;
  Device d(card, fresh);
  Panel p(d);
  uint16_t words[kWordCount];
  wordsFromEntropy(kEntropy, words);
  p.menu.start(1);
  p.pick("Ho un codice di recupero");
  for (size_t i = 0; i < kWordCount; ++i) enterWord(p, i == 4 ? "zuppa" : kRecoveryWords[words[i]]);
  p.pick("Continua");
  TEST_ASSERT_EQUAL_STRING("Una parola non torna", p.view().hint);
  p.pick("5. zuppa");
  p.title("PAROLA 5 DI 12");
  enterWord(p, kRecoveryWords[words[4]]);
  p.pick("Continua");
  p.pin("482913");
  p.pin("482913");
  p.title("DIARIO RECUPERATO");
  TEST_ASSERT_TRUE(d.unlock("482913") == UnlockResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(1, d.diary.pendingCount());
}

void test_buttons_explain_a_missing_card() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy, kPin, d.diary);
  card.present = false;
  d.diary.addRefuel(kHere);
  Panel p(d);
  p.menu.start(1);
  p.title("SENZA microSD");
  card.present = true;
  p.menu.start(1);  // riaprendo il menu si ritenta
  p.title("DIARIO BLOCCATO");
}

int main() {
  if (!cryptoReady()) return 1;
  UNITY_BEGIN();
  RUN_TEST(test_nothing_is_written_before_the_choice);
  RUN_TEST(test_activation_needs_a_card);
  RUN_TEST(test_no_sensitive_data_in_clear);
  RUN_TEST(test_lines_do_not_reveal_the_kind_of_event);
  RUN_TEST(test_records_while_locked_and_reads_with_the_pin);
  RUN_TEST(test_wrong_pin_reveals_nothing_and_slows_down);
  RUN_TEST(test_pin_needs_the_secret_inside_the_device);
  RUN_TEST(test_every_changed_byte_is_noticed);
  RUN_TEST(test_foreign_swapped_and_copied_lines);
  RUN_TEST(test_power_loss_at_every_byte_of_a_write);
  RUN_TEST(test_shortened_file_suspends_until_the_owner_decides);
  RUN_TEST(test_line_removed_from_the_middle_is_counted);
  RUN_TEST(test_card_missing_removed_and_swapped);
  RUN_TEST(test_unreadable_keys_or_card_stop_recording);
  RUN_TEST(test_card_fails_while_reading);
  RUN_TEST(test_words_match_the_public_standard);
  RUN_TEST(test_word_list_is_usable);
  RUN_TEST(test_qr_text_is_the_words);
  RUN_TEST(test_recovery_on_a_new_device);
  RUN_TEST(test_trip_across_a_reboot_while_locked);
  RUN_TEST(test_buttons_activate_only_after_checking_the_code);
  RUN_TEST(test_buttons_refuse_and_abandon);
  RUN_TEST(test_buttons_recover_with_the_words);
  RUN_TEST(test_buttons_explain_a_missing_card);
  return UNITY_END();
}
