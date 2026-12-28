// Pagina, menu e log Victron. Annunci e chiavi INVENTATI.
#include <SyntheticAdvert.h>
#include <VictronWatch.h>
#include <string.h>
#include <unity.h>

#include "VictronMenu.h"
#include "VictronPage.h"

using namespace victron;

namespace {

struct MemoryKeys : public KeyStorage {
  bool present[kSlotCount];
  bool working;
  int writes;
  MemoryKeys() : present(), working(true), writes(0) {}
  bool load(Slot, uint8_t (&)[kKeySize]) override { return false; }
  bool save(Slot s, const uint8_t (&)[kKeySize]) override {
    ++writes;
    return working && (present[static_cast<int>(s)] = true);
  }
  bool remove(Slot s) override {
    present[static_cast<int>(s)] = false;
    return working;
  }
};

struct Fixture {
  MemoryKeys keys;
  VictronWatch watch;
  VictronMenu menu;
  VictronPageView page;
  Fixture() : watch(keys), menu(watch) {}
  void hear(const SyntheticAdvert& a, uint32_t now) { watch.onAdvertisement(a.data[6], a.data, a.length, now); }
  const VictronBlock& block(Slot slot, uint32_t now) {
    buildVictronPage(watch, now, page);
    return page.blocks[static_cast<int>(slot)];
  }
  void openReceiving(bool orion = false) {
    menu.start();
    if (orion) menu.pressC();
    menu.pressB();
    menu.pressC();
  }
};

void assertNoKey(const char* text) {
  TEST_ASSERT_NULL(strstr(text, "0011"));
  TEST_ASSERT_NULL(strstr(text, "eeff"));
}

}  // namespace

void setUp() {}
void tearDown() {}

void test_page_without_keys() {
  Fixture f;
  TEST_ASSERT_EQUAL_STRING("CHIAVE ASSENTE", f.block(Slot::Shunt, 0).status);
  TEST_ASSERT_EQUAL_STRING("", f.page.blocks[0].values);
  TEST_ASSERT_EQUAL_STRING("SENZA CHIAVI", f.page.header.title);
  TEST_ASSERT_FALSE(f.page.hasData);
}

void test_page_values() {
  Fixture f;
  f.watch.setKey(Slot::Shunt, kFakeKey);
  f.watch.setKey(Slot::Orion, kFakeKey);
  buildVictronPage(f.watch, 0, f.page);
  TEST_ASSERT_EQUAL_STRING("IN ASCOLTO", f.page.header.title);
  for (uint16_t i = 0; i < 3; ++i) {
    f.hear(shuntAdvert(kFakeKey, i), 1000);
    f.hear(orionAdvert(kFakeKey, i), 2000);
  }
  TEST_ASSERT_EQUAL_STRING("87.0%  13.28 V", f.block(Slot::Shunt, 3000).values);
  TEST_ASSERT_EQUAL_STRING("-12.3 A  -164 W", f.page.blocks[0].detail);
  TEST_ASSERT_EQUAL_STRING("14.12 > 13.95 V", f.page.blocks[1].values);
  TEST_ASSERT_EQUAL_STRING("CARICA: BULK", f.page.blocks[1].detail);
  TEST_ASSERT_EQUAL_STRING("VICTRON", f.page.header.title);
  TEST_ASSERT_EQUAL_UINT32(1000, f.page.dataMs);  // il piu' vecchio dei due
  TEST_ASSERT_TRUE(f.block(Slot::Shunt, 21500).dim);
  TEST_ASSERT_EQUAL_STRING("DATI VECCHI", f.page.header.title);
}

void test_page_problems() {
  Fixture f;
  f.watch.setKey(Slot::Shunt, kFakeKey);
  f.watch.setKey(Slot::Orion, kFakeKey);
  for (uint16_t i = 0; i < 3; ++i) {
    f.hear(shuntAdvert(kFakeKey, i, 1105, -1, 0x3FF, 1), 0);  // corrente e carica non disponibili, tensione bassa
    f.hear(orionAdvert(kFakeKey, i, 0, 0, 0x7FFF, 0x80), 0);  // motore spento
  }
  TEST_ASSERT_EQUAL_STRING("--%  11.05 V", f.block(Slot::Shunt, 10).values);
  TEST_ASSERT_EQUAL_STRING("TENSIONE BASSA", f.page.blocks[0].detail);
  TEST_ASSERT_TRUE(f.page.blocks[0].health == Health::Bad);
  TEST_ASSERT_EQUAL_STRING("14.12 > -- V", f.page.blocks[1].values);
  TEST_ASSERT_EQUAL_STRING("MOTORE SPENTO", f.page.blocks[1].detail);
  for (uint16_t i = 3; i < 6; ++i) f.hear(orionAdvert(kFakeKey, i, 2, 17), 0);
  TEST_ASSERT_EQUAL_STRING("ERRORE 17", f.block(Slot::Orion, 10).detail);
}

void test_log_has_values_but_no_key() {
  Fixture f;
  char text[128];
  TEST_ASSERT_FALSE(victronLogLine(f.watch, Slot::Shunt, text, sizeof(text)));
  f.watch.setKey(Slot::Shunt, kFakeKey);
  for (uint16_t i = 0; i < 3; ++i) f.hear(shuntAdvert(kFakeKey, i), 0);
  TEST_ASSERT_TRUE(victronLogLine(f.watch, Slot::Shunt, text, sizeof(text)));
  TEST_ASSERT_EQUAL_STRING("SmartShunt: SOC 87.0%  13.28 V  -12.345 A  consumati 41.6 Ah  allarmi 0x0000", text);
  assertNoKey(text);
}

void test_key_only_when_asked() {
  Fixture f;
  char line[64] = "VKEY 00112233445566778899aabbccddeeff";
  TEST_ASSERT_TRUE(f.menu.onLine(line) == VictronMenu::Line::Ignored);
  TEST_ASSERT_EQUAL(0, f.keys.writes);
  TEST_ASSERT_EQUAL_STRING("", line);  // cancellata anche se rifiutata
  f.menu.start();
  f.menu.pressB();  // avviso: non ancora
  strcpy(line, "VKEY 00112233445566778899aabbccddeeff");
  TEST_ASSERT_TRUE(f.menu.onLine(line) == VictronMenu::Line::Ignored);
  f.menu.pressC();
  TEST_ASSERT_TRUE(f.menu.receiving());
  strcpy(line, "qualcos'altro");
  TEST_ASSERT_TRUE(f.menu.onLine(line) == VictronMenu::Line::Ignored);
  strcpy(line, "VKEY 0011");
  TEST_ASSERT_TRUE(f.menu.onLine(line) == VictronMenu::Line::Invalid);
  TEST_ASSERT_TRUE(f.menu.receiving());  // si puo' riprovare
  strcpy(line, "VKEY 00112233445566778899aabbccddeeff");
  TEST_ASSERT_TRUE(f.menu.onLine(line) == VictronMenu::Line::Saved);
  for (size_t i = 0; i < 37; ++i) TEST_ASSERT_EQUAL(0, line[i]);
  TEST_ASSERT_TRUE(f.watch.hasKey(Slot::Shunt));
  TEST_ASSERT_FALSE(f.menu.receiving());
}

void test_key_goes_to_the_chosen_device() {
  Fixture f;
  f.openReceiving(true);
  char line[64] = "VKEY 00112233445566778899aabbccddeeff";
  TEST_ASSERT_TRUE(f.menu.onLine(line) == VictronMenu::Line::Saved);
  TEST_ASSERT_TRUE(f.watch.hasKey(Slot::Orion));
  TEST_ASSERT_FALSE(f.watch.hasKey(Slot::Shunt));
}

void test_storage_failure_is_shown() {
  Fixture f;
  f.keys.working = false;
  f.openReceiving();
  char line[64] = "VKEY 00112233445566778899aabbccddeeff";
  TEST_ASSERT_TRUE(f.menu.onLine(line) == VictronMenu::Line::NotSaved);
  MenuView view;
  f.menu.view(view);
  TEST_ASSERT_EQUAL_STRING("NON SALVATA", view.title);
}

void test_forget_needs_a_second_yes() {
  Fixture f;
  MenuView view;
  f.menu.start();
  f.menu.view(view);
  TEST_ASSERT_EQUAL(3, view.lineCount);  // senza chiavi non c'e' nulla da dimenticare
  f.menu.close();
  f.watch.setKey(Slot::Shunt, kFakeKey);
  f.menu.start();
  f.menu.pressC();
  f.menu.pressC();
  f.menu.pressB();
  f.menu.view(view);
  TEST_ASSERT_EQUAL_STRING("DIMENTICO LE CHIAVI?", view.title);
  f.menu.pressB();  // "No" e' gia' scelto
  TEST_ASSERT_TRUE(f.watch.hasKeys());
  f.menu.start();
  f.menu.pressA();
  f.menu.pressA();
  f.menu.pressB();
  f.menu.pressC();
  f.menu.pressB();
  TEST_ASSERT_FALSE(f.watch.hasKeys());
  f.menu.view(view);
  TEST_ASSERT_EQUAL_STRING("CHIAVI DIMENTICATE", view.title);
  f.menu.pressB();
  TEST_ASSERT_FALSE(f.menu.open());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_page_without_keys);
  RUN_TEST(test_page_values);
  RUN_TEST(test_page_problems);
  RUN_TEST(test_log_has_values_but_no_key);
  RUN_TEST(test_key_only_when_asked);
  RUN_TEST(test_key_goes_to_the_chosen_device);
  RUN_TEST(test_storage_failure_is_shown);
  RUN_TEST(test_forget_needs_a_second_yes);
  return UNITY_END();
}
