// Distributori e percorsi INVENTATI, in mezzo all'oceano vicino a 0 N 0 E.
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <unity.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "Crc32.h"
#include "RefuelPrompt.h"
#include "RefuelWatch.h"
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

class MemorySource : public StationSource {
 public:
  explicit MemorySource(const std::string& data) : file(data), bytesRead(0), broken(false), present(true), opened(false), opens(0) {}
  bool open() override {
    ++opens;
    return opened = present;
  }
  void close() override { opened = false; }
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
  bool present, opened;
  int opens;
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

// File di prova pubblicato in docs/m4-fuel-stations.md, scritto da tools/fuel_stations.py:
// il programma per PC e il firmware devono intendersi. Se cambia, cambia il formato.
void test_index_reads_the_published_file() {
  const char kHex[] =
      "5343424601000000030000000400000000d2496bc804d698286329204f70656e"
      "5374726565744d617020636f6e7472696275746f7273204f44624c206f70656e"
      "7374726565746d61702e6f72672f636f7079726967687400702de87530623100"
      "0000000048773100010000006493310003000000beff4100008000809999008000800080";
  std::string data;
  for (size_t i = 0; i + 1 < sizeof(kHex); i += 2) {
    data.push_back(static_cast<char>(strtol(std::string(kHex + i, 2).c_str(), nullptr, 16)));
  }
  MemorySource source(data);
  StationIndex index(source);
  TEST_ASSERT_TRUE(index.open());
  TEST_ASSERT_TRUE(index.verifyBody());
  TEST_ASSERT_EQUAL_UINT32(4, index.stationCount());
  TEST_ASSERT_EQUAL_UINT32(1800000000u, index.createdUtc());
  TEST_ASSERT_EQUAL_STRING("(c) OpenStreetMap contributors ODbL openstreetmap.org/copyright", index.attribution());
  TEST_ASSERT_DOUBLE_WITHIN(0.3, 0, index.nearestMetres(point(0.05, 0.05), 100));
  TEST_ASSERT_DOUBLE_WITHIN(0.3, 0, index.nearestMetres(point(0.25, -0.35), 100));
  TEST_ASSERT_DOUBLE_WITHIN(0.5, 111.2, index.nearestMetres(point(0.051, 0.05), 1000));
  TEST_ASSERT_TRUE(index.nearestMetres(point(0, 179.9999), 100) > 0);
  TEST_ASSERT_TRUE(index.nearestMetres(point(0.07, 0.07), 100) < 0);  // privato: escluso
}

// --- Domanda ----------------------------------------------------------------------------------
typedef RefuelPrompt::Answer Answer;
typedef RefuelPrompt::Action Action;

// Un M5Stack in viaggio: MotionTracker vero, un punto GPS al secondo.
struct Road {
  MotionTracker motion;
  RefuelPrompt prompt;
  double x;  // metri verso est
  uint32_t now;
  double driven;
  std::vector<double> stations;
  int asked;
  bool wasAsking;
  Road() : x(0), now(0), driven(0), asked(0), wasAsking(false) {}
  // Punto indicato dal GPS: puo' essere diverso da quello vero.
  void sample(double shownX, double shownKmh, bool fix = true, uint8_t satellites = 9, uint16_t hdop = 120) {
    const MotionTracker::Sample s = {now, fix, point(0, shownX / 111195.08), static_cast<int32_t>(shownKmh / 3.6 * 1000),
                                     satellites, hdop};
    driven += motion.update(s);
    RefuelPrompt::Input in = {};
    in.nowMs = now;
    in.now.utcSeconds = 1800000000u + now / 1000;
    in.now.hasPosition = fix;
    in.now.position = s.position;
    in.stationMetres = -1;
    const double halt = motion.haltPoint().lonE7 / 1e7 * 111195.08;
    for (double station : stations) {
      const double d = fabs(station - halt);
      if (d <= 1000 && (in.stationMetres < 0 || d < in.stationMetres)) in.stationMetres = d;
    }
    in.drivenMetres = driven;
    prompt.update(motion, in);
    if (prompt.asking() && !wasAsking) ++asked;
    wasAsking = prompt.asking();
    now += 1000;
  }
  void go(uint32_t seconds, double kmh, bool fix = true) {
    for (uint32_t i = 0; i < seconds; ++i) {
      x += kmh / 3.6;
      sample(x, kmh, fix);
    }
  }
  void speedUp() {
    for (int kmh = 8; kmh < 72; kmh += 8) go(1, kmh);
  }
  void drive(double metres) {
    speedUp();
    go(static_cast<uint32_t>(metres / 20), 72);
  }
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
  r.go(30, 6);  // spostato di 50 metri nel piazzale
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
  TEST_ASSERT_TRUE(r.prompt.asking());
  r.go(4, 6);
  r.speedUp();
  TEST_ASSERT_FALSE(r.prompt.asking());  // mai domande in marcia
  TEST_ASSERT_TRUE(r.prompt.answer(Answer::Yes) == Action::None);  // e nemmeno risposte
  r.go(20, 72);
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

// --- Errori del GPS, da fermi ----------------------------------------------------------------
// Il vecchio prototipo azzerava l'attesa a ogni punto oltre 3 km/h.
void test_prompt_speed_spikes_do_not_restart_the_wait() {
  Road r;
  r.drive(5000);
  r.stationHere();
  const uint32_t start = 1800000000u + r.now / 1000;
  for (int i = 0; i < 200; ++i) r.sample(r.x, i % 20 == 19 ? 9 : 1);  // un picco ogni 20 secondi
  TEST_ASSERT_EQUAL_INT(1, r.asked);
  TEST_ASSERT_TRUE(r.prompt.asking());
  TEST_ASSERT_EQUAL_UINT32(start, r.prompt.questionMoment().utcSeconds);
  for (int i = 0; i < 600; ++i) r.sample(r.x, i % 20 == 19 ? 9 : 1);  // e non la chiudono
  TEST_ASSERT_TRUE(r.prompt.asking());
  TEST_ASSERT_EQUAL_INT(1, r.asked);
}

void test_prompt_drift_does_not_move_the_stop() {
  Road r;
  r.drive(5000);
  r.stationHere();
  r.stations.push_back(r.x + 3000);
  for (int i = 0; i < 200; ++i) r.sample(r.x + i * 0.8, 1);  // scivola di 160 metri
  TEST_ASSERT_TRUE(r.prompt.asking());  // conta dove ci si e' fermati
  TEST_ASSERT_INT_WITHIN(2000, point(0, r.x / 111195.08).lonE7, r.prompt.questionMoment().position.lonE7);
  r.prompt.answer(Answer::No);
  for (int i = 0; i < 1000; ++i) r.sample(r.x + 160 + i * 0.6, 1);  // oltre 500: non e' ripartito
  TEST_ASSERT_EQUAL_INT(1, r.asked);
}

// Come la notte alla finestra: acceso da fermo, picchi, deriva e segnale debole.
void test_prompt_silent_all_night_when_switched_on_parked() {
  Road r;
  r.stationHere();
  for (int i = 0; i < 8 * 3600; ++i) {
    r.sample(r.x + 80 * sin(i / 900.0), i % 200 == 0 ? 8 : 1, i % 7 != 0, i % 500 < 250 ? 4 : 7, 250);
  }
  TEST_ASSERT_EQUAL_INT(0, r.asked);
  TEST_ASSERT_TRUE(r.motion.diagnostics().departures == 0);
}

void test_prompt_waits_for_the_signal() {
  Road r;
  r.drive(5000);
  r.stationHere();
  const uint32_t start = 1800000000u + r.now / 1000;
  r.go(30, 0);
  r.go(400, 0, false);  // tettoia: potrebbe anche essere ripartito
  TEST_ASSERT_EQUAL_INT(0, r.asked);
  r.go(3, 0);
  TEST_ASSERT_TRUE(r.prompt.asking());
  TEST_ASSERT_EQUAL_UINT32(start, r.prompt.questionMoment().utcSeconds);
}

void test_prompt_unanswered_frees_the_display() {
  Road r;
  r.drive(5000);
  r.stationHere();
  r.go(200, 0);
  TEST_ASSERT_TRUE(r.prompt.asking());
  r.go(1700, 0);
  TEST_ASSERT_TRUE(r.prompt.asking());  // il tempo di pagare e tornare
  r.go(200, 0);
  TEST_ASSERT_FALSE(r.prompt.asking());
  TEST_ASSERT_TRUE(r.prompt.hasDeferred());  // come "dopo"
  r.go(8 * 3600, 0);
  TEST_ASSERT_EQUAL_INT(1, r.asked);
}

// --- File su scheda ----------------------------------------------------------------------------
void test_finder_missing_damaged_and_back() {
  MemorySource source(buildFile(std::vector<GeoPoint>(1, point(0, 0))));
  StationFinder finder(source);
  TEST_ASSERT_TRUE(finder.state() == StationFile::NotChecked);
  source.present = false;
  TEST_ASSERT_FALSE(finder.check());
  TEST_ASSERT_TRUE(finder.state() == StationFile::Missing);
  TEST_ASSERT_TRUE(finder.nearestMetres(point(0, 0), 80) < 0);
  source.present = true;  // scheda rimessa: riprende da solo
  TEST_ASSERT_DOUBLE_WITHIN(0.3, 0, finder.nearestMetres(point(0, 0), 80));
  TEST_ASSERT_TRUE(finder.state() == StationFile::Ready);
  source.broken = true;
  TEST_ASSERT_TRUE(finder.nearestMetres(point(0, 0), 80) < 0);
  TEST_ASSERT_TRUE(finder.state() == StationFile::Damaged);
  TEST_ASSERT_FALSE(source.opened);  // mai lasciato aperto
  source.broken = false;
  TEST_ASSERT_TRUE(finder.check());
  TEST_ASSERT_FALSE(source.opened);
}

void test_finder_never_trusts_a_damaged_file() {
  const std::string good = buildFile(std::vector<GeoPoint>(1, point(0, 0)));
  for (size_t i = 0; i < good.size(); ++i) {
    MemorySource source(good);
    source.file[i] = static_cast<char>(source.file[i] ^ 0x20);
    StationFinder finder(source);  // senza controllo all'avvio
    TEST_ASSERT_TRUE(finder.nearestMetres(point(0, 0), 80) < 0);
    TEST_ASSERT_TRUE(finder.state() == StationFile::Damaged);
    TEST_ASSERT_FALSE(source.opened);
  }
  MemorySource huge(good);
  huge.file.resize(StationFinder::kMaxFileSize + 1);
  StationFinder finder(huge);
  TEST_ASSERT_FALSE(finder.check());
  TEST_ASSERT_LESS_THAN_UINT32(1000, huge.bytesRead);
}

void test_finder_reads_everything_only_once() {
  std::vector<GeoPoint> stations;
  for (int i = 0; i < 5000; ++i) stations.push_back(point((i % 100) * 0.05, (i / 100) * 0.1));
  MemorySource source(buildFile(stations));
  StationFinder finder(source);
  TEST_ASSERT_TRUE(finder.check());
  TEST_ASSERT_GREATER_THAN_UINT32(20000, source.bytesRead);
  source.bytesRead = 0;
  finder.nearestMetres(point(0, 0), 80);
  TEST_ASSERT_LESS_THAN_UINT32(2500, source.bytesRead);
  source.file = buildFile(std::vector<GeoPoint>(5000, point(0.05, 0.05)));  // un'altra scheda
  source.file[source.file.size() - 1] ^= 1;
  TEST_ASSERT_TRUE(finder.nearestMetres(point(0.05, 0.05), 80) < 0);  // ricontrollata per intero
}

void test_attribution_fits_two_lines() {
  char first[40], second[40];
  splitAttribution("(c) OpenStreetMap contributors ODbL openstreetmap.org/copyright", first, second);
  TEST_ASSERT_EQUAL_STRING("(c) OpenStreetMap contributors ODbL", first);
  TEST_ASSERT_EQUAL_STRING("openstreetmap.org/copyright", second);
  splitAttribution("Fonte", first, second);
  TEST_ASSERT_EQUAL_STRING("Fonte", first);
  TEST_ASSERT_EQUAL_STRING("", second);
  splitAttribution(std::string(64, 'x').c_str(), first, second);
  TEST_ASSERT_EQUAL_UINT32(39, strlen(first));
  TEST_ASSERT_EQUAL_UINT32(25, strlen(second));
}

// --- Tutto insieme: MotionTracker, file e domanda ----------------------------------------------
struct Trip {
  MotionTracker motion;
  StationFinder& finder;
  RefuelWatch watch;
  double x, driven;
  uint32_t now, diary;
  int asked;
  bool was;
  explicit Trip(StationFinder& f) : finder(f), watch(f), x(0), driven(0), now(0), diary(1), asked(0), was(false) {}
  void sample(double shown, double kmh, bool fix = true) {
    const MotionTracker::Sample s = {now, fix, point(0, shown / 111195.08), static_cast<int32_t>(kmh / 3.6 * 1000), 9, 120};
    driven += motion.update(s);
    const Moment moment = {1800000000u + now / 1000, fix, s.position, 0};
    watch.update(now, motion, moment, driven, diary);
    if (watch.prompt().asking() && !was) ++asked;
    was = watch.prompt().asking();
    now += 1000;
  }
  void go(int seconds, double kmh) {
    for (int i = 0; i < seconds; ++i) sample(x += kmh / 3.6, kmh);
  }
  void driveTo(double target) {
    for (int kmh = 8; kmh < 72; kmh += 8) go(1, kmh);
    while (target - x > 20) go(1, 72);
    x = target;
  }
};

static std::string stationsAt(double first, double second) {
  std::vector<GeoPoint> stations;
  stations.push_back(point(0, first / 111195.08));
  stations.push_back(point(0, second / 111195.08));
  return buildFile(stations);
}

void test_watch_near_far_spikes_and_drift() {
  MemorySource source(stationsAt(5000, 40000));
  StationFinder finder(source);
  Trip t(finder);
  t.driveTo(5060);  // a 60 metri
  for (int i = 0; i < 170; ++i) t.sample(t.x + i * 0.5, i % 20 == 19 ? 9 : 1);
  TEST_ASSERT_EQUAL_INT(0, t.asked);
  TEST_ASSERT_EQUAL_INT(0, source.opens);  // prima dei tre minuti la scheda non si tocca
  for (int i = 170; i < 400; ++i) t.sample(t.x + i * 0.5, i % 20 == 19 ? 9 : 1);
  TEST_ASSERT_EQUAL_INT(1, t.asked);
  TEST_ASSERT_EQUAL_INT(1, source.opens);
  t.watch.prompt().answer(Answer::No);
  t.driveTo(20000);
  t.go(3600, 0);  // lontano da tutto: una ricerca sola in un'ora
  TEST_ASSERT_EQUAL_INT(1, t.asked);
  TEST_ASSERT_EQUAL_INT(2, source.opens);
  t.driveTo(40100);  // a 100 metri: troppo
  t.go(600, 0);
  TEST_ASSERT_EQUAL_INT(1, t.asked);
}

void test_watch_without_a_usable_file() {
  MemorySource source(stationsAt(5000, 40000));
  source.present = false;
  StationFinder finder(source);
  Trip t(finder);
  t.driveTo(5000);
  t.go(1800, 0);
  TEST_ASSERT_EQUAL_INT(0, t.asked);
  TEST_ASSERT_EQUAL_INT(1, source.opens);  // non insiste a ogni giro
  t.watch.prompt().refuelSavedManually();  // a mano si puo' sempre
  source.present = true;
  t.driveTo(40000);
  t.go(200, 0);
  TEST_ASSERT_EQUAL_INT(1, t.asked);  // rimessa la scheda, riprende
}

void test_watch_after_a_reboot() {
  MemorySource source(stationsAt(5000, 40000));
  StationFinder finder(source);
  Trip t(finder);  // riacceso al distributore
  t.x = 5000;
  t.go(3600, 0);
  TEST_ASSERT_EQUAL_INT(0, t.asked);
  TEST_ASSERT_EQUAL_INT(0, source.opens);
  t.driveTo(40000);
  t.go(200, 0);
  TEST_ASSERT_EQUAL_INT(1, t.asked);
}

void test_watch_belongs_to_one_diary() {
  MemorySource source(stationsAt(5000, 40000));
  StationFinder finder(source);
  Trip t(finder);
  t.diary = 0;
  t.driveTo(5000);
  t.go(400, 0);
  TEST_ASSERT_EQUAL_INT(0, source.opens);  // nessun diario: niente ricerche
  t.diary = 1;  // attivato durante la sosta: quella di prima non si chiede
  t.go(400, 0);
  TEST_ASSERT_EQUAL_INT(0, t.asked);
  t.driveTo(40000);
  t.go(200, 0);
  t.watch.prompt().answer(Answer::Later);
  TEST_ASSERT_TRUE(t.watch.prompt().hasDeferred());
  t.diary = 2;  // la sosta del vecchio diario non passa nel nuovo
  t.go(1, 0);
  TEST_ASSERT_FALSE(t.watch.prompt().hasDeferred());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_index_matches_brute_force);
  RUN_TEST(test_index_across_cell_borders_and_antimeridian);
  RUN_TEST(test_index_reads_little);
  RUN_TEST(test_index_rejects_damaged_files);
  RUN_TEST(test_index_requires_attribution);
  RUN_TEST(test_index_empty);
  RUN_TEST(test_index_reads_the_published_file);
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
  RUN_TEST(test_prompt_speed_spikes_do_not_restart_the_wait);
  RUN_TEST(test_prompt_drift_does_not_move_the_stop);
  RUN_TEST(test_prompt_silent_all_night_when_switched_on_parked);
  RUN_TEST(test_prompt_waits_for_the_signal);
  RUN_TEST(test_prompt_unanswered_frees_the_display);
  RUN_TEST(test_finder_missing_damaged_and_back);
  RUN_TEST(test_finder_never_trusts_a_damaged_file);
  RUN_TEST(test_finder_reads_everything_only_once);
  RUN_TEST(test_attribution_fits_two_lines);
  RUN_TEST(test_watch_near_far_spikes_and_drift);
  RUN_TEST(test_watch_without_a_usable_file);
  RUN_TEST(test_watch_after_a_reboot);
  RUN_TEST(test_watch_belongs_to_one_diary);
  return UNITY_END();
}
