// Test con annunci INVENTATI (vectors.h). Non dimostrano nulla su dispositivi reali.
#include <InstantReadout.h>
#include <Aes128.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "vectors.h"

using namespace vanlibre;
using namespace victron;
typedef InstantReadoutSource::Status Status;

void setUp() {}
void tearDown() {}

namespace {

uint32_t randomState = 1;
uint32_t randomNumber() {  // xorshift: sempre la stessa sequenza
  randomState ^= randomState << 13;
  randomState ^= randomState >> 17;
  randomState ^= randomState << 5;
  return randomState;
}

template <size_t N>
Outcome read(const uint8_t (&data)[N], PowerReading& out, const char* hex = kKey) {
  InstantKey key;
  TEST_ASSERT_TRUE(key.parse(hex));
  Advertisement a;
  const Outcome parsed = parseAdvertisement(data, N, a);
  return parsed == Outcome::Ok ? decode(a, key, 5000, out) : parsed;
}

#define EXPECT(expected, value)                     \
  do {                                              \
    TEST_ASSERT_TRUE((value).known());              \
    TEST_ASSERT_EQUAL_INT32(expected, (value).amount); \
  } while (0)
#define EXPECT_UNKNOWN(value) TEST_ASSERT_FALSE((value).known())

void toHex(const uint8_t* bytes, char* out) {
  for (int i = 0; i < 16; ++i) snprintf(out + 2 * i, 3, "%02x", bytes[i]);
}

// Crea un annuncio cifrato partendo dal testo in chiaro (CTR e' simmetrico).
size_t build(const char* hex, uint8_t type, uint16_t counter, const uint8_t* plain, size_t length, uint8_t* out) {
  InstantKey key;
  TEST_ASSERT_TRUE(key.parse(hex));
  char first[3] = {hex[0], hex[1], 0};
  unsigned check;
  sscanf(first, "%x", &check);
  const uint8_t head[10] = {0xE1, 0x02, 0x10, 0x00, 0x89, 0xA3, type, static_cast<uint8_t>(counter),
                            static_cast<uint8_t>(counter >> 8), static_cast<uint8_t>(check)};
  memcpy(out, head, 10);
  decryptRecord(key, counter, plain, length, out + 10);
  return 10 + length;
}

}  // namespace

// --- Cifratura -----------------------------------------------------------------------

void test_aes_official_examples() {
  uint8_t key[16], in[16], out[16];
  for (int i = 0; i < 16; ++i) { key[i] = static_cast<uint8_t>(i); in[i] = static_cast<uint8_t>(i * 0x11); }
  aes128EncryptBlock(key, in, out);  // FIPS-197, appendice C.1
  const uint8_t fips[16] = {0x69, 0xc4, 0xe0, 0xd8, 0x6a, 0x7b, 0x04, 0x30, 0xd8, 0xcd, 0xb7, 0x80, 0x70, 0xb4, 0xc5, 0x5a};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(fips, out, 16);

  const uint8_t nistKey[16] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0xd2, 0xa6, 0xab, 0xf7, 0x15, 0x88, 0x09, 0xcf, 0x4f, 0x3c};
  for (int i = 0; i < 16; ++i) in[i] = static_cast<uint8_t>(0xf0 + i);
  aes128EncryptBlock(nistKey, in, out);  // SP 800-38A F.5.1, primo blocco CTR
  const uint8_t nist[16] = {0xec, 0x8c, 0xdf, 0x73, 0x98, 0x60, 0x7c, 0xb0, 0xf2, 0xd2, 0x16, 0x75, 0xea, 0x9e, 0xa1, 0xe4};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(nist, out, 16);
}

void test_key_parsing() {
  InstantKey key;
  TEST_ASSERT_FALSE(key.isSet());
  TEST_ASSERT_FALSE(key.mayMatch(0));  // senza chiave nulla corrisponde
  const char* bad[] = {"", "00", "00112233445566778899aabbccddeef", "00112233445566778899aabbccddeeff0",
                       "00112233445566778899aabbccddeefg", " 0112233445566778899aabbccddeeff"};
  for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) TEST_ASSERT_FALSE(key.parse(bad[i]));
  TEST_ASSERT_FALSE(key.parse(nullptr));
  TEST_ASSERT_TRUE(key.parse("AB112233445566778899AABBCCDDEEFF"));
  TEST_ASSERT_TRUE(key.mayMatch(0xAB));
  TEST_ASSERT_FALSE(key.parse("zz"));  // un errore non perde quella buona
  TEST_ASSERT_TRUE(key.mayMatch(0xAB));
  key.clear();
  TEST_ASSERT_FALSE(key.isSet());
}

// --- SmartShunt e BMV ----------------------------------------------------------------

void test_shunt_discharge() {
  PowerReading r;
  TEST_ASSERT_EQUAL(Outcome::Ok, read(kShuntDischarge, r));
  TEST_ASSERT_EQUAL(SourceKind::BatteryMonitor, r.kind);
  TEST_ASSERT_EQUAL(Protocol::VictronInstantReadout, r.protocol);
  TEST_ASSERT_EQUAL(Confidence::Documented, r.confidence);
  EXPECT(13280, r.voltageMv);
  EXPECT(-12345, r.currentMa);
  EXPECT(-163941, r.powerMw);
  TEST_ASSERT_EQUAL(Origin::Calculated, r.powerMw.origin);
  EXPECT(870, r.socPermille);
  TEST_ASSERT_EQUAL(Origin::Estimated, r.socPermille.origin);
  EXPECT(41600, r.consumedMah);
  EXPECT(1353, r.remainingMinutes);
  EXPECT_UNKNOWN(r.starterVoltageMv);
  EXPECT_UNKNOWN(r.temperatureDeciC);
  TEST_ASSERT_FALSE(r.stageReported);  // uno shunt non ha uno stato di carica
  TEST_ASSERT_EQUAL_UINT32(1500, r.ageMs(6500));
}

void test_shunt_auxiliary_input() {
  PowerReading r;
  TEST_ASSERT_EQUAL(Outcome::Ok, read(kShuntCharge, r));
  EXPECT(28750, r.currentMa);
  EXPECT(12620, r.starterVoltageMv);
  EXPECT_UNKNOWN(r.midpointVoltageMv);
  EXPECT_UNKNOWN(r.remainingMinutes);
  TEST_ASSERT_EQUAL(Outcome::Ok, read(kShuntMidpoint, r));
  EXPECT(13110, r.midpointVoltageMv);
  EXPECT(0, r.currentMa);  // zero misurato, non sconosciuto
  EXPECT(1000, r.socPermille);
  TEST_ASSERT_EQUAL(Outcome::Ok, read(kShuntAlarm, r));
  EXPECT(215, r.temperatureDeciC);
  TEST_ASSERT_EQUAL_HEX16(0x0005, r.alarmBits);
  TEST_ASSERT_EQUAL_STRING("TENSIONE BASSA", alarmText(0));
  TEST_ASSERT_EQUAL_STRING("CARICA BASSA", alarmText(2));
  TEST_ASSERT_NULL(alarmText(14));
}

void test_minus_one_milliamp() {
  // In questo formato -1 mA e "non disponibile" hanno gli stessi bit: vince il secondo.
  PowerReading r;
  TEST_ASSERT_EQUAL(Outcome::Ok, read(kShuntAlarm, r));
  EXPECT_UNKNOWN(r.currentMa);
  EXPECT_UNKNOWN(r.powerMw);
}

void test_unavailable_is_not_zero() {
  PowerReading r = PowerReading();
  r.kind = SourceKind::SolarCharger;
  // Senza tensione ne' stato non c'e' nulla da mostrare, e out non cambia.
  TEST_ASSERT_EQUAL(Outcome::Implausible, read(kShuntUnavailable, r));
  TEST_ASSERT_EQUAL(SourceKind::SolarCharger, r.kind);
}

// --- Orion-Tr Smart --------------------------------------------------------------------

void test_orion_charging() {
  PowerReading r;
  TEST_ASSERT_EQUAL(Outcome::Ok, read(kOrionBulk, r));
  TEST_ASSERT_EQUAL(SourceKind::DcDcCharger, r.kind);
  EXPECT(14120, r.inputVoltageMv);
  EXPECT(13950, r.voltageMv);
  TEST_ASSERT_EQUAL(ChargeStage::Bulk, r.stage);
  TEST_ASSERT_TRUE(r.errorReported);
  TEST_ASSERT_EQUAL_UINT8(0, r.errorCode);
  // Il formato non trasporta correnti: non si inventano, nemmeno dai 30 A di targa.
  EXPECT_UNKNOWN(r.currentMa);
  EXPECT_UNKNOWN(r.powerMw);
  EXPECT_UNKNOWN(r.inputPowerMw);
  EXPECT_UNKNOWN(r.socPermille);
}

void test_orion_off() {
  PowerReading r;
  TEST_ASSERT_EQUAL(Outcome::Ok, read(kOrionOff, r));
  EXPECT(12740, r.inputVoltageMv);
  EXPECT_UNKNOWN(r.voltageMv);
  TEST_ASSERT_EQUAL(ChargeStage::Off, r.stage);
  TEST_ASSERT_EQUAL_HEX32(0x81, r.offReasonBits);
  TEST_ASSERT_EQUAL_STRING("NESSUNA ALIMENTAZIONE", offReasonText(0));
  TEST_ASSERT_EQUAL_STRING("MOTORE SPENTO", offReasonText(7));
  TEST_ASSERT_NULL(offReasonText(31));
}

void test_orion_error_and_unknown_codes() {
  PowerReading r;
  TEST_ASSERT_EQUAL(Outcome::Ok, read(kOrionError, r));
  TEST_ASSERT_EQUAL(ChargeStage::Fault, r.stage);
  TEST_ASSERT_EQUAL_UINT8(17, r.errorCode);
  TEST_ASSERT_EQUAL(Outcome::Ok, read(kOrionNewState, r));
  TEST_ASSERT_TRUE(r.stageReported);
  TEST_ASSERT_EQUAL(ChargeStage::Unknown, r.stage);
  TEST_ASSERT_EQUAL_UINT8(100, r.stageCode);  // il codice originale resta
  TEST_ASSERT_FALSE(r.errorReported);
  EXPECT_UNKNOWN(r.inputVoltageMv);
}

// --- Estensioni -------------------------------------------------------------------------

void test_solar() {
  PowerReading r;
  TEST_ASSERT_EQUAL(Outcome::Ok, read(kSolar, r));
  EXPECT(13600, r.voltageMv);
  EXPECT(8400, r.currentMa);
  EXPECT(114240, r.powerMw);
  EXPECT(118000, r.inputPowerMw);
  EXPECT(1230, r.yieldTodayWh);
  EXPECT(2500, r.loadCurrentMa);
  TEST_ASSERT_EQUAL(ChargeStage::Absorption, r.stage);
  TEST_ASSERT_EQUAL(Outcome::Ok, read(kSolarNight, r));
  EXPECT(-600, r.currentMa);
  EXPECT(0, r.inputPowerMw);
  EXPECT_UNKNOWN(r.loadCurrentMa);
}

void test_ac_charger_is_provisional() {
  PowerReading r;
  TEST_ASSERT_EQUAL(Outcome::Ok, read(kAcCharger, r));
  TEST_ASSERT_EQUAL(Confidence::Provisional, r.confidence);
  EXPECT(13500, r.voltageMv);
  EXPECT(3100, r.currentMa);
  EXPECT(210, r.temperatureDeciC);
  TEST_ASSERT_EQUAL(ChargeStage::Float, r.stage);
}

// --- Dati rovinati, estranei, ostili ------------------------------------------------------

void test_foreign_advertisements() {
  PowerReading r;
  uint8_t copy[sizeof(kOrionBulk)];
  memcpy(copy, kOrionBulk, sizeof(copy));
  copy[0] = 0x4C;
  TEST_ASSERT_EQUAL(Outcome::NotInstantReadout, read(copy, r));
  memcpy(copy, kOrionBulk, sizeof(copy));
  copy[2] = 0x02;  // VE.Smart Networking
  TEST_ASSERT_EQUAL(Outcome::NotInstantReadout, read(copy, r));
  memcpy(copy, kOrionBulk, sizeof(copy));
  copy[6] = 0x0F;  // Orion XS: non documentato nel PDF del 2022
  TEST_ASSERT_EQUAL(Outcome::UnsupportedRecord, read(copy, r));
  memcpy(copy, kOrionBulk, sizeof(copy));
  copy[3] = 0x77;  // byte dal significato ignoto: non deve contare
  TEST_ASSERT_EQUAL(Outcome::Ok, read(copy, r));
}

void test_truncated_records() {
  InstantKey key;
  key.parse(kKey);
  for (size_t length = 0; length <= sizeof(kShuntDischarge); ++length) {
    Advertisement a;
    const Outcome parsed = parseAdvertisement(kShuntDischarge, length, a);
    if (length <= 10) {
      TEST_ASSERT_EQUAL(Outcome::TooShort, parsed);
      continue;
    }
    PowerReading r;
    const Outcome outcome = decode(a, key, 0, r);
    if (length < 14) {
      TEST_ASSERT_EQUAL(Outcome::Implausible, outcome);  // manca la tensione
      continue;
    }
    TEST_ASSERT_EQUAL(Outcome::Ok, outcome);
    EXPECT(13280, r.voltageMv);
    TEST_ASSERT_EQUAL(length >= 21, r.currentMa.known());
    TEST_ASSERT_EQUAL(length >= 25, r.socPermille.known());
  }
}

void test_longer_record_from_the_future() {
  uint8_t longer[40];
  memset(longer, 0xA5, sizeof(longer));
  memcpy(longer, kOrionBulk, sizeof(kOrionBulk));
  PowerReading r;
  TEST_ASSERT_EQUAL(Outcome::Ok, read(longer, r));
  EXPECT(14120, r.inputVoltageMv);
}

void test_wrong_key() {
  PowerReading r;
  TEST_ASSERT_EQUAL(Outcome::KeyMismatch, read(kOrionBulk, r, "ff112233445566778899aabbccddeeff"));
  Advertisement a;
  parseAdvertisement(kOrionBulk, sizeof(kOrionBulk), a);
  TEST_ASSERT_EQUAL(Outcome::NoKey, decode(a, InstantKey(), 0, r));
}

void test_random_bytes() {
  InstantReadoutSource source;
  source.setKey(kKey);
  for (int i = 0; i < 200000; ++i) {
    uint8_t data[40];
    const size_t length = randomNumber() % sizeof(data);
    for (size_t k = 0; k < length; ++k) data[k] = static_cast<uint8_t>(randomNumber());
    if (length > 9 && i % 4) {  // spesso con un'intestazione valida
      const uint8_t types[] = {1, 2, 4, 8};
      data[0] = 0xE1; data[1] = 0x02; data[2] = 0x10; data[6] = types[randomNumber() % 4]; data[9] = 0x00;
    }
    source.onAdvertisement(data, length, static_cast<uint32_t>(i));
    source.status(static_cast<uint32_t>(i));
  }
}

// --- Nel tempo ------------------------------------------------------------------------------

void feedOrion(InstantReadoutSource& source, uint16_t counter, uint32_t nowMs, uint8_t inputLow = 0x84) {
  const uint8_t plain[10] = {3, 0, inputLow, 0x05, 0x73, 0x05, 0, 0, 0, 0};
  uint8_t data[32];
  source.onAdvertisement(data, build(kKey, 4, counter, plain, sizeof(plain), data), nowMs);
}

void test_needs_confirmation_then_ages() {
  InstantReadoutSource source;
  TEST_ASSERT_EQUAL(Status::NoKey, source.status(0));
  TEST_ASSERT_TRUE(source.setKey(kKey));
  TEST_ASSERT_EQUAL(Status::Waiting, source.status(0));
  feedOrion(source, 1, 1000);
  feedOrion(source, 2, 2000);
  TEST_ASSERT_EQUAL(Status::Confirming, source.status(2000));
  TEST_ASSERT_NULL(source.reading());
  feedOrion(source, 3, 3000);
  TEST_ASSERT_EQUAL(Status::Fresh, source.status(3000));
  EXPECT(14120, source.reading()->inputVoltageMv);
  TEST_ASSERT_EQUAL(Status::Fresh, source.status(13000));
  TEST_ASSERT_EQUAL(Status::Stale, source.status(13001));
  TEST_ASSERT_NOT_NULL(source.reading());  // resta leggibile, dichiarata vecchia
}

void test_retransmission_does_not_refresh() {
  InstantReadoutSource source;
  source.setKey(kKey);
  for (uint32_t t = 0; t < 60000; t += 200) feedOrion(source, 1, t);
  TEST_ASSERT_EQUAL(Status::Confirming, source.status(60000));  // un solo annuncio, ripetuto
  feedOrion(source, 2, 60000);
  feedOrion(source, 3, 61000);
  for (uint32_t t = 61000; t < 90000; t += 200) feedOrion(source, 3, t);
  TEST_ASSERT_EQUAL(Status::Stale, source.status(90000));
  TEST_ASSERT_EQUAL_UINT32(29000, source.reading()->ageMs(90000));
}

void test_clock_and_counter_wrap() {
  InstantReadoutSource source;
  source.setKey(kKey);
  feedOrion(source, 0xFFFE, 0xFFFFF000u);
  feedOrion(source, 0xFFFF, 0xFFFFF800u);
  feedOrion(source, 0x0000, 0x00000100u);
  TEST_ASSERT_EQUAL(Status::Fresh, source.status(0x00000200u));
  TEST_ASSERT_EQUAL_UINT32(0x100, source.reading()->ageMs(0x200));
}

void test_forged_advertisement_does_not_erase_anything() {
  InstantReadoutSource source;
  source.setKey(kKey);
  for (uint16_t i = 1; i <= 3; ++i) feedOrion(source, i, i * 1000u);
  uint8_t forged[sizeof(kOrionBulk)];
  memcpy(forged, kOrionBulk, sizeof(forged));
  forged[9] = 0x99;
  TEST_ASSERT_EQUAL(Outcome::KeyMismatch, source.onAdvertisement(forged, sizeof(forged), 3500));
  TEST_ASSERT_EQUAL(Status::Fresh, source.status(3500));
  TEST_ASSERT_EQUAL(Status::WrongKey, source.status(20000));  // solo se quelli buoni non arrivano piu'
  feedOrion(source, 4, 20500);
  TEST_ASSERT_EQUAL(Status::Fresh, source.status(20500));
}

void test_changing_key_forgets_old_reading() {
  InstantReadoutSource source;
  source.setKey(kKey);
  for (uint16_t i = 1; i <= 3; ++i) feedOrion(source, i, i * 1000u);
  TEST_ASSERT_FALSE(source.setKey("errata"));
  TEST_ASSERT_NOT_NULL(source.reading());
  source.forgetKey();
  TEST_ASSERT_EQUAL(Status::NoKey, source.status(3000));
  TEST_ASSERT_NULL(source.reading());
}

// Chiave copiata male dopo il primo byte: il controllo di Victron non se ne accorge.
void test_mistyped_key_is_not_shown_as_real() {
  const int kTrials = 5000;
  const int kMessages = 60;
  const uint8_t shunt[15] = {0x49, 0x05, 0x30, 0x05, 0, 0, 0, 0, 0x03, 0x00, 0x3f, 0xff, 0xa0, 0x61, 0xd9};
  const uint8_t orion[10] = {3, 0, 0x84, 0x05, 0x73, 0x05, 0, 0, 0, 0};
  int shown[2] = {0, 0};
  int suspect[2] = {0, 0};
  for (int type = 0; type < 2; ++type) {
    for (int trial = 0; trial < kTrials; ++trial) {
      uint8_t bytes[16];
      for (int i = 0; i < 16; ++i) bytes[i] = static_cast<uint8_t>(randomNumber() >> 8);
      char real[33], typed[33];
      toHex(bytes, real);
      bytes[1 + randomNumber() % 15] ^= static_cast<uint8_t>(1 + randomNumber() % 255);
      toHex(bytes, typed);
      InstantReadoutSource source;
      source.setKey(typed);
      bool seen = false;
      for (uint16_t n = 0; n < kMessages; ++n) {
        uint8_t data[32];
        const size_t length = type ? build(real, 4, n, orion, sizeof(orion), data) : build(real, 2, n, shunt, sizeof(shunt), data);
        source.onAdvertisement(data, length, n * 1000u);
        seen = seen || source.reading() != nullptr;
      }
      shown[type] += seen;
      suspect[type] += source.status(kMessages * 1000u) == Status::SuspectKey;
    }
  }
  printf("Chiave errata, %d prove da %d annunci: valori mostrati shunt %d, Orion %d; segnalata alla fine shunt %d, Orion %d\n",
         kTrials, kMessages, shown[0], shown[1], suspect[0], suspect[1]);
  for (int type = 0; type < 2; ++type) {
    TEST_ASSERT_LESS_THAN_INT(kTrials / 1000, shown[type]);
    TEST_ASSERT_GREATER_THAN_INT(kTrials * 99 / 100, suspect[type]);
  }
}

void test_texts_reveal_nothing() {
  // I soli testi pensati per i log sono fissi: niente chiavi, indirizzi o contatori.
  for (int i = 0; i <= static_cast<int>(Outcome::Implausible); ++i) {
    TEST_ASSERT_NULL(strpbrk(toString(static_cast<Outcome>(i)), "0123456789:"));
  }
  for (int i = 0; i <= static_cast<int>(Status::Stale); ++i) {
    TEST_ASSERT_NULL(strpbrk(toString(static_cast<Status>(i)), "0123456789:?"));
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_aes_official_examples);
  RUN_TEST(test_key_parsing);
  RUN_TEST(test_shunt_discharge);
  RUN_TEST(test_shunt_auxiliary_input);
  RUN_TEST(test_minus_one_milliamp);
  RUN_TEST(test_unavailable_is_not_zero);
  RUN_TEST(test_orion_charging);
  RUN_TEST(test_orion_off);
  RUN_TEST(test_orion_error_and_unknown_codes);
  RUN_TEST(test_solar);
  RUN_TEST(test_ac_charger_is_provisional);
  RUN_TEST(test_foreign_advertisements);
  RUN_TEST(test_truncated_records);
  RUN_TEST(test_longer_record_from_the_future);
  RUN_TEST(test_wrong_key);
  RUN_TEST(test_random_bytes);
  RUN_TEST(test_needs_confirmation_then_ages);
  RUN_TEST(test_retransmission_does_not_refresh);
  RUN_TEST(test_clock_and_counter_wrap);
  RUN_TEST(test_forged_advertisement_does_not_erase_anything);
  RUN_TEST(test_changing_key_forgets_old_reading);
  RUN_TEST(test_mistyped_key_is_not_shown_as_real);
  RUN_TEST(test_texts_reveal_nothing);
  return UNITY_END();
}
