// Posizioni SINTETICHE, in mezzo all'oceano. Litri, costi e chilometri inventati.
// Qui le righe non sono cifrate: la cifratura e' in test_vault.
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include <string>
#include <vector>

#include "DiaryReader.h"
#include "DiaryWriter.h"
#include "TripRecorder.h"

void setUp() {}
void tearDown() {}

// Conserva le righe, come farebbe la microSD; puo' rompersi a comando.
class Lines : public DiarySink {
 public:
  Lines() : next(1), broken(false) {}
  uint32_t nextNumber() override { return next; }
  bool append(uint32_t number, const char* text, size_t length) override {
    TEST_ASSERT_EQUAL_UINT32(next, number);
    ++next;
    if (broken) return false;
    rows.push_back({number, std::string(text, length)});
    return true;
  }
  struct Row {
    uint32_t number;
    std::string text;
  };
  std::vector<Row> rows;
  uint32_t next;
  bool broken;
};

static DiaryReader read(const Lines& lines) {
  DiaryReader reader;
  for (const Lines::Row& row : lines.rows) TEST_ASSERT_TRUE(reader.add(row.number, row.text.data(), row.text.size()));
  return reader;
}

static Moment at(uint32_t utc, uint32_t km) {
  const Moment m = {utc, true, {5000000, -12500000}, km * 1000};
  return m;
}
static const Moment kUnknown = {0, false, {0, 0}, 0};
static RefuelDetails details(uint32_t cl, uint32_t cents, uint32_t km, int8_t full) {
  const RefuelDetails d = {cl, cents, km, full};
  return d;
}

// --- Rifornimenti ------------------------------------------------------------------------
void test_refuel_line_and_meaning() {
  Lines lines;
  DiaryWriter w(lines);
  TEST_ASSERT_EQUAL_UINT32(1, w.addRefuel(at(1800000000u, 287654)));
  TEST_ASSERT_EQUAL_STRING("S1;1;1800000000;RF;p=5000000,-12500000;o=287654000", lines.rows[0].text.c_str());
  const DiaryReader r = read(lines);
  TEST_ASSERT_EQUAL_UINT32(1, r.pendingCount());
  TEST_ASSERT_EQUAL_UINT32(1800000000u, r.pending(0)->moment.utcSeconds);
  TEST_ASSERT_EQUAL_INT32(-12500000, r.pending(0)->moment.position.lonE7);
  TEST_ASSERT_EQUAL_UINT32(287654000, r.pending(0)->moment.odometerMetres);
}

void test_refuel_without_time_or_position() {
  Lines lines;
  DiaryWriter(lines).addRefuel(kUnknown);
  TEST_ASSERT_EQUAL_STRING("S1;1;0;RF", lines.rows[0].text.c_str());
  TEST_ASSERT_FALSE(read(lines).pending(0)->moment.hasPosition);
}

void test_completion_in_steps_without_reading() {
  Lines lines;
  DiaryWriter w(lines);
  const uint32_t id = w.addRefuel(at(1800000000u, 1000));
  TEST_ASSERT_NOT_EQUAL(0, w.completeRefuel(id, details(4550, 0, 0, -1)));
  TEST_ASSERT_EQUAL_UINT32(1, read(lines).pendingCount());
  w.completeRefuel(id, details(0, 8190, 0, -1));
  w.completeRefuel(id, details(0, 0, 1002, 1));
  w.completeRefuel(id, details(0, 8200, 0, -1));  // correzione: vale l'ultimo
  const DiaryReader r = read(lines);
  TEST_ASSERT_EQUAL_UINT32(0, r.pendingCount());
  TEST_ASSERT_EQUAL_UINT32(4550, r.findRefuel(id)->details.centilitres);
  TEST_ASSERT_EQUAL_UINT32(8200, r.findRefuel(id)->details.costCents);
  TEST_ASSERT_EQUAL_UINT32(1802, DiaryReader::milliEuroPerLitre(r.findRefuel(id)->details));
}

void test_completion_refuses_nonsense() {
  Lines lines;
  DiaryWriter w(lines);
  TEST_ASSERT_EQUAL_UINT32(0, w.completeRefuel(0, details(1, 1, 1, 1)));
  TEST_ASSERT_EQUAL_UINT32(0, w.completeRefuel(1, details(0, 0, 0, -1)));
  TEST_ASSERT_EQUAL_UINT32(0, lines.rows.size());
  TEST_ASSERT_EQUAL_UINT32(0, DiaryReader::milliEuroPerLitre(details(4550, 0, 0, 1)));
}

void test_longest_line_fits() {
  Lines lines;
  lines.next = UINT32_MAX - 2;
  DiaryWriter w(lines);
  const Moment widest = {UINT32_MAX, true, {-900000000, -1800000000}, UINT32_MAX};
  TEST_ASSERT_NOT_EQUAL(0, w.depart(widest, UINT32_MAX));
  TEST_ASSERT_NOT_EQUAL(0, w.completeRefuel(UINT32_MAX, details(UINT32_MAX, UINT32_MAX, UINT32_MAX, 1)));
}

// --- Calcoli, per la companion ---------------------------------------------------------------
void test_consumption_full_to_full() {
  Lines lines;
  DiaryWriter w(lines);
  FuelStats stats;
  const uint32_t a = w.addRefuel(kUnknown);
  const uint32_t b = w.addRefuel(kUnknown);
  const uint32_t c = w.addRefuel(kUnknown);
  w.completeRefuel(a, details(6000, 10800, 100000, 1));
  w.completeRefuel(c, details(4000, 7600, 100500, 1));
  TEST_ASSERT_FALSE(read(lines).fuelStats(a, stats));  // nessun pieno precedente
  TEST_ASSERT_FALSE(read(lines).fuelStats(c, stats));  // b e' ancora da completare
  w.completeRefuel(b, details(2000, 3400, 100300, 0));  // parziale
  const DiaryReader r = read(lines);
  TEST_ASSERT_TRUE(r.latestFuelStats(stats));
  TEST_ASSERT_EQUAL_UINT32(500, stats.kilometres);
  TEST_ASSERT_EQUAL_UINT32(6000, stats.centilitres);  // parziale + pieno finale
  TEST_ASSERT_EQUAL_UINT32(12000, stats.milliLitresPer100Km());
  TEST_ASSERT_EQUAL_UINT32(220, stats.tenthCentsPerKm());  // 110 euro / 500 km
  TEST_ASSERT_FALSE(r.fuelStats(b, stats));  // non e' un pieno
}

void test_consumption_needs_growing_odometer() {
  Lines lines;
  DiaryWriter w(lines);
  FuelStats stats;
  w.completeRefuel(w.addRefuel(kUnknown), details(6000, 10800, 100000, 1));
  w.completeRefuel(w.addRefuel(kUnknown), details(4000, 7600, 100000, 1));
  TEST_ASSERT_FALSE(read(lines).latestFuelStats(stats));
}

// --- Lettore -----------------------------------------------------------------------------------
void test_reader_rejects_and_tolerates() {
  DiaryReader r;
  const auto add = [&r](uint32_t number, const std::string& text) { return r.add(number, text.data(), text.size()); };
  TEST_ASSERT_FALSE(add(1, ""));
  TEST_ASSERT_FALSE(add(1, "ciao"));
  TEST_ASSERT_FALSE(add(1, "S9;1;0;RF"));
  TEST_ASSERT_FALSE(add(2, "S1;1;0;RF"));  // numero interno diverso da quello esterno
  TEST_ASSERT_FALSE(add(1, "S1;1;0;RF;o=-5"));
  TEST_ASSERT_FALSE(add(1, "S1;1;0;RF;p=1"));
  TEST_ASSERT_FALSE(add(1, std::string("S1;1;0;RF\0x", 11)));
  TEST_ASSERT_FALSE(add(1, std::string(500, 'x')));
  TEST_ASSERT_TRUE(add(1, "S1;1;0;ZZ;q=nuovo"));  // tipo di una versione futura
  TEST_ASSERT_TRUE(add(3, "S1;3;0;RF;z=9;o=5000"));
  TEST_ASSERT_TRUE(add(3, "S1;3;0;RF"));  // doppione
  TEST_ASSERT_EQUAL_UINT32(1, r.refuelCount());
  TEST_ASSERT_EQUAL_UINT32(5000, r.refuel(0).moment.odometerMetres);
}

void test_reader_limits_keep_pending() {
  Lines lines;
  DiaryWriter w(lines);
  const uint32_t first = w.addRefuel(kUnknown);  // resta da completare
  for (uint32_t i = 0; i < 200; ++i) {
    w.completeRefuel(w.addRefuel(kUnknown), details(5000, 9000, 1000 + i * 400, 1));
    w.addStop(kUnknown);
  }
  const DiaryReader r = read(lines);
  TEST_ASSERT_EQUAL_UINT32(DiaryReader::kMaxRefuels, r.refuelCount());
  TEST_ASSERT_EQUAL_UINT32(DiaryReader::kMaxStops, r.stopCount());
  TEST_ASSERT_TRUE(r.findRefuel(first) != nullptr);
  TEST_ASSERT_EQUAL_UINT32(1, r.pendingCount());
}

// --- Viaggi e soste dalla velocita' --------------------------------------------------------
typedef TripTracker::Event TripEvent;
struct Run {
  TripTracker tracker;
  uint32_t now;
  int departed, stopped, ended;
  Run() : now(1), departed(0), stopped(0), ended(0) {}
  void go(uint32_t seconds, double kmh, bool fresh = true) {
    for (uint32_t i = 0; i < seconds; ++i, now += 1000) {
      const TripEvent e = tracker.update(now, fresh, static_cast<int32_t>(kmh * 1000 / 3.6));
      departed += e == TripEvent::Departed;
      stopped += e == TripEvent::Stopped;
      ended += e == TripEvent::TripEnded;
    }
  }
};

void test_tracker_trip_with_traffic_light_and_stop() {
  Run r;
  r.go(600, 0);
  TEST_ASSERT_EQUAL_INT(0, r.departed);
  r.go(1200, 60);
  TEST_ASSERT_EQUAL_INT(1, r.departed);
  r.go(120, 0);  // semaforo
  r.go(600, 60);
  TEST_ASSERT_EQUAL_INT(0, r.stopped);
  const uint32_t halt = r.now;
  r.go(900, 0.5);  // sosta
  TEST_ASSERT_EQUAL_INT(1, r.stopped);
  TEST_ASSERT_EQUAL_UINT32(halt, r.tracker.haltMs());
  r.go(5, 20);  // spostato nel parcheggio
  r.go(60, 0);
  TEST_ASSERT_EQUAL_INT(1, r.departed);
  r.go(600, 60);
  TEST_ASSERT_EQUAL_INT(2, r.departed);
  r.go(5 * 3600, 0);
  TEST_ASSERT_EQUAL_INT(2, r.stopped);
  TEST_ASSERT_EQUAL_INT(1, r.ended);
}

void test_tracker_tunnel_is_not_a_stop() {
  Run r;
  r.go(600, 60);
  r.go(900, 0, false);
  r.go(600, 60);
  TEST_ASSERT_EQUAL_INT(1, r.departed);
  TEST_ASSERT_EQUAL_INT(0, r.stopped);
}

void test_tracker_resume_after_power_off() {
  Run r;
  r.go(600, 0);
  TEST_ASSERT_EQUAL_INT(0, r.stopped);  // la sosta era gia' annotata prima di spegnere
  r.go(60, 40);
  TEST_ASSERT_EQUAL_INT(1, r.departed);
}

// --- Dal movimento al diario ---------------------------------------------------------------
// Un'accensione. Le righe sopravvivono, la memoria del dispositivo no.
struct Journey {
  DiaryWriter diary;
  TripRecorder recorder;
  uint32_t now, utc;
  double metres;
  Journey(Lines& lines, uint32_t startUtc, double startMetres = 1000000)
      : diary(lines), recorder(diary), now(1), utc(startUtc), metres(startMetres) {}
  void go(uint32_t seconds, double kmh, bool clock = true) {
    for (uint32_t i = 0; i < seconds; ++i, now += 1000, ++utc) {
      metres += kmh / 3.6;
      const Moment m = {clock ? utc : 0, true, {0, 0}, static_cast<uint32_t>(metres)};
      recorder.update(now, true, static_cast<int32_t>(kmh / 3.6 * 1000), m);
    }
  }
};

void test_journey_with_stop() {
  Lines lines;
  Journey j(lines, 1800000000u);
  j.go(3600, 60);
  TEST_ASSERT_TRUE(read(lines).trip().open);
  const uint32_t halt = j.utc;
  j.go(1200, 0);
  TEST_ASSERT_EQUAL_UINT32(halt, read(lines).stop(0).moment.utcSeconds);  // l'inizio, non 5 minuti dopo
  j.go(600, 60);
  TEST_ASSERT_TRUE(read(lines).stop(0).ended);
  TEST_ASSERT_EQUAL_UINT32(20, read(lines).stop(0).minutes);
  TEST_ASSERT_EQUAL_UINT32(1, read(lines).trip().id);  // una sosta breve non spezza il viaggio
  j.go(5 * 3600, 0);
  const DiaryReader r = read(lines);
  TEST_ASSERT_FALSE(r.trip().open);
  TEST_ASSERT_EQUAL_UINT32(r.stop(1).moment.utcSeconds, r.trip().end.utcSeconds);
  TEST_ASSERT_EQUAL_UINT32(0, j.recorder.lostEvents());
}

void test_journey_switched_off_overnight() {
  Lines lines;
  Journey first(lines, 1800000000u);
  first.go(3600, 60);
  first.go(400, 0);  // sosta annotata, poi si toglie corrente
  Journey second(lines, first.utc + 10 * 3600, first.metres);
  second.go(600, 60);
  const DiaryReader r = read(lines);
  TEST_ASSERT_TRUE(r.stop(0).ended);
  TEST_ASSERT_UINT32_WITHIN(1, 606, r.stop(0).minutes);
  TEST_ASSERT_TRUE(r.trip().open);
  TEST_ASSERT_NOT_EQUAL(1, r.trip().id);  // un viaggio nuovo
}

void test_journey_restart_while_driving() {
  Lines lines;
  Journey first(lines, 1800000000u);
  first.go(600, 60);
  Journey second(lines, first.utc + 5, first.metres);  // calo di tensione in marcia
  second.go(600, 60);
  TEST_ASSERT_EQUAL_UINT32(1, read(lines).trip().id);  // stesso viaggio
}

void test_journey_without_clock() {
  Lines lines;
  Journey j(lines, 1800000000u);
  j.go(600, 60, false);
  j.go(1200, 0, false);
  j.go(600, 60, false);
  TEST_ASSERT_EQUAL_UINT32(20, read(lines).stop(0).minutes);  // dal tempo di accensione
}

void test_journey_counts_unsaved_events() {
  Lines lines;
  Journey j(lines, 1800000000u);
  lines.broken = true;
  j.go(600, 60);
  j.go(600, 0);
  TEST_ASSERT_EQUAL_UINT32(2, j.recorder.lostEvents());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_refuel_line_and_meaning);
  RUN_TEST(test_refuel_without_time_or_position);
  RUN_TEST(test_completion_in_steps_without_reading);
  RUN_TEST(test_completion_refuses_nonsense);
  RUN_TEST(test_longest_line_fits);
  RUN_TEST(test_consumption_full_to_full);
  RUN_TEST(test_consumption_needs_growing_odometer);
  RUN_TEST(test_reader_rejects_and_tolerates);
  RUN_TEST(test_reader_limits_keep_pending);
  RUN_TEST(test_tracker_trip_with_traffic_light_and_stop);
  RUN_TEST(test_tracker_tunnel_is_not_a_stop);
  RUN_TEST(test_tracker_resume_after_power_off);
  RUN_TEST(test_journey_with_stop);
  RUN_TEST(test_journey_switched_off_overnight);
  RUN_TEST(test_journey_restart_while_driving);
  RUN_TEST(test_journey_without_clock);
  RUN_TEST(test_journey_counts_unsaved_events);
  return UNITY_END();
}
