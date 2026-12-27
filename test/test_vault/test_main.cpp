// Cifratura del diario. Posizioni SINTETICHE in mezzo all'oceano e codici di prova:
// nessuna chiave usata davvero.
#include <sodium.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unity.h>

#include <map>
#include <string>
#include <vector>

#include "DiaryMenu.h"
#include "DiaryReader.h"
#include "RecordOpener.h"
#include "SetupMenu.h"
#include "TripRecorder.h"
#include "Vault.h"

void setUp() {}
void tearDown() {}

class FakeCard : public CardStore {
 public:
  FakeCard() : present(true), failAfter(-1), readError(false), stuck(false), mounted_(false), at_(0) {}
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
  bool remove(const char* name) override { return !stuck && files.erase(name) > 0; }
  std::string& only() {
    TEST_ASSERT_EQUAL_UINT32(1, files.size());
    return files.begin()->second;
  }
  std::map<std::string, std::string> files;
  bool present;
  int failAfter;
  bool readError;
  bool stuck;  // il file non si lascia togliere

 private:
  bool mounted_;
  std::string open_;
  size_t at_;
};

class FakeStore : public KeyStore {
 public:
  FakeStore() : broken(false), failing(ActivationStep::None), number(0), refuel(0) {}
  Status load(uint8_t (&bytes)[kWriteKeysSize]) override {
    if (broken) return Status::Error;
    if (record.empty()) return Status::Missing;
    memcpy(bytes, record.data(), sizeof(bytes));
    return Status::Found;
  }
  bool save(const uint8_t (&bytes)[kWriteKeysSize]) override {
    if (failing == ActivationStep::Keys) {  // una volta sola: il ripristino riesce
      failing = ActivationStep::None;
      return false;
    }
    record.assign(reinterpret_cast<const char*>(bytes), sizeof(bytes));
    return !broken;
  }
  uint32_t lastNumber() override { return number; }
  bool saveLastNumber(uint32_t n) override {
    number = n;
    return !broken && failing != ActivationStep::LastNumber;
  }
  uint32_t pendingRefuel() override { return refuel; }
  bool savePendingRefuel(uint32_t n) override {
    refuel = n;
    return !broken && failing != ActivationStep::PendingRefuel;
  }
  std::string record;
  bool broken;
  ActivationStep failing;
  uint32_t number, refuel;
};

// Un M5Stack acceso. Scheda e memoria interna sopravvivono al riavvio, il resto no.
struct Device {
  Vault vault;
  DiaryWriter diary;
  Device(FakeCard& card, FakeStore& store) : vault(card, store), diary(vault) { vault.begin(); }
};

// Cio' che fara' la companion: file e codice, nessun M5Stack.
struct Companion {
  DiaryReader diary;
  uint32_t good, bad;
  Companion(const std::string& file, const uint8_t (&entropy)[kEntropySize]) : good(0), bad(0) {
    ReadKeys keys;
    readKeysFrom(entropy, keys);
    for (size_t start = 0; start < file.size();) {
      const size_t end = file.find('\n', start) == std::string::npos ? file.size() : file.find('\n', start);
      const std::string line = file.substr(start, end - start);
      start = end + 1;
      if (line.empty() || line.compare(0, 14, "SCBB-DIARIO;1;") == 0) continue;
      uint32_t number = 0;
      char text[kMaxPlain + 1];
      const size_t length = openRecord(keys, line.data(), line.size(), number, text);
      if (length > 0 && diary.add(number, text, length)) {
        ++good;
      } else {
        ++bad;
      }
    }
  }
};

static const uint8_t kEntropy[kEntropySize] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
static const uint8_t kOther[kEntropySize] = {9};
static const Moment kHere = {1800000000u, true, {5000000, -12500000}, 287654000u};

static bool state(const Device& d, VaultState expected) { return d.vault.state() == expected; }
static bool contains(const std::string& where, const void* what, size_t size) {
  return where.find(std::string(static_cast<const char*>(what), size)) != std::string::npos;
}

// --- Prima della scelta ------------------------------------------------------------------
void test_nothing_is_written_before_the_choice() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  TEST_ASSERT_TRUE(state(d, VaultState::NotConfigured));
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.addRefuel(kHere));
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.depart(kHere, 0));
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.addStop(kHere));
  TEST_ASSERT_FALSE(d.vault.acceptLoss());
  d.vault.refresh();
  TEST_ASSERT_EQUAL_UINT32(0, card.files.size());
  TEST_ASSERT_TRUE(store.record.empty());
}

void test_activation_needs_card_and_memory() {
  FakeCard card;
  FakeStore store;
  card.present = false;
  Device d(card, store);
  TEST_ASSERT_FALSE(d.vault.activate(kEntropy));
  TEST_ASSERT_TRUE(state(d, VaultState::NotConfigured));
  card.present = true;
  store.broken = true;  // memoria interna non scrivibile
  TEST_ASSERT_FALSE(d.vault.activate(kEntropy));
  TEST_ASSERT_TRUE(state(d, VaultState::NotConfigured));
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.addRefuel(kHere));
}

static std::string steps;
static void noteStep(ActivationStep step, bool ok) {
  steps += std::to_string(static_cast<unsigned>(step)) + (ok ? "+" : "-");
}

// Ogni guasto ha il suo numero, non lascia file e non cambia lo stato.
void test_each_activation_failure_is_told_apart() {
  struct Case {
    const char* expected;
    ActivationStep failed;
    void (*breakIt)(FakeCard&, FakeStore&);
  };
  const Case cases[] = {
      {"1+2-", ActivationStep::Mount, [](FakeCard& c, FakeStore&) { c.present = false; }},
      {"1+2+3-8+", ActivationStep::Create, [](FakeCard& c, FakeStore&) { c.failAfter = 100; }},
      {"1+2+3-8+", ActivationStep::Create, [](FakeCard& c, FakeStore&) { c.failAfter = 5; }},
      {"1+2+3+4-8+", ActivationStep::ReadBack, [](FakeCard& c, FakeStore&) { c.readError = true; }},
      {"1+2+3+4+5-8+", ActivationStep::LastNumber, [](FakeCard&, FakeStore& s) { s.failing = ActivationStep::LastNumber; }},
      {"1+2+3+4+5+6-8+", ActivationStep::PendingRefuel,
       [](FakeCard&, FakeStore& s) { s.failing = ActivationStep::PendingRefuel; }},
      {"1+2+3+4+5+6+7-8+", ActivationStep::Keys, [](FakeCard&, FakeStore& s) { s.failing = ActivationStep::Keys; }},
  };
  for (const Case& c : cases) {
    FakeCard card;
    FakeStore store;
    Device d(card, store);
    d.vault.onActivationStep(noteStep);
    c.breakIt(card, store);
    steps.clear();
    TEST_ASSERT_FALSE(d.vault.activate(kEntropy));
    TEST_ASSERT_EQUAL_STRING(c.expected, steps.c_str());
    TEST_ASSERT_TRUE(d.vault.failedStep() == c.failed);
    TEST_ASSERT_TRUE(state(d, VaultState::NotConfigured));
    TEST_ASSERT_EQUAL_UINT32(0, card.files.size());
    TEST_ASSERT_TRUE(store.record.empty());
    // Tolto il guasto si riprova, e riesce.
    card.present = true;
    card.failAfter = -1;
    card.readError = false;
    store.failing = ActivationStep::None;
    steps.clear();
    TEST_ASSERT_TRUE(d.vault.activate(kOther));
    TEST_ASSERT_EQUAL_STRING("1+2+3+4+5+6+7+", steps.c_str());
    TEST_ASSERT_TRUE(d.vault.failedStep() == ActivationStep::None);
    TEST_ASSERT_EQUAL_UINT32(1, card.files.size());
  }
}

void test_incomplete_file_that_cannot_be_removed_is_reported() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.onActivationStep(noteStep);
  store.failing = ActivationStep::Keys;
  card.stuck = true;
  steps.clear();
  TEST_ASSERT_FALSE(d.vault.activate(kEntropy));
  TEST_ASSERT_EQUAL_STRING("1+2+3+4+5+6+7-8-", steps.c_str());
  TEST_ASSERT_EQUAL_UINT32(1, card.files.size());
  // Un file che c'era gia' non si tocca, nemmeno se fallisce.
  card.stuck = false;
  const std::string before = card.only();
  TEST_ASSERT_FALSE(d.vault.activate(kEntropy));
  TEST_ASSERT_TRUE(d.vault.failedStep() == ActivationStep::Create);
  TEST_ASSERT_TRUE(card.only() == before);
}

void test_failed_new_diary_keeps_the_old_one() {
  const ActivationStep steps[] = {ActivationStep::LastNumber, ActivationStep::PendingRefuel, ActivationStep::Keys};
  for (const ActivationStep failing : steps) {
    FakeCard card;
    FakeStore store;
    Device d(card, store);
    TEST_ASSERT_TRUE(d.vault.activate(kEntropy));
    d.diary.addRefuel(kHere);
    d.vault.setPendingRefuel(1);
    const std::string file = card.only(), record = store.record;
    store.failing = failing;
    TEST_ASSERT_FALSE(d.vault.activate(kOther));
    store.failing = ActivationStep::None;
    TEST_ASSERT_TRUE(card.only() == file);
    TEST_ASSERT_TRUE(store.record == record);
    TEST_ASSERT_EQUAL_UINT32(1, store.number);
    TEST_ASSERT_EQUAL_UINT32(1, store.refuel);
    TEST_ASSERT_EQUAL_UINT32(2, d.diary.addStop(kHere));
    Device again(card, store);
    TEST_ASSERT_TRUE(again.vault.recording());
    TEST_ASSERT_EQUAL_UINT32(2, Companion(card.only(), kEntropy).good);
  }
}

// --- Che cosa resta, e dove -----------------------------------------------------------------
void test_no_sensitive_data_in_clear_and_no_way_to_read() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  TEST_ASSERT_TRUE(d.vault.activate(kEntropy));
  TEST_ASSERT_NOT_EQUAL(0, d.diary.depart(kHere, 0));
  TEST_ASSERT_NOT_EQUAL(0, d.diary.addStop(kHere));
  const uint32_t refuel = d.diary.addRefuel(kHere);
  d.vault.setPendingRefuel(refuel);
  std::string everything = card.only();
  // Anche dopo aver tolto il base64.
  for (size_t start = 0; start < card.only().size();) {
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
  // Tutto cio' che il M5Stack possiede: memoria interna e oggetti in RAM.
  std::string device = store.record;
  device.append(reinterpret_cast<const char*>(&d.vault), sizeof(d.vault));
  device.append(reinterpret_cast<const char*>(&d.diary), sizeof(d.diary));
  const char* secrets[] = {"1800000000", "5000000", "12500000", "287654", "S1;", ";RF", ";ST", ";DP"};
  for (const char* secret : secrets) {
    TEST_ASSERT_TRUE_MESSAGE(!contains(everything, secret, strlen(secret)), secret);
    TEST_ASSERT_TRUE_MESSAGE(!contains(device, secret, strlen(secret)), secret);
  }
  TEST_ASSERT_FALSE(contains(device, &kHere.utcSeconds, 4));
  TEST_ASSERT_FALSE(contains(device, &kHere.position.lonE7, 4));
  TEST_ASSERT_FALSE(contains(device, &kHere.odometerMetres, 4));
  ReadKeys keys;
  uint8_t seed[32], mac[32];
  readKeysFrom(kEntropy, keys);
  deriveSeeds(kEntropy, seed, mac);
  const std::string both = everything + device;
  TEST_ASSERT_FALSE(contains(both, kEntropy, sizeof(kEntropy)));
  TEST_ASSERT_FALSE(contains(both, keys.secret, 32));
  TEST_ASSERT_FALSE(contains(both, seed, 32));
  TEST_ASSERT_FALSE(contains(everything, keys.write.box, 32));
  TEST_ASSERT_FALSE(contains(everything, keys.write.mac, 32));
  // Con le sole chiavi del M5Stack la riga non si apre.
  uint8_t plain[400];
  const std::string& file = card.only();
  const size_t at = file.find("E1;1;") + 5;
  uint8_t sealed[600];
  size_t size = 0;
  sodium_base642bin(sealed, sizeof(sealed), file.data() + at, file.find(';', at) - at, nullptr, &size, nullptr,
                    sodium_base64_VARIANT_URLSAFE_NO_PADDING);
  TEST_ASSERT_EQUAL_INT(-1, crypto_box_seal_open(plain, sealed, size, keys.write.box, keys.write.mac));
  TEST_ASSERT_EQUAL_INT(0, crypto_box_seal_open(plain, sealed, size, keys.write.box, keys.secret));
}

void test_lines_do_not_reveal_the_kind_of_event() {
  ReadKeys keys;
  char a[kMaxRecord], b[kMaxRecord], text[kMaxPlain + 1];
  uint32_t number = 0;
  readKeysFrom(kEntropy, keys);
  const size_t size = sealRecord(keys.write, 7, "x", 1, a);
  TEST_ASSERT_EQUAL_UINT32(size, sealRecord(keys.write, 7, std::string(100, 'y').c_str(), 100, b));
  TEST_ASSERT_EQUAL_UINT32(size, sealRecord(keys.write, 7, "x", 1, b));
  TEST_ASSERT_NOT_EQUAL(0, strcmp(a, b));  // lo stesso testo non e' riconoscibile
  const std::string longest(kMaxPlain, 'z');
  const size_t full = sealRecord(keys.write, UINT32_MAX - 1, longest.data(), longest.size(), a);
  TEST_ASSERT_NOT_EQUAL(0, full);
  TEST_ASSERT_EQUAL_UINT32(kMaxPlain, openRecord(keys, a, full, number, text));
  TEST_ASSERT_EQUAL_STRING(longest.c_str(), text);
  TEST_ASSERT_EQUAL_UINT32(0, sealRecord(keys.write, 1, longest.data(), kMaxPlain + 1, a));
}

// --- Riavvio e companion -----------------------------------------------------------------------
void test_records_after_a_reboot_and_companion_reads() {
  FakeCard card;
  FakeStore store;
  {
    Device d(card, store);
    TEST_ASSERT_TRUE(d.vault.activate(kEntropy));
    TEST_ASSERT_EQUAL_UINT32(1, d.diary.addRefuel(kHere));
  }
  Device d(card, store);  // registra subito, senza chiedere nulla
  TEST_ASSERT_TRUE(d.vault.recording());
  TEST_ASSERT_EQUAL_UINT32(2, d.diary.addStop(kHere));
  const Companion c(card.only(), kEntropy);
  TEST_ASSERT_EQUAL_UINT32(2, c.good);
  TEST_ASSERT_EQUAL_UINT32(0, c.bad);
  TEST_ASSERT_EQUAL_INT32(-12500000, c.diary.refuel(0).moment.position.lonE7);
  const Companion wrong(card.only(), kOther);  // un altro codice non apre nulla
  TEST_ASSERT_EQUAL_UINT32(0, wrong.good);
  TEST_ASSERT_EQUAL_UINT32(2, wrong.bad);
}

void test_new_diary_leaves_the_old_file_alone() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy);
  d.diary.addRefuel(kHere);
  d.vault.setPendingRefuel(1);
  const std::string old = card.only();
  TEST_ASSERT_TRUE(d.vault.activate(kOther));
  TEST_ASSERT_EQUAL_UINT32(0, d.vault.pendingRefuel());
  TEST_ASSERT_EQUAL_UINT32(1, d.diary.addStop(kHere));
  TEST_ASSERT_EQUAL_UINT32(2, card.files.size());
  for (const auto& file : card.files) {
    if (file.second == old) continue;
    TEST_ASSERT_EQUAL_UINT32(1, Companion(file.second, kOther).good);
    TEST_ASSERT_EQUAL_UINT32(0, Companion(file.second, kEntropy).good);
  }
  TEST_ASSERT_EQUAL_UINT32(1, Companion(old, kEntropy).good);
}

// --- File rovinati o manomessi ----------------------------------------------------------------
void test_every_changed_byte_is_noticed() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy);
  for (int i = 0; i < 3; ++i) d.diary.addRefuel(kHere);
  const std::string file = card.only();
  for (size_t i = file.find('\n') + 1; i < file.size(); ++i) {
    std::string& changed = card.only();
    changed = file;
    changed[i] = static_cast<char>(changed[i] ^ 0x01);
    store.number = 3;
    Device e(card, store);
    TEST_ASSERT_TRUE(e.vault.badLines() >= 1);
    TEST_ASSERT_TRUE(e.vault.goodLines() >= 1);  // "a capo" rovinato: due righe fuse
    TEST_ASSERT_TRUE(e.vault.goodLines() < 3);
    const Companion c(changed, kEntropy);
    TEST_ASSERT_EQUAL_UINT32(e.vault.goodLines(), c.good);
  }
}

void test_foreign_renumbered_and_plain_lines() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy);
  d.diary.addRefuel(kHere);
  d.diary.addRefuel(kHere);
  std::string& file = card.only();
  const std::string good = file;
  const size_t first = file.find('\n') + 1, second = file.find('\n', first) + 1;
  WriteKeys foreign;
  char line[kMaxRecord];
  writeKeysFrom(kOther, foreign);
  file += std::string(line, sealRecord(foreign, 3, "S1;3;0;RF", 9, line)) + "\n";
  std::string renumbered = good.substr(second);
  renumbered[3] = '4';
  file += renumbered + good.substr(first, second - first) + "S1;5;0;RF\n" + std::string(3000, 'E') + "\n";
  const Device e(card, store);
  TEST_ASSERT_EQUAL_UINT32(2, e.vault.goodLines());
  TEST_ASSERT_EQUAL_UINT32(4, e.vault.badLines());
  TEST_ASSERT_EQUAL_UINT32(2, Companion(file, kEntropy).diary.refuelCount());
}

void test_power_loss_at_every_byte_of_a_write() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy);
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
    const Companion c(card.only(), kEntropy);
    TEST_ASSERT_TRUE(c.diary.findRefuel(1) != nullptr);
    TEST_ASSERT_TRUE(c.diary.findRefuel(id) != nullptr);
    TEST_ASSERT_TRUE(c.bad <= 1);
  }
}

void test_doubtful_write_never_reuses_its_number() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy);
  card.failAfter = 9;
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.addRefuel(kHere));
  card.failAfter = 100000;  // scritta tutta, ma la conferma non e' arrivata
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.addRefuel(kHere));
  card.failAfter = -1;
  TEST_ASSERT_EQUAL_UINT32(3, d.diary.addStop(kHere));
  const Companion c(card.only(), kEntropy);
  TEST_ASSERT_EQUAL_UINT32(1, c.diary.refuelCount());  // quella dubbia c'e': meglio di perderla
  TEST_ASSERT_EQUAL_UINT32(1, c.diary.stopCount());
  TEST_ASSERT_EQUAL_UINT32(1, c.bad);
}

void test_shortened_file_suspends_until_the_owner_decides() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy);
  d.diary.addRefuel(kHere);
  const std::string old = card.only();
  d.diary.addRefuel(kHere);
  d.diary.addRefuel(kHere);
  card.only() = old;  // una copia vecchia rimessa al suo posto
  Device e(card, store);
  TEST_ASSERT_TRUE(state(e, VaultState::FileShortened));
  TEST_ASSERT_EQUAL_UINT32(0, e.diary.addRefuel(kHere));
  TEST_ASSERT_TRUE(card.only() == old);
  TEST_ASSERT_TRUE(e.vault.acceptLoss());
  TEST_ASSERT_EQUAL_UINT32(5, e.diary.addRefuel(kHere));  // 2 e 3 non si riusano, 4 segna la perdita
  const Device f(card, store);
  TEST_ASSERT_TRUE(f.vault.recording());
  TEST_ASSERT_EQUAL_UINT32(2, f.vault.missingLines());
  TEST_ASSERT_EQUAL_UINT32(1, Companion(card.only(), kEntropy).diary.losses());
}

// --- microSD e chiavi non disponibili ------------------------------------------------------------
void test_card_missing_removed_and_swapped() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy);
  d.diary.addRefuel(kHere);
  card.present = false;  // tolta mentre registra
  TEST_ASSERT_EQUAL_UINT32(0, d.diary.addRefuel(kHere));
  TEST_ASSERT_TRUE(state(d, VaultState::NoCard));
  const Device off(card, store);  // assente all'avvio
  TEST_ASSERT_TRUE(state(off, VaultState::NoCard));
  card.present = true;
  d.vault.refresh();
  TEST_ASSERT_NOT_EQUAL(0, d.diary.addRefuel(kHere));

  FakeCard blank;  // un'altra scheda, vuota
  Device swapped(blank, store);
  TEST_ASSERT_TRUE(state(swapped, VaultState::FileMissing));
  TEST_ASSERT_EQUAL_UINT32(0, swapped.diary.addRefuel(kHere));
  TEST_ASSERT_EQUAL_UINT32(0, blank.files.size());
  TEST_ASSERT_TRUE(swapped.vault.acceptLoss());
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
    d.vault.activate(kEntropy);
    d.diary.addRefuel(kHere);
  }
  const std::string file = card.only();
  store.record[40] = static_cast<char>(store.record[40] ^ 1);
  Device damaged(card, store);
  TEST_ASSERT_TRUE(state(damaged, VaultState::KeyError));
  TEST_ASSERT_EQUAL_UINT32(0, damaged.diary.addRefuel(kHere));
  damaged.vault.refresh();
  TEST_ASSERT_TRUE(state(damaged, VaultState::KeyError));
  store.record[40] = static_cast<char>(store.record[40] ^ 1);
  store.broken = true;
  const Device broken(card, store);
  TEST_ASSERT_TRUE(state(broken, VaultState::KeyError));
  store.broken = false;
  card.readError = true;
  Device unreadable(card, store);
  TEST_ASSERT_TRUE(state(unreadable, VaultState::NoCard));
  TEST_ASSERT_EQUAL_UINT32(0, unreadable.diary.addRefuel(kHere));
  TEST_ASSERT_TRUE(card.only() == file);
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
  std::string expected = "SCBB1";
  for (uint16_t w : words) expected += std::string(" ") + kRecoveryWords[w];
  TEST_ASSERT_EQUAL_STRING(expected.c_str(), text);
}

// Vettore pubblicato in docs/m3-privacy.md: se cambia, cambia il formato.
void test_published_vector() {
  const char kLine[] =
      "E1;1;KgSDhoMCJB2KGO_f229R3EvbvAsAHM6ncIMRzM3KXGwcSUfuputB7zad3qdl-YSrwJiNyDgb9yVtErZKHsImQ"
      "UXbVIGgu1iocEFhZrvU_1xzl_-tUp0vNqsB5GetozY9n5DXXE6DRFlWu9SLfk2k7teLSxCu3KXMZbvBYUYFqDNjkN1"
      "CFN5CzDqOsyv2SlTJFevMYPTVyGwvdqYfHeUIwRvBIAILyHJbZirw2SMRI54;cQMl6nlvTcHqULWs3XrBhn5_hVJeE"
      "UkoRbR1rOGNpCE";
  ReadKeys keys;
  uint32_t number = 0;
  char text[kMaxPlain + 1], hex[65];
  readKeysFrom(kEntropy, keys);
  sodium_bin2hex(hex, sizeof(hex), keys.write.box, 32);
  TEST_ASSERT_EQUAL_STRING("e7f33fd83a95564c15e1276fa937361f3e96d5eade5fd809ffedb940753ef170", hex);
  sodium_bin2hex(hex, sizeof(hex), keys.write.mac, 32);
  TEST_ASSERT_EQUAL_STRING("e973e9e8d7c0ec076a5ee2f2fe2f108ec970b2716b2e92bda365a765f01ababe", hex);
  TEST_ASSERT_NOT_EQUAL(0, openRecord(keys, kLine, strlen(kLine), number, text));
  TEST_ASSERT_EQUAL_UINT32(1, number);
  TEST_ASSERT_EQUAL_STRING("S1;1;1800000000;RF;p=5000000,-12500000;o=1000", text);
}

// --- Con i tre pulsanti ----------------------------------------------------------------------------------
template <typename Menu>
static MenuView look(const Menu& menu) {
  MenuView v;
  menu.view(v);
  return v;
}
static void title(const MenuView& v, const char* expected) { TEST_ASSERT_EQUAL_STRING(expected, v.title); }

struct Panel {
  Device& d;
  SetupMenu setup;
  DiaryMenu menu;
  explicit Panel(Device& device) : d(device), setup(device.vault), menu(device.vault, device.diary) {}
  void pick(const std::string& label) {  // scorre fino alla voce e conferma
    for (int i = 0; i < 10; ++i) {
      const MenuView v = setup.open() ? look(setup) : look(menu);
      const bool here = v.selected < v.lineCount && label == v.lines[v.selected];
      if (setup.open()) {
        here ? setup.pressB() : setup.pressC();
      } else {
        here ? menu.pressB(kHere) : menu.pressC();
      }
      if (here) return;
    }
    TEST_FAIL_MESSAGE(label.c_str());
  }
  void number(const char* digits) {  // dal valore gia' a zero
    for (const char* p = digits; *p != '\0'; ++p) {
      for (char c = '0'; c < *p; ++c) menu.pressA();
      menu.pressC();
    }
    menu.pressB(kHere);
  }
  std::vector<std::string> untilCode() {  // dalle spiegazioni al codice mostrato
    title(look(setup), "COSA SALVA 1/4");
    for (int i = 0; i < 4; ++i) setup.pressC();
    pick("Si', attiva il diario");
    title(look(setup), "CODICE DI RECUPERO");
    TEST_ASSERT_EQUAL_STRING("", setup.qrText());
    setup.pressC();
    TEST_ASSERT_TRUE(setup.special() == SetupMenu::Special::Qr);
    std::vector<std::string> words;
    const std::string text = std::string(setup.qrText()).substr(6) + " ";
    for (size_t at = 0; at < text.size(); at = text.find(' ', at) + 1) {
      words.push_back(text.substr(at, text.find(' ', at) - at));
    }
    TEST_ASSERT_EQUAL_UINT32(kWordCount, words.size());
    return words;
  }
  size_t asked() { return static_cast<size_t>(atoi(look(setup).title + strlen("QUAL E' LA PAROLA "))) - 1; }
  void verify(const std::vector<std::string>& words) {
    setup.pressC();
    pick("Si', verifica");
    for (int i = 0; i < 3; ++i) pick(words[asked()]);
  }
};

void test_buttons_activate_only_after_checking_the_code() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  Panel p(d);
  p.setup.start();
  p.pick("Attiva il diario cifrato");
  const std::vector<std::string> words = p.untilCode();
  p.setup.pressA();
  TEST_ASSERT_TRUE(p.setup.special() == SetupMenu::Special::Words);
  for (size_t i = 0; i < kWordCount; ++i) TEST_ASSERT_EQUAL_STRING(words[i].c_str(), p.setup.word(i));
  p.setup.pressC();
  p.pick("Fammi rivedere il codice");
  p.setup.pressC();
  p.pick("Si', verifica");
  for (int i = 0; i < 3; ++i) {
    TEST_ASSERT_EQUAL_UINT32(0, card.files.size());  // ancora nulla
    TEST_ASSERT_TRUE(store.record.empty());
    TEST_ASSERT_EQUAL_STRING("", p.setup.qrText());
    p.pick(words[p.asked()]);
  }
  title(look(p.setup), "DIARIO ATTIVO");
  TEST_ASSERT_TRUE(d.vault.recording());
  // Dopo, le parole viste sul display aprono il file.
  d.diary.addRefuel(kHere);
  uint16_t indexes[kWordCount] = {};
  uint8_t entropy[kEntropySize];
  for (size_t i = 0; i < kWordCount; ++i) {
    while (words[i] != kRecoveryWords[indexes[i]]) ++indexes[i];
  }
  TEST_ASSERT_TRUE(entropyFromWords(indexes, entropy));
  TEST_ASSERT_EQUAL_UINT32(1, Companion(card.only(), entropy).good);
  TEST_ASSERT_FALSE(contains(store.record, entropy, sizeof(entropy)));
  // Ne' il menu ne' la custodia le conservano.
  TEST_ASSERT_FALSE(contains(std::string(reinterpret_cast<const char*>(&p), sizeof(p)), entropy, sizeof(entropy)));
  TEST_ASSERT_FALSE(contains(std::string(reinterpret_cast<const char*>(&d), sizeof(d)), entropy, sizeof(entropy)));
}

void test_buttons_blame_the_card_only_when_it_is_the_card() {
  struct Case {
    const char* title;
    const char* line;
    void (*breakIt)(FakeCard&, FakeStore&);
  };
  const Case cases[] = {
      {"NON ATTIVATO (E2)", "Controlla la microSD.", [](FakeCard& c, FakeStore&) { c.present = false; }},
      {"NON ATTIVATO (E3)", "microSD: file non creato.", [](FakeCard& c, FakeStore&) { c.failAfter = 5; }},
      {"NON ATTIVATO (E4)", "microSD: file non riletto.", [](FakeCard& c, FakeStore&) { c.readError = true; }},
      {"NON ATTIVATO (E7)", "Errore memoria interna.", [](FakeCard&, FakeStore& s) { s.failing = ActivationStep::Keys; }},
  };
  for (const Case& c : cases) {
    FakeCard card;
    FakeStore store;
    Device d(card, store);
    Panel p(d);
    p.setup.start();
    p.pick("Attiva il diario cifrato");
    const std::vector<std::string> words = p.untilCode();
    c.breakIt(card, store);
    p.verify(words);
    title(look(p.setup), c.title);
    TEST_ASSERT_EQUAL_STRING(c.line, look(p.setup).lines[0]);
    TEST_ASSERT_EQUAL_STRING("Quel codice non vale.", look(p.setup).lines[1]);
    TEST_ASSERT_EQUAL_UINT32(0, card.files.size());
  }
}

void test_buttons_refuse_and_abandon() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  Panel p(d);
  p.setup.start();
  p.pick("Attiva il diario cifrato");
  for (int i = 0; i < 4; ++i) p.setup.pressC();
  p.setup.pressB();  // la voce gia' evidenziata e' "No"
  TEST_ASSERT_FALSE(p.setup.open());
  // Verifica sbagliata: quel codice non vale piu'.
  p.setup.start();
  p.pick("Attiva il diario cifrato");
  const std::vector<std::string> words = p.untilCode();
  p.setup.pressC();
  p.pick("Si', verifica");
  if (words[p.asked()] == look(p.setup).lines[0]) p.setup.pressC();
  p.setup.pressB();
  title(look(p.setup), "PAROLA SBAGLIATA");
  p.setup.pressB();
  // Abbandono a meta', come quando scade il tempo o il camper si muove.
  p.setup.start();
  p.pick("Attiva il diario cifrato");
  TEST_ASSERT_TRUE(p.untilCode() != words);
  p.setup.close();
  TEST_ASSERT_EQUAL_STRING("", p.setup.qrText());
  TEST_ASSERT_EQUAL_UINT32(0, card.files.size());
  TEST_ASSERT_TRUE(store.record.empty());
}

void test_buttons_refuel_and_complete_after_a_reboot() {
  FakeCard card;
  FakeStore store;
  {
    Device d(card, store);
    d.vault.activate(kEntropy);
    Panel p(d);
    p.menu.start();
    TEST_ASSERT_EQUAL_UINT32(4, look(p.menu).lineCount);  // nulla da completare
    p.pick("Rifornimento adesso");
    title(look(p.menu), "RIFORNIMENTO SALVATO");
  }
  Device d(card, store);  // la sera, dopo aver tolto corrente
  Panel p(d);
  p.menu.start();
  p.pick("Completa l'ultimo");
  p.number("04550");
  p.number("00000");  // il costo non lo so
  p.pick("Non li so");
  p.pick("Si', pieno");
  title(look(p.menu), "SALVATO IN PARTE");
  p.menu.pressB(kHere);
  TEST_ASSERT_EQUAL_UINT32(1, d.vault.pendingRefuel());
  p.menu.start();
  p.pick("Completa l'ultimo");
  TEST_ASSERT_EQUAL_UINT32(0, p.menu.editor().value());  // cio' che era gia' scritto non si rilegge
  p.number("04550");
  p.number("08190");
  p.pick("Li scrivo ora");
  TEST_ASSERT_EQUAL_UINT32(287654, p.menu.editor().value());  // il valore di adesso
  p.menu.pressB(kHere);
  p.pick("Si', pieno");
  title(look(p.menu), "RIFORNIMENTO COMPLETO");
  TEST_ASSERT_EQUAL_UINT32(0, d.vault.pendingRefuel());
  const Companion c(card.only(), kEntropy);
  TEST_ASSERT_EQUAL_UINT32(0, c.diary.pendingCount());
  TEST_ASSERT_EQUAL_UINT32(8190, c.diary.refuel(0).details.costCents);
}

void test_buttons_second_refuel_leaves_the_first_to_the_companion() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy);
  Panel p(d);
  for (int i = 0; i < 2; ++i) {
    p.menu.start();
    p.pick("Rifornimento adesso");
    TEST_ASSERT_EQUAL_STRING(i == 0 ? "" : "Quello prima: con l'app.", look(p.menu).lines[1]);
    p.menu.pressB(kHere);
  }
  TEST_ASSERT_EQUAL_UINT32(2, d.vault.pendingRefuel());
  TEST_ASSERT_EQUAL_UINT32(2, Companion(card.only(), kEntropy).diary.pendingCount());
  card.present = false;
  p.menu.start();
  p.pick("Rifornimento adesso");
  title(look(p.menu), "NON SALVATO");
  TEST_ASSERT_EQUAL_UINT32(2, d.vault.pendingRefuel());
}

void test_buttons_when_suspended() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy);
  d.diary.addRefuel(kHere);
  Panel p(d);
  card.present = false;
  d.diary.addRefuel(kHere);
  p.setup.start();
  title(look(p.setup), "SENZA microSD");
  card.present = true;
  p.setup.start();  // riaprendo il menu si ritenta
  title(look(p.setup), "DIARIO RIPRESO");
  card.files.clear();
  d.diary.addRefuel(kHere);
  p.setup.start();
  title(look(p.setup), "DIARIO NON TROVATO");
  p.pick("Prosegui lo stesso");
  p.setup.pressB();  // evidenziata la risposta prudente
  TEST_ASSERT_TRUE(state(d, VaultState::FileMissing));
  p.setup.start();
  p.pick("Prosegui lo stesso");
  p.pick("Si', prosegui");
  title(look(p.setup), "DIARIO RIPRESO");
  TEST_ASSERT_TRUE(d.vault.recording());
}

void test_buttons_lost_code_starts_a_new_diary() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy);
  const std::string record = store.record;
  Panel p(d);
  p.menu.start();
  p.pick("Ho perso il codice");
  TEST_ASSERT_TRUE(p.menu.takeNewDiaryRequest());
  TEST_ASSERT_FALSE(p.menu.takeNewDiaryRequest());
  p.setup.startNewDiary();
  p.setup.pressB();  // "No, tengo quello di adesso"
  TEST_ASSERT_FALSE(p.setup.open());
  TEST_ASSERT_TRUE(store.record == record);
  p.setup.startNewDiary();
  p.pick("Si', con un codice nuovo");
  const std::vector<std::string> words = p.untilCode();
  TEST_ASSERT_TRUE(d.vault.recording());  // fino alla verifica vale il vecchio
  TEST_ASSERT_TRUE(store.record == record);
  p.verify(words);
  title(look(p.setup), "DIARIO ATTIVO");
  TEST_ASSERT_FALSE(store.record == record);
  TEST_ASSERT_EQUAL_UINT32(2, card.files.size());
}

void test_buttons_manual_refuel_and_stations() {
  FakeCard card;
  FakeStore store;
  Device d(card, store);
  d.vault.activate(kEntropy);
  Panel p(d);
  p.menu.start();
  p.pick("Distributori");
  TEST_ASSERT_FALSE(p.menu.open());
  TEST_ASSERT_TRUE(p.menu.takeStationsRequest());
  TEST_ASSERT_FALSE(p.menu.takeStationsRequest());
  TEST_ASSERT_FALSE(p.menu.takeManualRefuel());
  p.menu.start();
  p.pick("Rifornimento adesso");
  TEST_ASSERT_TRUE(p.menu.takeManualRefuel());
  TEST_ASSERT_FALSE(p.menu.takeManualRefuel());
  p.menu.start();
  TEST_ASSERT_EQUAL_UINT32(MenuView::kLines, look(p.menu).lineCount);  // il menu piu' lungo ci sta
  card.present = false;
  p.pick("Rifornimento adesso");
  TEST_ASSERT_FALSE(p.menu.takeManualRefuel());
}

int main() {
  if (!cryptoReady()) return 1;
  UNITY_BEGIN();
  RUN_TEST(test_nothing_is_written_before_the_choice);
  RUN_TEST(test_activation_needs_card_and_memory);
  RUN_TEST(test_each_activation_failure_is_told_apart);
  RUN_TEST(test_incomplete_file_that_cannot_be_removed_is_reported);
  RUN_TEST(test_failed_new_diary_keeps_the_old_one);
  RUN_TEST(test_no_sensitive_data_in_clear_and_no_way_to_read);
  RUN_TEST(test_lines_do_not_reveal_the_kind_of_event);
  RUN_TEST(test_records_after_a_reboot_and_companion_reads);
  RUN_TEST(test_new_diary_leaves_the_old_file_alone);
  RUN_TEST(test_every_changed_byte_is_noticed);
  RUN_TEST(test_foreign_renumbered_and_plain_lines);
  RUN_TEST(test_power_loss_at_every_byte_of_a_write);
  RUN_TEST(test_doubtful_write_never_reuses_its_number);
  RUN_TEST(test_shortened_file_suspends_until_the_owner_decides);
  RUN_TEST(test_card_missing_removed_and_swapped);
  RUN_TEST(test_unreadable_keys_or_card_stop_recording);
  RUN_TEST(test_words_match_the_public_standard);
  RUN_TEST(test_word_list_is_usable);
  RUN_TEST(test_qr_text_is_the_words);
  RUN_TEST(test_published_vector);
  RUN_TEST(test_buttons_activate_only_after_checking_the_code);
  RUN_TEST(test_buttons_blame_the_card_only_when_it_is_the_card);
  RUN_TEST(test_buttons_refuse_and_abandon);
  RUN_TEST(test_buttons_refuel_and_complete_after_a_reboot);
  RUN_TEST(test_buttons_second_refuel_leaves_the_first_to_the_companion);
  RUN_TEST(test_buttons_when_suspended);
  RUN_TEST(test_buttons_lost_code_starts_a_new_diary);
  RUN_TEST(test_buttons_manual_refuel_and_stations);
  return UNITY_END();
}
