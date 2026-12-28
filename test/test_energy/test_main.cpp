// Registro energia con letture INVENTATE: nessun dato del camper, codice di prova pubblico.
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include <map>
#include <string>
#include <vector>

#include "EnergyLog.h"
#include "RecordOpener.h"

void setUp() {}
void tearDown() {}

static const uint8_t kEntropy[kEntropySize] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
static const uint8_t kOther[kEntropySize] = {9};

// Un BMS finto letto ogni 1,5 secondi, come quello vero.
struct Bench {
  EnergyMeter meter;
  BmsSnapshot bms;
  uint32_t now;
  std::vector<EnergySample> samples;
  explicit Bench(uint32_t start = 10000) : bms(), now(start) {
    bms.basic.voltageMv = 13000;
    bms.basic.socPercent = 80;
    bms.basic.remainingMah = 250000;
    bms.basic.fetStatus = 3;
    bms.basic.tempCount = 1;
    bms.basic.tempDeciC[0] = 200;
    bms.cells.count = 2;
    bms.cells.mv[0] = 3300;
    bms.cells.mv[1] = 3310;
    bms.cells.maxIndex = 1;
  }
  void collect() {
    EnergySample s;
    while (meter.take(s)) samples.push_back(s);
  }
  void run(int32_t ma, uint32_t ms) {
    bms.basic.currentMa = ma;
    for (uint32_t t = 0; t < ms; t += 1500) {
      now += 1500;
      bms.hasBasic = bms.hasCells = true;
      bms.basicMs = bms.cellsMs = now;
      meter.update(now, bms);
      collect();
    }
  }
  void silence(uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 500) {
      now += 500;
      meter.update(now, bms);
      collect();
    }
  }
  // Tutto cio' che e' stato consegnato, piu' il tratto ancora aperto.
  EnergySpan all() const { return meter.total(); }
};

static const uint32_t kHour = 3600000;

void test_constant_discharge() {
  Bench b;
  b.run(-10000, kHour + 1500);  // 10 A a 13 V per un'ora: 130 Wh, 10 Ah
  const EnergySpan t = b.all();
  TEST_ASSERT_EQUAL_UINT32(130000, t.outMwh());
  TEST_ASSERT_EQUAL_UINT32(10000, t.outMah());
  TEST_ASSERT_EQUAL_UINT32(0, t.inMwh());
  TEST_ASSERT_EQUAL_UINT8(100, t.coveragePercent());
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Phase::Discharge), static_cast<int>(b.meter.phase()));
  TEST_ASSERT_GREATER_OR_EQUAL(11, b.samples.size());
  TEST_ASSERT_LESS_OR_EQUAL(13, b.samples.size());
  TEST_ASSERT_EQUAL_INT32(-130000, b.samples[3].span.minMw);
  TEST_ASSERT_EQUAL_INT32(13000, b.samples[3].span.averageMv());
}

void test_samples_add_up_to_total() {
  Bench b;
  const int32_t steps[] = {-8000, 20000, 100, -300, 45000, -45000, 0, 700, -900};
  for (int32_t ma : steps) b.run(ma, 400000);
  b.silence(EnergyMeter::kLongGapMs + 2000);  // consegna anche l'ultimo tratto
  EnergySpan sum = EnergySpan();
  uint64_t end = b.samples[0].span.startMs;
  for (const EnergySample& s : b.samples) {
    TEST_ASSERT_TRUE(s.span.startMs == end);  // ne' buchi ne' tratti doppi
    end = s.span.endMs;
    sum.add(s.span);
  }
  TEST_ASSERT_TRUE(sum.inMwMs == b.all().inMwMs && sum.outMwMs == b.all().outMwMs);
  TEST_ASSERT_TRUE(sum.coveredMs == b.all().coveredMs);
}

void test_in_and_out_never_cancel() {
  Bench b;
  b.run(0, 1500);
  for (int i = 0; i < 1200; ++i) b.run(i % 2 ? 20000 : -20000, 1500);
  const EnergySpan t = b.all();
  TEST_ASSERT_UINT32_WITHIN(200, 65000, t.inMwh());  // mezz'ora a 260 W, meta' per verso
  TEST_ASSERT_UINT32_WITHIN(200, 65000, t.outMwh());
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Phase::Rest), static_cast<int>(b.meter.phase()));
}

void test_sessions_start_when_first_seen() {
  Bench b;
  b.run(0, 600000);
  const uint64_t start = b.meter.uptimeMs();
  b.run(-5000, 60000);  // un minuto: non e' ancora una sessione
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Phase::Rest), static_cast<int>(b.meter.phase()));
  b.run(0, 30000);
  const uint64_t real = b.meter.uptimeMs();
  b.run(-5000, 600000);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Phase::Discharge), static_cast<int>(b.meter.phase()));
  TEST_ASSERT_TRUE(b.meter.session().startMs > start && b.meter.session().startMs <= real + 1500);
  TEST_ASSERT_UINT32_WITHIN(60, 10833, b.meter.session().outMwh());  // 65 W per 10 minuti
  b.run(0, 200000);  // una pausa breve non la chiude
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Phase::Discharge), static_cast<int>(b.meter.phase()));
  b.run(0, 200000);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Phase::Rest), static_cast<int>(b.meter.phase()));
  b.run(30000, 200000);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Phase::Charge), static_cast<int>(b.meter.phase()));
  TEST_ASSERT_EQUAL_UINT32(0, b.meter.session().outMwh());
}

void test_gaps_are_not_filled() {
  Bench b;
  b.run(-10000, 60000);
  const uint32_t before = b.all().outMwh();
  b.silence(60000);
  b.run(-10000, 1500);
  TEST_ASSERT_EQUAL_UINT32(before, b.all().outMwh());
  b.run(-10000, 60000);
  TEST_ASSERT_UINT8_WITHIN(2, 66, b.all().coveragePercent());
  // Un buco lungo consegna subito cio' che c'e' e chiude la sessione.
  b.run(-10000, 90000);  // meno di 5 minuti in tutto: nessuna riga periodica
  const size_t count = b.samples.size();
  b.silence(EnergyMeter::kLongGapMs + 1000);
  TEST_ASSERT_EQUAL_UINT32(count + 1, b.samples.size());
  TEST_ASSERT_FALSE(b.meter.measuring());
  b.silence(kHour);
  TEST_ASSERT_EQUAL_UINT32(count + 1, b.samples.size());
  b.run(-10000, 1500);
  TEST_ASSERT_TRUE(b.meter.session().startMs + 1500 > b.meter.uptimeMs());
}

void test_rest_is_written_rarely_and_alarms_soon() {
  Bench b;
  b.run(-200, 2 * kHour);
  TEST_ASSERT_LESS_OR_EQUAL(4, b.samples.size());
  TEST_ASSERT_GREATER_THAN(0u, b.all().outMwh());  // poco, ma contato
  const size_t count = b.samples.size();
  b.bms.basic.protection = 1u << 3;
  b.run(-200, 15000);
  TEST_ASSERT_EQUAL_UINT32(count + 1, b.samples.size());
  TEST_ASSERT_EQUAL_HEX16(1u << 3, b.samples.back().span.protection);
}

void test_millis_rollover() {
  Bench b(0xFFFFFFFFu - 30000);
  b.run(-10000, 60000);
  TEST_ASSERT_UINT32_WITHIN(5, 2113, b.all().outMwh());  // 39 intervalli da 1,5 s a 130 W
  TEST_ASSERT_TRUE(b.meter.uptimeMs() > 0xFFFFFFFFu);
}

class FakeFiles : public EnergyFiles {
 public:
  FakeFiles() : keep(-1), reads(0) {}
  bool size(const char* name, uint32_t& bytes) override {
    bytes = files.count(name) ? static_cast<uint32_t>(files[name].size()) : 0;
    return true;
  }
  bool read(const char* name, uint32_t offset, char* out, size_t length) override {
    ++reads;
    if (offset + length > files[name].size()) return false;
    memcpy(out, files[name].data() + offset, length);
    return true;
  }
  bool append(const char* name, const char* data, size_t length) override {
    files[name].append(data, keep < 0 ? length : static_cast<size_t>(keep));
    return keep < 0;
  }
  std::map<std::string, std::string> files;
  int keep;  // quanti byte arrivano davvero; -1 = tutti
  int reads;
};

static ReadKeys readKeys(const uint8_t (&entropy)[kEntropySize]) {
  ReadKeys keys;
  readKeysFrom(entropy, keys);
  return keys;
}

static std::vector<std::string> opened(const std::string& file, const ReadKeys& keys, int* bad = nullptr) {
  std::vector<std::string> out;
  for (size_t start = 0; start < file.size();) {
    size_t end = file.find('\n', start);
    if (end == std::string::npos) end = file.size();
    uint32_t number = 0;
    char text[kMaxWide + 1];
    if (openEnergyRecord(keys, file.data() + start, end - start, number, text)) out.push_back(text);
    else if (bad && end > start && file.compare(start, 13, "SCBB-ENERGIA;") != 0) ++*bad;
    start = end + 1;
  }
  return out;
}

static EnergySample sample() {
  EnergySample s = EnergySample();
  s.phase = Phase::Discharge;
  s.sessionStartMs = 100000;
  s.span.begin(1000000);
  s.span.endMs = 1300000;
  s.span.coveredMs = 297000;
  s.span.outMwMs = 13600LL * 3600000;
  s.span.outMaMs = 1025LL * 3600000;
  s.span.mvMs = 13280LL * 297000;
  s.span.minMw = -250000;
  s.span.maxMw = -90000;
  s.span.soc = 87;
  s.span.remainingMah = 278400;
  s.span.fets = 3;
  s.span.cycles = 12;
  s.span.hasTemp = s.span.hasCells = true;
  s.span.minDeciC = -15;
  s.span.maxDeciC = 221;
  s.span.minCellMv = 3318;
  s.span.maxCellMv = 3330;
  s.span.maxDeltaMv = 12;
  return s;
}

void test_line_text() {
  char text[kMaxWide + 1];
  TEST_ASSERT_GREATER_THAN(0u, energyLine(text, sizeof(text), 7, 5, 1800000000u, sample()));
  TEST_ASSERT_EQUAL_STRING(
      "W1;7;1800000000;CA;b=5;u=1300;d=300,297;z=2,100;s=87,278400;v=13280;w=-250000,-90000;e=0,13600;a=0,1025;"
      "t=-15,221;c=3318,3330,12;p=0,3,12",
      text);
  EnergySample s = sample();  // tutto al massimo: deve starci
  s.span.endMs = s.sessionStartMs = 4000000000000ull;
  s.span.startMs = s.span.endMs - 9999999;
  s.span.coveredMs = 9999999;
  s.span.inMwMs = s.span.outMwMs = s.span.inMaMs = s.span.outMaMs = 9999999LL * 3600000;
  s.span.minMw = s.span.maxMw = -9999999;
  s.span.remainingMah = 655350;
  s.span.protection = s.span.cycles = s.span.minCellMv = s.span.maxCellMv = s.span.maxDeltaMv = 65535;
  s.span.minDeciC = s.span.maxDeciC = -2731;
  TEST_ASSERT_GREATER_THAN(0u, energyLine(text, sizeof(text), UINT32_MAX - 1, UINT32_MAX - 1, UINT32_MAX, s));
}

void test_log_is_encrypted_and_opens_with_the_code() {
  const ReadKeys keys = readKeys(kEntropy), other = readKeys(kOther);
  FakeFiles card;
  EnergyLog log(card);
  TEST_ASSERT_FALSE(log.write(sample(), 1300000, 0));  // senza diario non si scrive nulla
  log.use(nullptr);
  TEST_ASSERT_TRUE(card.files.empty());
  log.use(&keys.write);
  TEST_ASSERT_TRUE(log.write(sample(), 1360000, 1800000060u));
  const std::string& file = card.files["/scbb/f3894d01-001.ene"];
  TEST_ASSERT_EQUAL_INT(0, file.compare(0, 24, "SCBB-ENERGIA;1;f3894d01\n"));
  TEST_ASSERT_TRUE(file.find("278400") == std::string::npos);
  const std::vector<std::string> lines = opened(file, keys);
  TEST_ASSERT_EQUAL_UINT32(1, lines.size());
  TEST_ASSERT_EQUAL_INT(0, lines[0].compare(0, 28, "W1;1;1800000000;CA;b=1;u=130"));
  TEST_ASSERT_EQUAL_UINT32(0, opened(file, other).size());
  // Una riga energia non passa per una riga del diario.
  uint32_t number = 0;
  TEST_ASSERT_FALSE(verifyRecord(keys.write, file.data() + 24, file.size() - 25, number));
}

void test_restart_continues_after_any_cut() {
  const ReadKeys keys = readKeys(kEntropy);
  FakeFiles card;
  const std::string name = "/scbb/f3894d01-001.ene";
  {
    EnergyLog log(card);
    log.use(&keys.write);
    TEST_ASSERT_TRUE(log.write(sample(), 1300000, 0));
    TEST_ASSERT_TRUE(log.write(sample(), 1300000, 0));
  }
  const std::string whole = card.files[name];
  const size_t one = 24 + (whole.size() - 24) / 2;
  for (size_t cut = one; cut <= whole.size(); cut += cut + 40 < whole.size() ? 7 : 1) {
    card.files[name] = whole.substr(0, cut);
    EnergyLog log(card);
    log.use(&keys.write);
    TEST_ASSERT_TRUE(log.state() == EnergyLogState::Ready);
    TEST_ASSERT_TRUE(log.write(sample(), 1300000, 0));
    const std::vector<std::string> lines = opened(card.files[name], keys);
    const bool both = cut + 1 >= whole.size();
    TEST_ASSERT_EQUAL_UINT32(both ? 3 : 2, lines.size());
    TEST_ASSERT_EQUAL_INT(0, lines.back().compare(0, 5, both ? "W1;3;" : "W1;2;"));
  }
}

void test_failed_write_is_retried_with_a_new_number() {
  const ReadKeys keys = readKeys(kEntropy);
  FakeFiles card;
  EnergyLog log(card);
  log.use(&keys.write);
  TEST_ASSERT_TRUE(log.write(sample(), 1300000, 0));
  card.keep = 50;
  TEST_ASSERT_FALSE(log.write(sample(), 1300000, 0));
  TEST_ASSERT_TRUE(log.state() == EnergyLogState::Failed);
  card.keep = -1;
  log.use(&keys.write);
  TEST_ASSERT_TRUE(log.write(sample(), 1300000, 0));
  int bad = 0;
  const std::vector<std::string> lines = opened(card.files.begin()->second, keys, &bad);
  TEST_ASSERT_EQUAL_UINT32(2, lines.size());
  TEST_ASSERT_EQUAL_INT(1, bad);
  TEST_ASSERT_EQUAL_INT(0, lines[1].compare(0, 5, "W1;3;"));
  TEST_ASSERT_TRUE(lines[1].find(";b=1;") != std::string::npos);  // stessa accensione
}

void test_large_file_reads_only_the_tail_then_rotates() {
  const ReadKeys keys = readKeys(kEntropy);
  FakeFiles card;
  {
    EnergyLog log(card);
    log.use(&keys.write);
    log.write(sample(), 1300000, 0);
  }
  std::string& file = card.files["/scbb/f3894d01-001.ene"];
  const std::string line = file.substr(24);
  file = file.substr(0, 24);
  while (file.size() < EnergyLog::kMaxFile) file += line;
  card.reads = 0;
  EnergyLog log(card);
  log.use(&keys.write);
  TEST_ASSERT_EQUAL_INT(1, card.reads);
  TEST_ASSERT_TRUE(log.write(sample(), 1300000, 0));
  TEST_ASSERT_EQUAL_UINT32(2, card.files.size());
  EnergyLog again(card);
  again.use(&keys.write);
  TEST_ASSERT_TRUE(again.write(sample(), 1300000, 0));
  const std::vector<std::string> lines = opened(card.files["/scbb/f3894d01-002.ene"], keys);
  TEST_ASSERT_EQUAL_UINT32(2, lines.size());
  TEST_ASSERT_EQUAL_INT(0, lines[1].compare(0, 5, "W1;3;"));
}

void test_foreign_file_is_left_alone() {
  const ReadKeys keys = readKeys(kEntropy);
  FakeFiles card;
  const std::string junk(200000, 'x');
  card.files["/scbb/f3894d01-001.ene"] = junk;
  EnergyLog log(card);
  log.use(&keys.write);
  TEST_ASSERT_TRUE(log.state() == EnergyLogState::Damaged);
  log.use(&keys.write);
  TEST_ASSERT_FALSE(log.write(sample(), 1300000, 0));
  TEST_ASSERT_TRUE(card.files["/scbb/f3894d01-001.ene"] == junk);
}

int main(int, char**) {
  if (!cryptoReady()) return 1;
  UNITY_BEGIN();
  RUN_TEST(test_constant_discharge);
  RUN_TEST(test_samples_add_up_to_total);
  RUN_TEST(test_in_and_out_never_cancel);
  RUN_TEST(test_sessions_start_when_first_seen);
  RUN_TEST(test_gaps_are_not_filled);
  RUN_TEST(test_rest_is_written_rarely_and_alarms_soon);
  RUN_TEST(test_millis_rollover);
  RUN_TEST(test_line_text);
  RUN_TEST(test_log_is_encrypted_and_opens_with_the_code);
  RUN_TEST(test_restart_continues_after_any_cut);
  RUN_TEST(test_failed_write_is_retried_with_a_new_number);
  RUN_TEST(test_large_file_reads_only_the_tail_then_rotates);
  RUN_TEST(test_foreign_file_is_left_alone);
  return UNITY_END();
}
