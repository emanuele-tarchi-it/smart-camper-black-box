// Il codice vero di src/SdCard.cpp, con una libreria SD finta (SD.h, qui accanto).
// Imita il comportamento letto nei sorgenti: non sostituisce la prova con una scheda.
#include <unity.h>

#include "SD.h"
#include "DiaryMenu.h"
#include "RefuelPrompt.h"
#include "Vault.h"

#include "../../src/SdCard.cpp"
#include "../../src/StationCard.cpp"

FakeSerial Serial;
FakeSpi SPI;
FakeSd SD;

static const char kName[] = "/scbb/prova.dia";

void setUp() { SD = FakeSd(); }
void tearDown() {}

// Il guasto visto su hardware il 27/12/2026: file creato, 23 byte, "non salvato".
void test_first_write_to_a_new_file_is_confirmed() {
  SdCard card;
  TEST_ASSERT_TRUE(card.mount());
  TEST_ASSERT_TRUE(SD.open("/scbb/altro", FILE_APPEND).size() == kGarbage);  // la libreria finta fa come quella vera
  TEST_ASSERT_TRUE(card.append(kName, "SCBB-DIARIO;1;00000000\n", 23));
  TEST_ASSERT_TRUE(card.append(kName, "abc\n", 4));
  TEST_ASSERT_EQUAL_STRING("SCBB-DIARIO;1;00000000\nabc\n", SD.files[kName].c_str());
}

void test_partial_write_is_not_confirmed() {
  SdCard card;
  card.mount();
  SD.room = 10;  // scheda piena
  TEST_ASSERT_FALSE(card.append(kName, "SCBB-DIARIO;1;00000000\n", 23));
  TEST_ASSERT_TRUE(card.exists(kName));
  TEST_ASSERT_TRUE(card.remove(kName));
  TEST_ASSERT_FALSE(card.exists(kName));
}

void test_missing_card() {
  SdCard card;
  SD.present = false;
  TEST_ASSERT_FALSE(card.mount());
  TEST_ASSERT_FALSE(card.append(kName, "abc", 3));
  TEST_ASSERT_FALSE(card.remove(kName));
  SD.present = true;
  TEST_ASSERT_TRUE(card.mount());
  SD.present = false;  // tolta dopo
  TEST_ASSERT_FALSE(card.append(kName, "abc", 3));
  TEST_ASSERT_FALSE(card.mounted());
}

// Attivazione intera: Vault e SdCard veri, memoria interna finta.
struct Memory : public KeyStore {
  uint8_t bytes_[kWriteKeysSize];
  bool saved = false;
  uint32_t number = 0, refuel = 0;
  Status load(uint8_t (&bytes)[kWriteKeysSize]) override {
    if (!saved) return Status::Missing;
    memcpy(bytes, bytes_, sizeof(bytes));
    return Status::Found;
  }
  bool save(const uint8_t (&bytes)[kWriteKeysSize]) override {
    memcpy(bytes_, bytes, sizeof(bytes));
    return saved = true;
  }
  uint32_t lastNumber() override { return number; }
  bool saveLastNumber(uint32_t n) override { number = n; return true; }
  uint32_t pendingRefuel() override { return refuel; }
  bool savePendingRefuel(uint32_t n) override { refuel = n; return true; }
};

void test_activation_records_and_survives_a_reboot() {
  const uint8_t entropy[kEntropySize] = {1, 2, 3};
  const Moment moment = {1800000000u, true, {5000000, -12500000}, 1000u};  // in mezzo all'oceano
  Memory memory;
  {
    SdCard card;
    Vault vault(card, memory);
    vault.begin();
    TEST_ASSERT_TRUE(vault.activate(entropy));
    TEST_ASSERT_EQUAL_UINT32(1, DiaryWriter(vault).addRefuel(moment));
  }
  SdCard card;
  Vault vault(card, memory);
  vault.begin();
  TEST_ASSERT_TRUE(vault.recording());
  TEST_ASSERT_EQUAL_UINT32(1, vault.goodLines());
  TEST_ASSERT_EQUAL_UINT32(0, vault.badLines());
  TEST_ASSERT_EQUAL_UINT32(2, DiaryWriter(vault).addRefuel(moment));
}

// Il file inventato di docs/m4-fuel-stations.md, in mezzo all'oceano.
static const uint8_t kStations[] = {
    0x53, 0x43, 0x42, 0x46, 0x01, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0xd2, 0x49, 0x6b,
    0xc8, 0x04, 0xd6, 0x98, 0x28, 0x63, 0x29, 0x20, 0x4f, 0x70, 0x65, 0x6e, 0x53, 0x74, 0x72, 0x65, 0x65, 0x74, 0x4d, 0x61,
    0x70, 0x20, 0x63, 0x6f, 0x6e, 0x74, 0x72, 0x69, 0x62, 0x75, 0x74, 0x6f, 0x72, 0x73, 0x20, 0x4f, 0x44, 0x62, 0x4c, 0x20,
    0x6f, 0x70, 0x65, 0x6e, 0x73, 0x74, 0x72, 0x65, 0x65, 0x74, 0x6d, 0x61, 0x70, 0x2e, 0x6f, 0x72, 0x67, 0x2f, 0x63, 0x6f,
    0x70, 0x79, 0x72, 0x69, 0x67, 0x68, 0x74, 0x00, 0x70, 0x2d, 0xe8, 0x75, 0x30, 0x62, 0x31, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x48, 0x77, 0x31, 0x00, 0x01, 0x00, 0x00, 0x00, 0x64, 0x93, 0x31, 0x00, 0x03, 0x00, 0x00, 0x00, 0xbe, 0xff, 0x41, 0x00,
    0x00, 0x80, 0x00, 0x80, 0x99, 0x99, 0x00, 0x80, 0x00, 0x80, 0x00, 0x80};
static const char kStationName[] = "/scbb/distributori.scbf";
static const GeoPoint kThere = {500000, 500000};

void test_stations_file_on_the_card() {
  SdCard card;
  card.mount();
  StationCard file(card);
  StationFinder finder(file);
  TEST_ASSERT_FALSE(finder.check());
  TEST_ASSERT_TRUE(finder.state() == StationFile::Missing);
  TEST_ASSERT_TRUE(card.mounted());  // il diario puo' continuare
  const std::string good(reinterpret_cast<const char*>(kStations), sizeof(kStations));
  SD.files[kStationName] = good.substr(0, good.size() - 1);
  TEST_ASSERT_FALSE(finder.check());
  TEST_ASSERT_TRUE(finder.state() == StationFile::Damaged);
  TEST_ASSERT_TRUE(card.append(kName, "abc\n", 4));
  SD.files[kStationName] = good;
  TEST_ASSERT_TRUE(finder.check());
  TEST_ASSERT_EQUAL_UINT32(4, finder.stationCount());
  TEST_ASSERT_DOUBLE_WITHIN(0.3, 0, finder.nearestMetres(kThere, 80));
  SD.present = false;  // tolta
  TEST_ASSERT_TRUE(finder.nearestMetres(kThere, 80) < 0);
  TEST_ASSERT_FALSE(card.mounted());
  SD.present = true;  // rimessa
  TEST_ASSERT_DOUBLE_WITHIN(0.3, 0, finder.nearestMetres(kThere, 80));
  TEST_ASSERT_TRUE(SD.files[kStationName] == good);  // mai scritto
}

// "Si'" alla domanda, spegnimento, completamento: la stessa strada del rifornimento a mano.
void test_question_saves_a_pending_refuel_that_survives_a_reboot() {
  const uint8_t entropy[kEntropySize] = {1, 2, 3};
  const Moment moment = {1800000000u, true, kThere, 1000u};
  Memory memory;
  {
    SdCard card;
    Vault vault(card, memory);
    vault.begin();
    TEST_ASSERT_TRUE(vault.activate(entropy));
    TEST_ASSERT_EQUAL_UINT32(1, vault.activations());
    DiaryWriter diary(vault);
    DiaryMenu menu(vault, diary);
    TEST_ASSERT_TRUE(menu.saveRefuel(moment));
    TEST_ASSERT_TRUE(menu.open());  // mostra l'esito
    TEST_ASSERT_FALSE(menu.takeManualRefuel());
    TEST_ASSERT_EQUAL_UINT32(1, vault.pendingRefuel());
    SD.present = false;
    TEST_ASSERT_FALSE(menu.saveRefuel(moment));
    TEST_ASSERT_EQUAL_UINT32(1, vault.pendingRefuel());  // resta quello salvato
    SD.present = true;
  }
  SdCard card;
  Vault vault(card, memory);
  vault.begin();
  TEST_ASSERT_TRUE(vault.recording());
  TEST_ASSERT_EQUAL_UINT32(1, vault.pendingRefuel());
  RefuelDetails details = {4550, 8190, 287654, 1};
  DiaryWriter diary(vault);
  TEST_ASSERT_NOT_EQUAL(0, diary.completeRefuel(vault.pendingRefuel(), details));
  vault.setPendingRefuel(0);
  Vault again(card, memory);
  again.begin();
  TEST_ASSERT_EQUAL_UINT32(0, again.pendingRefuel());
  TEST_ASSERT_EQUAL_UINT32(0, again.badLines());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_first_write_to_a_new_file_is_confirmed);
  RUN_TEST(test_partial_write_is_not_confirmed);
  RUN_TEST(test_missing_card);
  RUN_TEST(test_activation_records_and_survives_a_reboot);
  RUN_TEST(test_stations_file_on_the_card);
  RUN_TEST(test_question_saves_a_pending_refuel_that_survives_a_reboot);
  return UNITY_END();
}
