// Il codice vero di src/SdCard.cpp, con una libreria SD finta (SD.h, qui accanto).
// Imita il comportamento letto nei sorgenti: non sostituisce la prova con una scheda.
#include <unity.h>

#include "SD.h"
#include "Vault.h"

#include "../../src/SdCard.cpp"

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

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_first_write_to_a_new_file_is_confirmed);
  RUN_TEST(test_partial_write_is_not_confirmed);
  RUN_TEST(test_missing_card);
  RUN_TEST(test_activation_records_and_survives_a_reboot);
  return UNITY_END();
}
