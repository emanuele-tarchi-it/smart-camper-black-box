#include <string.h>
#include <unity.h>

#include "LinkLogic.h"
#include "UiText.h"

typedef PollScheduler::Action Action;
static const PollScheduler::Timing kTiming = {1500, 3000, 1000, 10000};

void setUp() {}
void tearDown() {}

#define ASSERT_ACTION(expected, actual) \
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Action::expected), static_cast<int>(actual))
#define ASSERT_MATCH(expected, actual) \
  TEST_ASSERT_EQUAL_INT(static_cast<int>(DeviceMatch::expected), static_cast<int>(actual))

void test_match_device() {
  const char* wanted = "DP04S007L4S200A";
  ASSERT_MATCH(Name, matchDevice("DP04S007L4S200A", true, wanted));
  ASSERT_MATCH(Name, matchDevice(" dp04s007l4s200a ", false, wanted));
  ASSERT_MATCH(ServiceOnly, matchDevice("DP04S007L4S100A", true, wanted));
  ASSERT_MATCH(ServiceOnly, matchDevice("", true, wanted));
  ASSERT_MATCH(None, matchDevice("DP04S007L4S200A-2", false, wanted));
  ASSERT_MATCH(None, matchDevice("TV", false, wanted));
  ASSERT_MATCH(None, matchDevice("", false, ""));
  ASSERT_MATCH(ServiceOnly, matchDevice("X", true, ""));
}

void test_scheduler_normal_cycle() {
  PollScheduler s(kTiming);
  s.begin(100);
  ASSERT_ACTION(SendBasic, s.next(100));
  ASSERT_ACTION(None, s.next(150));  // una sola richiesta in volo
  s.onResponse(jbd::Request::BasicInfo, 200);
  ASSERT_ACTION(SendCells, s.next(210));
  s.onResponse(jbd::Request::CellVoltages, 300);
  ASSERT_ACTION(None, s.next(1599));
  ASSERT_ACTION(SendBasic, s.next(1600));
  s.onResponse(jbd::Request::BasicInfo, 1700);
  ASSERT_ACTION(None, s.next(1710));  // celle ogni 3 s, non a ogni giro
  TEST_ASSERT_EQUAL_UINT32(0, s.missedResponses());
}

void test_scheduler_missing_cells_do_not_break_link() {
  PollScheduler s(kTiming);
  s.begin(0);
  uint32_t basics = 0;
  for (uint32_t now = 0; now < 60000; now += 50) {
    const Action action = s.next(now);
    TEST_ASSERT_TRUE(action != Action::LinkTimeout);
    if (action == Action::SendBasic) {
      ++basics;
      s.onResponse(jbd::Request::BasicInfo, now);
    }
  }
  TEST_ASSERT_GREATER_OR_EQUAL_UINT32(38, basics);
  TEST_ASSERT_GREATER_THAN_UINT32(0, s.missedResponses());
}

void test_scheduler_silent_bms_times_out() {
  PollScheduler s(kTiming);
  s.begin(0);
  uint32_t requests = 0;
  for (uint32_t now = 0; now < 10000; now += 50) {
    const Action action = s.next(now);
    TEST_ASSERT_TRUE(action == Action::None || action == Action::SendBasic);
    if (action == Action::SendBasic) ++requests;
  }
  TEST_ASSERT_EQUAL_UINT32(7, requests);  // insiste, senza inondare il BMS
  ASSERT_ACTION(LinkTimeout, s.next(10000));
}

void test_scheduler_survives_millis_rollover() {
  PollScheduler s(kTiming);
  const uint32_t start = 0xFFFFFF00u;
  s.begin(start);
  ASSERT_ACTION(SendBasic, s.next(start));
  s.onResponse(jbd::Request::BasicInfo, start + 10);
  ASSERT_ACTION(SendCells, s.next(start + 20));
  s.onResponse(jbd::Request::CellVoltages, start + 30);
  ASSERT_ACTION(None, s.next(start + 1000));
  ASSERT_ACTION(SendBasic, s.next(start + 1500));
}

void test_backoff() {
  Backoff b;
  TEST_ASSERT_EQUAL_UINT32(2000, b.nextMs());
  TEST_ASSERT_EQUAL_UINT32(4000, b.nextMs());
  TEST_ASSERT_EQUAL_UINT32(8000, b.nextMs());
  TEST_ASSERT_EQUAL_UINT32(15000, b.nextMs());
  TEST_ASSERT_EQUAL_UINT32(15000, b.nextMs());
  b.reset();
  TEST_ASSERT_EQUAL_UINT32(2000, b.nextMs());
}

void test_log_throttle() {
  LogThrottle t(2, 1000);
  TEST_ASSERT_TRUE(t.allow(0));
  TEST_ASSERT_TRUE(t.allow(10));
  TEST_ASSERT_FALSE(t.allow(20));
  TEST_ASSERT_FALSE(t.allow(1009));
  TEST_ASSERT_TRUE(t.allow(1010));
  TEST_ASSERT_EQUAL_UINT32(2, t.takeSuppressed());
  TEST_ASSERT_EQUAL_UINT32(0, t.takeSuppressed());
}

void test_log_is_sparser_than_polling() {
  // Nella prova reale le righe RAW/DATI comparivano ogni 30 s circa e un
  // "frammento" isolato ogni 60 s. E' il freno ai log: le letture sono ogni 1,5 s.
  // Stessi limiti di dataLog_ e fragmentLog_ in src/BmsBleClient.cpp.
  LogThrottle data(3, 30000);
  LogThrottle fragments(4, 60000);
  PollScheduler s(kTiming);
  s.begin(0);
  uint32_t readings = 0, dataLines = 0, fragmentLines = 0;
  uint32_t lastData = 0, lastFragment = 0;
  for (uint32_t now = 0; now < 155000; now += 50) {
    const Action action = s.next(now);
    TEST_ASSERT_TRUE(action != Action::LinkTimeout);
    if (action == Action::None) continue;
    const bool basic = action == Action::SendBasic;
    for (int i = 0; i < (basic ? 3 : 1); ++i) {  // 20 + 20 + 1 byte, oppure 15
      if (!fragments.allow(now)) continue;
      if (++fragmentLines > 4) TEST_ASSERT_UINT32_WITHIN(1500, 61500, now - lastFragment);
      lastFragment = now;
    }
    s.onResponse(basic ? jbd::Request::BasicInfo : jbd::Request::CellVoltages, now);
    if (!basic) continue;
    ++readings;
    if (!data.allow(now)) continue;
    if (++dataLines > 3) TEST_ASSERT_UINT32_WITHIN(1500, 31500, now - lastData);
    lastData = now;
  }
  TEST_ASSERT_GREATER_THAN_UINT32(100, readings);
  TEST_ASSERT_EQUAL_UINT32(8, dataLines);      // 3 subito, poi 5: come nel log reale
  TEST_ASSERT_EQUAL_UINT32(6, fragmentLines);  // 4 subito, poi 2: come nel log reale
}

static void assertMilli(const char* expected, int32_t value, uint8_t decimals, bool plus) {
  char out[16];
  formatMilli(out, sizeof(out), value, decimals, plus);
  TEST_ASSERT_EQUAL_STRING(expected, out);
}

void test_format_milli() {
  assertMilli("13.28", 13280, 2, false);
  assertMilli("-12.3", -12340, 1, true);
  assertMilli("+5.0", 5000, 1, true);
  assertMilli("-164", -163875, 0, true);
  assertMilli("278.4", 278400, 1, false);
  assertMilli("0.0", -40, 1, true);  // mai "-0.0"
  assertMilli("-0.1", -50, 1, true);
  assertMilli("3.005", 3005, 3, false);
  assertMilli("1.0", 999, 1, false);
}

void test_format_age_and_hex() {
  char out[16];
  formatAge(out, sizeof(out), 1999);
  TEST_ASSERT_EQUAL_STRING("1 s", out);
  formatAge(out, sizeof(out), 125000);
  TEST_ASSERT_EQUAL_STRING("2 min", out);
  formatAge(out, sizeof(out), 7200000);
  TEST_ASSERT_EQUAL_STRING("2 h", out);
  const uint8_t bytes[] = {0xDD, 0x03, 0x00, 0x1B, 0xFF, 0x77};
  formatHex(out, sizeof(out), bytes, 3);
  TEST_ASSERT_EQUAL_STRING("DD 03 00", out);
  char tiny[7];
  formatHex(tiny, sizeof(tiny), bytes, 6);  // tronca, non sfora
  TEST_ASSERT_EQUAL_STRING("DD 03", tiny);
}

void test_mask_address_hides_most_of_it() {
  char out[12];
  maskAddress(out, sizeof(out), "aa:bb:cc:dd:ee:ff");  // indirizzo inventato
  TEST_ASSERT_EQUAL_STRING("..ee:ff", out);
  maskAddress(out, sizeof(out), "strano");
  TEST_ASSERT_EQUAL_STRING("..?", out);
}

void test_flow() {
  TEST_ASSERT_EQUAL_STRING("FERMO", toString(flowOf(99, 100)));
  TEST_ASSERT_EQUAL_STRING("FERMO", toString(flowOf(-99, 100)));
  TEST_ASSERT_EQUAL_STRING("CARICA", toString(flowOf(100, 100)));
  TEST_ASSERT_EQUAL_STRING("SCARICA", toString(flowOf(-100, 100)));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_match_device);
  RUN_TEST(test_scheduler_normal_cycle);
  RUN_TEST(test_scheduler_missing_cells_do_not_break_link);
  RUN_TEST(test_scheduler_silent_bms_times_out);
  RUN_TEST(test_scheduler_survives_millis_rollover);
  RUN_TEST(test_backoff);
  RUN_TEST(test_log_throttle);
  RUN_TEST(test_log_is_sparser_than_polling);
  RUN_TEST(test_format_milli);
  RUN_TEST(test_format_age_and_hex);
  RUN_TEST(test_mask_address_hides_most_of_it);
  RUN_TEST(test_flow);
  return UNITY_END();
}
