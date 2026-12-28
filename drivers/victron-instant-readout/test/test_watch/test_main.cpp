// Due apparecchi, due chiavi, altri Victron intorno. Annunci e chiavi INVENTATI.
#include <SyntheticAdvert.h>
#include <VictronWatch.h>
#include <string.h>
#include <unity.h>

using namespace victron;
typedef VictronWatch::Status Status;

namespace {

const char kOther[] = "00aa223344556677" "8899aabbccddee00";  // stesso primo byte, tutto il resto diverso
const char kForeign[] = "42112233445566778899aabbccddeeff";
const uint64_t kMine = 0xC00000000001ull, kNeighbour = 0xC00000000002ull;

struct MemoryKeys : public KeyStorage {
  uint8_t keys[kSlotCount][kKeySize];
  bool present[kSlotCount];
  bool working;
  MemoryKeys() : keys(), present(), working(true) {}
  bool load(Slot s, uint8_t (&key)[kKeySize]) override {
    if (present[static_cast<int>(s)]) memcpy(key, keys[static_cast<int>(s)], kKeySize);
    return present[static_cast<int>(s)];
  }
  bool save(Slot s, const uint8_t (&key)[kKeySize]) override {
    if (!working) return false;
    memcpy(keys[static_cast<int>(s)], key, kKeySize);
    return present[static_cast<int>(s)] = true;
  }
  bool remove(Slot s) override {
    if (working) present[static_cast<int>(s)] = false;
    return working;
  }
};

void hear(VictronWatch& watch, uint64_t from, const SyntheticAdvert& a, uint32_t nowMs) {
  watch.onAdvertisement(from, a.data, a.length, nowMs);
}

#define ASSERT_STATUS(expected, watch, slot, now) \
  TEST_ASSERT_EQUAL_STRING(toString(Status::expected), toString((watch).status(slot, now)))

}  // namespace

void setUp() {}
void tearDown() {}

void test_without_keys_nothing_is_shown() {
  MemoryKeys keys;
  VictronWatch watch(keys);
  watch.begin();
  for (uint16_t i = 0; i < 10; ++i) hear(watch, kMine, shuntAdvert(kFakeKey, i), i * 1000);
  TEST_ASSERT_FALSE(watch.hasKeys());
  ASSERT_STATUS(NoKey, watch, Slot::Shunt, 10000);
  TEST_ASSERT_NULL(watch.reading(Slot::Shunt));
  TEST_ASSERT_EQUAL_UINT32(10, watch.heard());
}

void test_both_devices_side_by_side() {
  MemoryKeys keys;
  VictronWatch watch(keys);
  watch.begin();
  TEST_ASSERT_EQUAL(VictronWatch::KeyResult::Saved, watch.setKey(Slot::Shunt, kFakeKey));
  TEST_ASSERT_EQUAL(VictronWatch::KeyResult::Saved, watch.setKey(Slot::Orion, kForeign));
  ASSERT_STATUS(NotHeard, watch, Slot::Shunt, 0);
  for (uint16_t i = 0; i < 3; ++i) {
    TEST_ASSERT_NULL(watch.reading(Slot::Shunt));
    hear(watch, kMine, shuntAdvert(kFakeKey, i), 1000 + i);
    hear(watch, kNeighbour, orionAdvert(kForeign, i), 1000 + i);
  }
  ASSERT_STATUS(Fresh, watch, Slot::Shunt, 2000);
  ASSERT_STATUS(Fresh, watch, Slot::Orion, 2000);
  TEST_ASSERT_EQUAL_INT32(13280, watch.reading(Slot::Shunt)->voltageMv.amount);
  TEST_ASSERT_EQUAL_INT32(14120, watch.reading(Slot::Orion)->inputVoltageMv.amount);
  TEST_ASSERT_FALSE(watch.reading(Slot::Orion)->currentMa.known());
  ASSERT_STATUS(Stale, watch, Slot::Shunt, 60000);
}

void test_keys_survive_restart_and_can_be_forgotten() {
  MemoryKeys keys;
  {
    VictronWatch before(keys);
    TEST_ASSERT_EQUAL(VictronWatch::KeyResult::Saved, before.setKey(Slot::Shunt, kFakeKey));
  }
  VictronWatch watch(keys);
  watch.begin();
  TEST_ASSERT_TRUE(watch.hasKey(Slot::Shunt));
  TEST_ASSERT_FALSE(watch.hasKey(Slot::Orion));
  for (uint16_t i = 0; i < 3; ++i) hear(watch, kMine, shuntAdvert(kFakeKey, i), i);
  ASSERT_STATUS(Fresh, watch, Slot::Shunt, 10);
  TEST_ASSERT_TRUE(watch.forgetKeys());
  TEST_ASSERT_FALSE(watch.hasKeys());
  TEST_ASSERT_NULL(watch.reading(Slot::Shunt));
  VictronWatch after(keys);
  after.begin();
  TEST_ASSERT_FALSE(after.hasKeys());
}

void test_storage_failures_are_reported() {
  MemoryKeys keys;
  VictronWatch watch(keys);
  TEST_ASSERT_EQUAL(VictronWatch::KeyResult::Invalid, watch.setKey(Slot::Shunt, "0011"));
  keys.working = false;
  TEST_ASSERT_EQUAL(VictronWatch::KeyResult::NotSaved, watch.setKey(Slot::Shunt, kFakeKey));
  TEST_ASSERT_FALSE(watch.hasKeys());
  TEST_ASSERT_FALSE(watch.forgetKeys());
}

void test_neighbours_do_not_interfere() {
  MemoryKeys keys;
  VictronWatch watch(keys);
  watch.setKey(Slot::Shunt, kFakeKey);
  hear(watch, kNeighbour, shuntAdvert(kForeign, 1), 100);
  ASSERT_STATUS(OtherKey, watch, Slot::Shunt, 200);
  // Un altro tipo di apparecchio non conta.
  VictronWatch fresh(keys);
  fresh.begin();
  hear(fresh, kNeighbour, orionAdvert(kFakeKey, 1), 100);
  ASSERT_STATUS(NotHeard, fresh, Slot::Shunt, 200);
  // Stesso primo byte: il mio, gia' riconosciuto, non viene scalzato.
  for (uint16_t i = 0; i < 40; ++i) {
    hear(watch, kMine, shuntAdvert(kFakeKey, i), 1000u + i * 100u);
    hear(watch, kNeighbour, shuntAdvert(kOther, i, 1200, 5000, 100), 1050u + i * 100u);
    if (i >= 2) TEST_ASSERT_EQUAL_INT32(13280, watch.reading(Slot::Shunt)->voltageMv.amount);
  }
  ASSERT_STATUS(Fresh, watch, Slot::Shunt, 5000);
}

// Il vicino con lo stesso primo byte arriva per primo: non deve bloccare il mio per sempre.
void test_wrong_candidate_is_replaced() {
  MemoryKeys keys;
  VictronWatch watch(keys);
  watch.setKey(Slot::Shunt, kFakeKey);
  uint32_t now = 0;
  uint16_t i = 0;
  for (; i < 300 && watch.status(Slot::Shunt, now) != Status::Fresh; ++i) {
    now += 500;
    hear(watch, kNeighbour, shuntAdvert(kOther, i), now);
    if (i > 20) hear(watch, kMine, shuntAdvert(kFakeKey, i), now + 1);
  }
  ASSERT_STATUS(Fresh, watch, Slot::Shunt, now);
  TEST_ASSERT_EQUAL_INT32(13280, watch.reading(Slot::Shunt)->voltageMv.amount);
}

void test_replaced_device_is_found_again() {
  MemoryKeys keys;
  VictronWatch watch(keys);
  watch.setKey(Slot::Orion, kFakeKey);
  for (uint16_t i = 0; i < 3; ++i) hear(watch, kMine, orionAdvert(kFakeKey, i), i);
  for (uint16_t i = 3; i < 6; ++i) hear(watch, kNeighbour, orionAdvert(kFakeKey, i, 4), 30000u + i);
  ASSERT_STATUS(Stale, watch, Slot::Orion, 31000);  // troppo presto per cambiare
  for (uint16_t i = 6; i < 9; ++i) hear(watch, kNeighbour, orionAdvert(kFakeKey, i, 4), 70000u + i);
  ASSERT_STATUS(Fresh, watch, Slot::Orion, 70100);
  TEST_ASSERT_EQUAL(4, watch.reading(Slot::Orion)->stageCode);
}

void test_key_changed_on_the_device() {
  MemoryKeys keys;
  VictronWatch watch(keys);
  watch.setKey(Slot::Shunt, kFakeKey);
  for (uint16_t i = 0; i < 3; ++i) hear(watch, kMine, shuntAdvert(kFakeKey, i), i);
  for (uint16_t i = 3; i < 30; ++i) hear(watch, kMine, shuntAdvert(kForeign, i), i * 1000u);
  ASSERT_STATUS(OtherKey, watch, Slot::Shunt, 30000);
}

void test_garbage_is_harmless() {
  MemoryKeys keys;
  VictronWatch watch(keys);
  watch.setKey(Slot::Shunt, kFakeKey);
  uint32_t x = 7;
  uint8_t data[31];
  for (int n = 0; n < 50000; ++n) {
    for (size_t i = 0; i < sizeof(data); ++i) {
      x = x * 1664525u + 1013904223u;
      data[i] = static_cast<uint8_t>(x >> 24);
    }
    if (n % 2) { data[0] = 0xE1; data[1] = 0x02; data[2] = 0x10; data[6] = 0x02; data[9] = 0x00; }
    watch.onAdvertisement(x % 5, data, x % 32, static_cast<uint32_t>(n) * 50u);
    TEST_ASSERT_NULL(watch.reading(Slot::Orion));
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_without_keys_nothing_is_shown);
  RUN_TEST(test_both_devices_side_by_side);
  RUN_TEST(test_keys_survive_restart_and_can_be_forgotten);
  RUN_TEST(test_storage_failures_are_reported);
  RUN_TEST(test_neighbours_do_not_interfere);
  RUN_TEST(test_wrong_candidate_is_replaced);
  RUN_TEST(test_replaced_device_is_found_again);
  RUN_TEST(test_key_changed_on_the_device);
  RUN_TEST(test_garbage_is_harmless);
  return UNITY_END();
}
