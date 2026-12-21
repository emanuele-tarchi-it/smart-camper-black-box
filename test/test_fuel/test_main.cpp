// Distributori e percorsi INVENTATI, in mezzo all'oceano vicino a 0 N 0 E.
#include <math.h>
#include <string.h>
#include <unity.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "Crc32.h"
#include "RefuelPrompt.h"
#include "StationIndex.h"

void setUp() {}
void tearDown() {}

// --- Costruzione del file, secondo docs/m4-fuel-stations.md ----------------------------
static void put32(std::string& out, uint32_t v) {
  for (int i = 0; i < 4; ++i) out.push_back(static_cast<char>(v >> (8 * i)));
}
static void put16(std::string& out, uint32_t v) {
  out.push_back(static_cast<char>(v));
  out.push_back(static_cast<char>(v >> 8));
}

static std::string buildFile(const std::vector<GeoPoint>& stations, const char* attribution = "Dati inventati per i test") {
  std::map<uint32_t, std::vector<std::pair<uint32_t, uint32_t> > > cells;
  for (const GeoPoint& s : stations) {
    const int64_t lat = s.latE7 + 900000000LL, lon = s.lonE7 + 1800000000LL;
    const int64_t size = StationIndex::kCellE7;
    cells[StationIndex::cellId(static_cast<int32_t>(lat / size), static_cast<int32_t>(lon / size))].push_back(
        std::make_pair(static_cast<uint32_t>(lat % size * 65536 / size), static_cast<uint32_t>(lon % size * 65536 / size)));
  }
  std::string index, body;
  uint32_t first = 0;
  for (const auto& cell : cells) {
    put32(index, cell.first);
    put32(index, first);
    first += static_cast<uint32_t>(cell.second.size());
    for (const auto& station : cell.second) {
      put16(body, station.first);
      put16(body, station.second);
    }
  }
  body = index + body;
  std::string header("SCBF");
  header.push_back(1);
  header.append(3, '\0');
  put32(header, static_cast<uint32_t>(cells.size()));
  put32(header, static_cast<uint32_t>(stations.size()));
  put32(header, 1800000000u);
  put32(header, crc32(body.data(), body.size()));
  std::string text(attribution);
  text.resize(StationIndex::kAttributionSize, '\0');
  header += text;
  put32(header, crc32(header.data(), header.size()));
  return header + body;
}

class MemorySource : public ByteSource {
 public:
  explicit MemorySource(const std::string& data) : file(data), bytesRead(0), broken(false) {}
  uint32_t size() override { return static_cast<uint32_t>(file.size()); }
  bool read(uint32_t offset, uint8_t* out, size_t length) override {
    if (broken || offset + length > file.size()) return false;
    memcpy(out, file.data() + offset, length);
    bytesRead += length;
    return true;
  }
  std::string file;
  size_t bytesRead;
  bool broken;
};

static GeoPoint point(double lat, double lon) {
  const GeoPoint p = {static_cast<int32_t>(lround(lat * 1e7)), static_cast<int32_t>(lround(lon * 1e7))};
  return p;
}

// --- Ricerca --------------------------------------------------------------------------------
void test_index_matches_brute_force() {
  std::vector<GeoPoint> stations;
  uint32_t random = 7;
  for (int i = 0; i < 3000; ++i) {
    random = random * 1103515245u + 12345u;
    const double lat = (random >> 16) / 65536.0 * 1.0 - 0.5;
    random = random * 1103515245u + 12345u;
    stations.push_back(point(lat, (random >> 16) / 65536.0 * 1.0 - 0.5));
  }
  MemorySource source(buildFile(stations));
  StationIndex index(source);
  TEST_ASSERT_TRUE(index.open());
  TEST_ASSERT_TRUE(index.verifyBody());
  TEST_ASSERT_EQUAL_UINT32(3000, index.stationCount());
  int found = 0;
  for (int i = 0; i < 500; ++i) {
    random = random * 1103515245u + 12345u;
    const double lat = (random >> 16) / 65536.0 * 1.0 - 0.5;
    random = random * 1103515245u + 12345u;
    const GeoPoint p = point(lat, (random >> 16) / 65536.0 * 1.0 - 0.5);
    double best = 1e9;
    for (const GeoPoint& s : stations) best = std::min(best, distanceMetres(p, s));
    const double result = index.nearestMetres(p, 1000);
    if (best > 1000.5) {
      TEST_ASSERT_TRUE(result < 0);
    } else if (best < 999.5) {
      TEST_ASSERT_DOUBLE_WITHIN(0.5, best, result);
      ++found;
    }
  }
  TEST_ASSERT_GREATER_THAN_INT(50, found);
}

void test_index_across_cell_borders_and_antimeridian() {
  std::vector<GeoPoint> stations;
  stations.push_back(point(0.1001, 0.2999));
  stations.push_back(point(-0.0001, -179.9999));
  MemorySource source(buildFile(stations));
  StationIndex index(source);
  TEST_ASSERT_TRUE(index.open());
  TEST_ASSERT_DOUBLE_WITHIN(0.5, 31.45, index.nearestMetres(point(0.0999, 0.3001), 100));
  TEST_ASSERT_DOUBLE_WITHIN(0.5, 31.45, index.nearestMetres(point(0.0001, 179.9999), 100));
  TEST_ASSERT_TRUE(index.nearestMetres(point(0.0999, 0.3001), 20) < 0);
}

void test_index_reads_little() {
  std::vector<GeoPoint> stations;
  for (int i = 0; i < 20000; ++i) stations.push_back(point((i % 200) * 0.05 - 5, (i / 200) * 0.1 - 5));
  MemorySource source(buildFile(stations));
  StationIndex index(source);
  TEST_ASSERT_TRUE(index.open());
  source.bytesRead = 0;
  index.nearestMetres(point(0.01, 0.01), 100);
  TEST_ASSERT_LESS_THAN_UINT32(2500, source.bytesRead);  // non tutto il file
  TEST_ASSERT_LESS_THAN_UINT32(170000, source.size());
}

void test_index_rejects_damaged_files() {
  std::vector<GeoPoint> stations(1, point(0, 0));
  const std::string good = buildFile(stations);
  for (size_t i = 0; i < good.size(); ++i) {
    MemorySource source(good);
    source.file[i] = static_cast<char>(source.file[i] ^ 0x20);
    StationIndex index(source);
    TEST_ASSERT_FALSE(index.open() && index.verifyBody());
  }
  for (size_t length = 0; length < good.size(); ++length) {
    MemorySource source(good.substr(0, length));
    StationIndex index(source);
    TEST_ASSERT_FALSE(index.open());
    TEST_ASSERT_TRUE(index.nearestMetres(point(0, 0), 100) < 0);
  }
  MemorySource failing(good);
  StationIndex index(failing);
  TEST_ASSERT_TRUE(index.open());
  failing.broken = true;
  TEST_ASSERT_TRUE(index.nearestMetres(point(0, 0), 100) < 0);
}

void test_index_requires_attribution() {
  const std::vector<GeoPoint> stations(1, point(0, 0));
  MemorySource without(buildFile(stations, ""));
  TEST_ASSERT_FALSE(StationIndex(without).open());
  MemorySource with(buildFile(stations, "Fonte di prova"));
  StationIndex index(with);
  TEST_ASSERT_TRUE(index.open());
  TEST_ASSERT_EQUAL_STRING("Fonte di prova", index.attribution());
}

void test_index_empty() {
  MemorySource source(buildFile(std::vector<GeoPoint>()));
  StationIndex index(source);
  TEST_ASSERT_TRUE(index.open());
  TEST_ASSERT_TRUE(index.nearestMetres(point(0, 0), 100) < 0);
}

// --- Domanda ----------------------------------------------------------------------------------
typedef RefuelPrompt::Answer Answer;
typedef RefuelPrompt::Action Action;

struct Road {
  RefuelPrompt prompt;
  double x;  // metri verso est
  uint32_t now;
  std::vector<double> stations;
  int asked;
  bool wasAsking;
  Road() : x(0), now(0), asked(0), wasAsking(false) {}
  void go(uint32_t seconds, double kmh, bool fresh = true) {
    for (uint32_t i = 0; i < seconds; ++i, now += 1000) {
      x += kmh / 3.6;
      RefuelPrompt::Input in = {};
      in.nowMs = now;
      in.gpsFresh = fresh;
      in.speedMmS = static_cast<int32_t>(kmh / 3.6 * 1000);
      in.position = point(0, x / 111195.08);
      in.stationMetres = -1;
      for (double s : stations) {
        const double d = fabs(s - x);
        if (d <= 1000 && (in.stationMetres < 0 || d < in.stationMetres)) in.stationMetres = d;
      }
      in.odometerMetres = x;
      in.moment.utcSeconds = 1800000000u + now / 1000;
      prompt.update(in);
      if (prompt.asking() && !wasAsking) ++asked;
      wasAsking = prompt.asking();
    }
  }
  void drive(double metres) { go(static_cast<uint32_t>(metres / 20), 72); }
  void stationHere() { stations.push_back(x); }
};

void test_prompt_asks_after_minimum_stop_with_starting_time() {
  Road r;
  r.drive(5000);
  r.stationHere();
  const uint32_t start = 1800000000u + r.now / 1000;
  r.go(170, 0);
  TEST_ASSERT_EQUAL_INT(0, r.asked);
  r.go(20, 0);
  TEST_ASSERT_TRUE(r.prompt.asking());
  TEST_ASSERT_FALSE(r.prompt.isReminder());
  TEST_ASSERT_EQUAL_UINT32(start, r.prompt.questionMoment().utcSeconds);
  TEST_ASSERT_TRUE(r.prompt.answer(Answer::Yes) == Action::SaveRefuel);
  TEST_ASSERT_FALSE(r.prompt.asking());
  r.go(3600, 0);  // resta li' un'ora: non richiede
  TEST_ASSERT_EQUAL_INT(1, r.asked);
}

void test_prompt_silent_in_ordinary_situations() {
  Road r;
  r.drive(5000);
  r.go(3600, 0);  // sosta lontano da distributori
  r.drive(5000);
  r.stationHere();
  r.drive(2000);  // passato davanti senza fermarsi
  r.stations.push_back(r.x + 50);
  r.go(90, 0);  // semaforo accanto a un distributore
  r.go(10, 6);
  r.go(120, 0);  // coda: ogni ripartenza azzera il conto
  r.go(10, 6);
  r.go(120, 0);
  r.drive(3000);
  r.stations.push_back(r.x + 150);  // distributore vicino, ma non qui
  r.go(1800, 0);
  TEST_ASSERT_EQUAL_INT(0, r.asked);
}

void test_prompt_no_stays_no_until_leaving() {
  Road r;
  r.drive(5000);
  r.stationHere();
  r.go(200, 0);
  TEST_ASSERT_TRUE(r.prompt.answer(Answer::No) == Action::None);
  r.go(30, 5);  // spostato di 40 metri nel piazzale
  r.go(3600, 0);
  TEST_ASSERT_EQUAL_INT(1, r.asked);
  r.drive(6000);
  r.stationHere();
  r.go(200, 0);
  TEST_ASSERT_EQUAL_INT(2, r.asked);  // un altro distributore, dopo un "no": si chiede
}

void test_prompt_quiet_after_yes() {
  Road r;
  r.drive(5000);
  r.stationHere();
  r.go(200, 0);
  r.prompt.answer(Answer::Yes);
  r.drive(8000);
  r.stationHere();
  r.go(600, 0);
  TEST_ASSERT_EQUAL_INT(1, r.asked);
  r.drive(30000);
  r.stationHere();
  r.go(600, 0);
  TEST_ASSERT_EQUAL_INT(2, r.asked);
}

void test_prompt_later_is_reminded_at_next_ordinary_stop() {
  Road r;
  r.drive(5000);
  r.stationHere();
  const uint32_t start = 1800000000u + r.now / 1000;
  r.go(200, 0);
  r.prompt.answer(Answer::Later);
  r.go(600, 0);
  TEST_ASSERT_EQUAL_INT(1, r.asked);  // non insiste nello stesso posto
  r.drive(10000);
  r.go(200, 0);
  TEST_ASSERT_TRUE(r.prompt.asking());
  TEST_ASSERT_TRUE(r.prompt.isReminder());
  TEST_ASSERT_EQUAL_UINT32(start, r.prompt.questionMoment().utcSeconds);  // l'ora di allora
  TEST_ASSERT_TRUE(r.prompt.answer(Answer::Yes) == Action::SaveRefuel);
  TEST_ASSERT_FALSE(r.prompt.hasDeferred());
  r.drive(10000);
  r.go(600, 0);
  TEST_ASSERT_EQUAL_INT(2, r.asked);
}

void test_prompt_gives_up_after_two_reminders() {
  Road r;
  r.drive(5000);
  r.stationHere();
  r.go(200, 0);
  for (int i = 0; i < 6; ++i) {
    if (r.prompt.asking()) r.prompt.answer(Answer::Later);
    r.drive(10000);
    r.go(200, 0);
  }
  TEST_ASSERT_EQUAL_INT(3, r.asked);  // la domanda e due promemoria
  TEST_ASSERT_FALSE(r.prompt.hasDeferred());
}

void test_prompt_leaving_without_answer_means_later_and_hides() {
  Road r;
  r.drive(5000);
  r.stationHere();
  r.go(200, 0);
  r.go(5, 40);
  TEST_ASSERT_FALSE(r.prompt.asking());  // mai domande in marcia
  TEST_ASSERT_TRUE(r.prompt.hasDeferred());
}

void test_prompt_deferred_and_new_question_stay_separate() {
  Road r;
  r.drive(5000);
  r.stationHere();
  r.go(200, 0);
  const uint32_t first = r.prompt.questionMoment().utcSeconds;
  r.prompt.answer(Answer::Later);
  r.drive(30000);
  r.stationHere();
  r.go(200, 0);
  TEST_ASSERT_FALSE(r.prompt.isReminder());
  TEST_ASSERT_NOT_EQUAL(first, r.prompt.questionMoment().utcSeconds);
  TEST_ASSERT_TRUE(r.prompt.answer(Answer::Yes) == Action::SaveRefuel);
  r.drive(10000);
  r.go(200, 0);
  TEST_ASSERT_TRUE(r.prompt.isReminder());
  TEST_ASSERT_EQUAL_UINT32(first, r.prompt.questionMoment().utcSeconds);  // non il secondo, gia' salvato
}

void test_prompt_manual_refuel_silences_the_question() {
  Road r;
  r.drive(5000);
  r.stationHere();
  r.go(60, 0);
  r.prompt.refuelSavedManually();
  r.go(3600, 0);
  TEST_ASSERT_EQUAL_INT(0, r.asked);
  Road s;
  s.drive(5000);
  s.stationHere();
  s.go(200, 0);
  s.prompt.refuelSavedManually();
  TEST_ASSERT_FALSE(s.prompt.asking());
}

void test_prompt_without_gps_does_nothing() {
  Road r;
  r.drive(5000);
  r.stationHere();
  r.go(3600, 0, false);
  TEST_ASSERT_EQUAL_INT(0, r.asked);
  TEST_ASSERT_TRUE(r.prompt.answer(Answer::Yes) == Action::None);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_index_matches_brute_force);
  RUN_TEST(test_index_across_cell_borders_and_antimeridian);
  RUN_TEST(test_index_reads_little);
  RUN_TEST(test_index_rejects_damaged_files);
  RUN_TEST(test_index_requires_attribution);
  RUN_TEST(test_index_empty);
  RUN_TEST(test_prompt_asks_after_minimum_stop_with_starting_time);
  RUN_TEST(test_prompt_silent_in_ordinary_situations);
  RUN_TEST(test_prompt_no_stays_no_until_leaving);
  RUN_TEST(test_prompt_quiet_after_yes);
  RUN_TEST(test_prompt_later_is_reminded_at_next_ordinary_stop);
  RUN_TEST(test_prompt_gives_up_after_two_reminders);
  RUN_TEST(test_prompt_leaving_without_answer_means_later_and_hides);
  RUN_TEST(test_prompt_deferred_and_new_question_stay_separate);
  RUN_TEST(test_prompt_manual_refuel_silences_the_question);
  RUN_TEST(test_prompt_without_gps_does_nothing);
  return UNITY_END();
}
