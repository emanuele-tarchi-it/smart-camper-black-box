// Posizioni SINTETICHE, in mezzo all'oceano. Litri, costi e chilometri inventati.
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include <string>

#include "Crc32.h"
#include "Diary.h"
#include "DiaryMenu.h"
#include "TripRecorder.h"

void setUp() {}
void tearDown() {}

// Una microSD finta: puo' rompersi a comando dopo un certo numero di byte.
class FakeCard : public DiarySink {
 public:
  FakeCard() : failAfter(-1) {}
  bool append(const char* data, size_t length) override {
    if (failAfter < 0) {
      file.append(data, length);
      return true;
    }
    file.append(data, static_cast<size_t>(failAfter) < length ? static_cast<size_t>(failAfter) : length);
    return false;
  }
  std::string file;
  int failAfter;
};

static void reload(Diary& diary, const std::string& file, size_t chunk = 7) {
  diary.beginLoad();
  for (size_t at = 0; at < file.size(); at += chunk) {
    diary.load(file.data() + at, file.size() - at < chunk ? file.size() - at : chunk);
  }
  diary.finishLoad();
}

static Moment at(uint32_t utc, uint32_t km) {
  const Moment m = {utc, true, {5000000, -12500000}, km * 1000};
  return m;
}
static const Moment kUnknown = {0, false, {0, 0}, 0};
static const RefuelDetails kNothing = {0, 0, 0, -1};
static RefuelDetails details(uint32_t cl, uint32_t cents, uint32_t km, int8_t full) {
  const RefuelDetails d = {cl, cents, km, full};
  return d;
}

// --- Rifornimenti da completare -------------------------------------------------------
void test_refuel_is_saved_immediately_as_pending() {
  FakeCard card;
  Diary diary(card);
  const uint32_t id = diary.addRefuel(at(1800000000u, 287654));
  TEST_ASSERT_EQUAL_UINT32(1, id);
  TEST_ASSERT_EQUAL_UINT32(1, diary.pendingCount());
  TEST_ASSERT_TRUE(card.file.find("S1;1;1800000000;RF;p=5000000,-12500000;o=287654000;*") == 0);

  FakeCard other;
  Diary again(other);
  reload(again, card.file);
  TEST_ASSERT_EQUAL_UINT32(1, again.pendingCount());
  const Refuel* r = again.pending(0);
  TEST_ASSERT_EQUAL_UINT32(1800000000u, r->moment.utcSeconds);
  TEST_ASSERT_TRUE(r->moment.hasPosition);
  TEST_ASSERT_EQUAL_INT32(-12500000, r->moment.position.lonE7);
  TEST_ASSERT_EQUAL_UINT32(287654000, r->moment.odometerMetres);
}

void test_refuel_without_time_or_position() {
  FakeCard card;
  Diary diary(card);
  TEST_ASSERT_NOT_EQUAL(0, diary.addRefuel(kUnknown));
  Diary again(card);
  reload(again, card.file);
  TEST_ASSERT_EQUAL_UINT32(1, again.pendingCount());
  TEST_ASSERT_FALSE(again.pending(0)->moment.hasPosition);
}

void test_completion_in_steps() {
  FakeCard card;
  Diary diary(card);
  const uint32_t id = diary.addRefuel(at(1800000000u, 1000));
  TEST_ASSERT_NOT_EQUAL(0, diary.completeRefuel(id, details(4550, 0, 0, -1)));
  TEST_ASSERT_EQUAL_UINT32(1, diary.pendingCount());
  TEST_ASSERT_NOT_EQUAL(0, diary.completeRefuel(id, details(0, 8190, 0, -1)));
  TEST_ASSERT_NOT_EQUAL(0, diary.completeRefuel(id, details(0, 0, 1002, 1)));
  TEST_ASSERT_EQUAL_UINT32(0, diary.pendingCount());
  Diary again(card);
  reload(again, card.file);
  const Refuel* r = again.findRefuel(id);
  TEST_ASSERT_EQUAL_UINT32(4550, r->details.centilitres);
  TEST_ASSERT_EQUAL_UINT32(8190, r->details.costCents);
  TEST_ASSERT_EQUAL_UINT32(1002, r->details.odometerKm);
  TEST_ASSERT_EQUAL_UINT32(1800, Diary::milliEuroPerLitre(r->details));
}

void test_completion_refuses_nonsense() {
  FakeCard card;
  Diary diary(card);
  TEST_ASSERT_EQUAL_UINT32(0, diary.completeRefuel(1, details(1, 1, 1, 1)));
  const uint32_t id = diary.addRefuel(kUnknown);
  TEST_ASSERT_EQUAL_UINT32(0, diary.completeRefuel(id, kNothing));
  TEST_ASSERT_EQUAL_UINT32(0, Diary::milliEuroPerLitre(details(4550, 0, 0, 1)));
}

// --- Calcoli ---------------------------------------------------------------------------
void test_consumption_full_to_full() {
  FakeCard card;
  Diary d(card);
  FuelStats stats;
  const uint32_t a = d.addRefuel(kUnknown);
  const uint32_t b = d.addRefuel(kUnknown);
  const uint32_t c = d.addRefuel(kUnknown);
  d.completeRefuel(a, details(6000, 10800, 100000, 1));
  TEST_ASSERT_FALSE(d.fuelStats(a, stats));  // nessun pieno precedente
  d.completeRefuel(c, details(4000, 7600, 100500, 1));
  TEST_ASSERT_FALSE(d.fuelStats(c, stats));  // b e' ancora da completare
  TEST_ASSERT_FALSE(d.latestFuelStats(stats));
  d.completeRefuel(b, details(2000, 3400, 100300, 0));  // parziale
  TEST_ASSERT_TRUE(d.fuelStats(c, stats));
  TEST_ASSERT_EQUAL_UINT32(500, stats.kilometres);
  TEST_ASSERT_EQUAL_UINT32(6000, stats.centilitres);  // parziale + pieno finale
  TEST_ASSERT_EQUAL_UINT32(12000, stats.milliLitresPer100Km());
  TEST_ASSERT_EQUAL_UINT32(220, stats.tenthCentsPerKm());  // 110 euro / 500 km
  TEST_ASSERT_FALSE(d.fuelStats(b, stats));  // non e' un pieno
  TEST_ASSERT_TRUE(d.latestFuelStats(stats));
}

void test_consumption_needs_growing_odometer() {
  FakeCard card;
  Diary d(card);
  FuelStats stats;
  const uint32_t a = d.addRefuel(kUnknown);
  const uint32_t b = d.addRefuel(kUnknown);
  d.completeRefuel(a, details(6000, 10800, 100000, 1));
  d.completeRefuel(b, details(4000, 7600, 100000, 1));
  TEST_ASSERT_FALSE(d.fuelStats(b, stats));
}

// --- Soste -----------------------------------------------------------------------------
void test_stop_becomes_refuel_in_its_own_place() {
  FakeCard card;
  Diary d(card);
  const uint32_t stop = d.addStop(at(1800000000u, 1000));
  TEST_ASSERT_TRUE(d.openStop() != nullptr);
  d.endStop(stop, 12);
  TEST_ASSERT_TRUE(d.openStop() == nullptr);
  TEST_ASSERT_EQUAL_UINT32(0, d.endStop(stop, 13));
  const uint32_t later = d.addRefuel(at(1800090000u, 1400));
  const uint32_t converted = d.refuelFromStop(stop);
  TEST_ASSERT_NOT_EQUAL(0, converted);
  TEST_ASSERT_EQUAL_UINT32(0, d.refuelFromStop(stop));  // una volta sola
  Diary again(card);
  reload(again, card.file);
  TEST_ASSERT_EQUAL_UINT32(2, again.refuelCount());
  TEST_ASSERT_EQUAL_UINT32(converted, again.refuel(0).id);  // prima, perche' e' successo prima
  TEST_ASSERT_EQUAL_UINT32(1800000000u, again.refuel(0).moment.utcSeconds);
  TEST_ASSERT_EQUAL_UINT32(1000000, again.refuel(0).moment.odometerMetres);
  TEST_ASSERT_EQUAL_UINT32(later, again.refuel(1).id);
  TEST_ASSERT_TRUE(again.stop(0).converted);
  TEST_ASSERT_EQUAL_UINT32(12, again.stop(0).minutes);
}

void test_trip_and_notes() {
  FakeCard card;
  Diary d(card);
  TEST_ASSERT_EQUAL_UINT32(0, d.endTrip(kUnknown));
  const uint32_t trip = d.startTrip(at(1800000000u, 1000));
  TEST_ASSERT_EQUAL_UINT32(0, d.startTrip(kUnknown));
  TEST_ASSERT_NOT_EQUAL(0, d.addNote(trip, "sole; 100% *bello*\n"));
  TEST_ASSERT_EQUAL_UINT32(0, d.addNote(999, "senza evento"));
  TEST_ASSERT_EQUAL_UINT32(0, d.addNote(trip, std::string(81, 'x').c_str()));
  TEST_ASSERT_TRUE(card.file.find("t=sole%3B 100%25 %2Abello%2A%0A;") != std::string::npos);
  // 80 caratteri tutti da proteggere non stanno in una riga: rifiutata, non tagliata.
  TEST_ASSERT_EQUAL_UINT32(0, d.addNote(trip, std::string(80, ';').c_str()));
  d.endTrip(at(1800010000u, 1200));
  Diary again(card);
  reload(again, card.file);
  TEST_ASSERT_FALSE(again.trip().open);
  TEST_ASSERT_EQUAL_UINT32(1200000, again.trip().end.odometerMetres);
  TEST_ASSERT_EQUAL_UINT32(0, again.badLines());
}

// --- File rovinati ----------------------------------------------------------------------
static std::string sampleFile(Diary& d, FakeCard& card) {
  d.startTrip(at(1800000000u, 1000));
  const uint32_t stop = d.addStop(at(1800003600u, 1050));
  d.endStop(stop, 20);
  const uint32_t refuel = d.addRefuel(at(1800007200u, 1100));
  d.completeRefuel(refuel, details(5000, 9000, 1101, 1));
  d.addRefuel(at(1800090000u, 1500));
  return card.file;
}

void test_power_loss_at_every_byte() {
  // Il file viene tagliato in ogni punto possibile. Devono valere sempre: nessuna
  // riga inventata, e cio' che si scrive dopo si rilegge.
  FakeCard card;
  Diary original(card);
  const std::string file = sampleFile(original, card);
  for (size_t cut = 0; cut <= file.size(); ++cut) {
    FakeCard broken;
    broken.file = file.substr(0, cut);
    Diary d(broken);
    reload(d, broken.file, 64);
    TEST_ASSERT_TRUE(d.badLines() <= 1);
    const size_t before = d.refuelCount();
    const uint32_t id = d.addRefuel(at(1800100000u, 1600));
    TEST_ASSERT_NOT_EQUAL(0, id);
    Diary again(broken);
    reload(again, broken.file, 64);
    TEST_ASSERT_EQUAL_UINT32(before + 1, again.refuelCount());
    TEST_ASSERT_TRUE(again.findRefuel(id) != nullptr);
    TEST_ASSERT_TRUE(again.badLines() <= 1);
  }
}

void test_every_corrupted_byte_loses_at_most_two_lines() {
  FakeCard card;
  Diary original(card);
  const std::string file = sampleFile(original, card);
  const uint32_t lines = original.goodLines() + 6;
  for (size_t i = 0; i < file.size(); ++i) {
    std::string bad = file;
    bad[i] = static_cast<char>(bad[i] ^ 0x01);
    Diary d(card);
    reload(d, bad, 64);
    TEST_ASSERT_TRUE(d.badLines() >= 1);
    TEST_ASSERT_TRUE(d.goodLines() >= lines - 2);  // "a capo" rovinato: due righe fuse
  }
}

void test_failed_write_changes_nothing_and_recovers() {
  FakeCard card;
  Diary d(card);
  d.addRefuel(kUnknown);
  card.failAfter = 9;
  TEST_ASSERT_EQUAL_UINT32(0, d.addRefuel(kUnknown));
  TEST_ASSERT_EQUAL_UINT32(1, d.refuelCount());
  card.failAfter = 1000;  // scritta tutta, ma la conferma non e' arrivata
  TEST_ASSERT_EQUAL_UINT32(0, d.addRefuel(kUnknown));
  card.failAfter = -1;
  const uint32_t id = d.addRefuel(kUnknown);
  TEST_ASSERT_NOT_EQUAL(0, id);
  Diary again(card);
  reload(again, card.file);
  TEST_ASSERT_TRUE(again.findRefuel(id) != nullptr);
  TEST_ASSERT_EQUAL_UINT32(1, again.badLines());
  TEST_ASSERT_EQUAL_UINT32(3, again.refuelCount());  // compresa quella dubbia: meglio di perderla
}

void test_garbage_and_foreign_files() {
  FakeCard card;
  Diary d(card);
  reload(d, std::string(5000, '\xFF') + "\n\n\r\nciao\nS1;1;0;RF;*00000000\n");
  TEST_ASSERT_EQUAL_UINT32(0, d.refuelCount());
  TEST_ASSERT_EQUAL_UINT32(0, d.goodLines());
  TEST_ASSERT_EQUAL_UINT32(3, d.badLines());
}

static std::string signedLine(const std::string& body) {
  char tail[16];
  snprintf(tail, sizeof(tail), ";*%08lX", static_cast<unsigned long>(crc32(body.data(), body.size())));
  return body + tail + "\n";
}

void test_unknown_types_and_keys_are_tolerated() {
  FakeCard card;
  Diary d(card);
  reload(d, signedLine("S1;1;0;ZZ;q=nuovo") + signedLine("S1;2;0;RF;z=9;o=5000") + signedLine("S1;2;0;RF") +
                signedLine("S1;3;0;RF;o=-5") + signedLine("S1;3;0;RF;p=1") + signedLine("S9;3;0;RF"));
  TEST_ASSERT_EQUAL_UINT32(3, d.goodLines());
  TEST_ASSERT_EQUAL_UINT32(3, d.badLines());
  TEST_ASSERT_EQUAL_UINT32(1, d.refuelCount());  // il doppione non conta due volte
  TEST_ASSERT_EQUAL_UINT32(5000, d.refuel(0).moment.odometerMetres);
}

void test_windows_line_endings() {
  FakeCard card;
  Diary d(card);
  d.addRefuel(kUnknown);
  std::string file = card.file;
  file.insert(file.size() - 1, "\r");
  Diary again(card);
  reload(again, file);
  TEST_ASSERT_EQUAL_UINT32(1, again.refuelCount());
}

void test_memory_limits_keep_pending() {
  FakeCard card;
  Diary d(card);
  const uint32_t first = d.addRefuel(kUnknown);  // resta da completare
  for (int i = 0; i < 200; ++i) {
    const uint32_t id = d.addRefuel(kUnknown);
    d.completeRefuel(id, details(5000, 9000, 1000 + static_cast<uint32_t>(i) * 400, 1));
    d.addStop(kUnknown);
  }
  TEST_ASSERT_EQUAL_UINT32(Diary::kMaxRefuels, d.refuelCount());
  TEST_ASSERT_EQUAL_UINT32(Diary::kMaxStops, d.stopCount());
  TEST_ASSERT_TRUE(d.findRefuel(first) != nullptr);
  TEST_ASSERT_EQUAL_UINT32(1, d.pendingCount());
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
  r.tracker.resume(true);
  r.go(600, 0);
  TEST_ASSERT_EQUAL_INT(0, r.stopped);  // la sosta c'era gia'
  r.go(60, 40);
  TEST_ASSERT_EQUAL_INT(1, r.departed);
}

// --- Dal movimento al diario ---------------------------------------------------------------
struct Journey {
  FakeCard card;
  Diary diary;
  TripRecorder recorder;
  uint32_t now, utc;
  double metres;
  explicit Journey(const std::string& file = "", uint32_t startUtc = 1800000000u, double startMetres = 1000000)
      : diary(card), recorder(diary), now(1), utc(startUtc), metres(startMetres) {
    card.file = file;
    reload(diary, file, 64);
    recorder.begin();
  }
  void go(uint32_t seconds, double kmh) {
    for (uint32_t i = 0; i < seconds; ++i, now += 1000, ++utc) {
      metres += kmh / 3.6;
      Moment m = {utc, true, {0, 0}, static_cast<uint32_t>(metres)};
      recorder.update(now, true, static_cast<int32_t>(kmh / 3.6 * 1000), m);
    }
  }
};

void test_journey_with_stop() {
  Journey j;
  j.go(3600, 60);
  TEST_ASSERT_TRUE(j.diary.trip().open);
  const uint32_t halt = j.utc;
  j.go(1200, 0);
  TEST_ASSERT_EQUAL_UINT32(1, j.diary.stopCount());
  TEST_ASSERT_EQUAL_UINT32(halt, j.diary.stop(0).moment.utcSeconds);  // l'inizio, non 5 minuti dopo
  j.go(600, 60);
  TEST_ASSERT_TRUE(j.diary.stop(0).ended);
  TEST_ASSERT_EQUAL_UINT32(20, j.diary.stop(0).minutes);
  TEST_ASSERT_TRUE(j.diary.trip().open);  // una sosta breve non spezza il viaggio
  TEST_ASSERT_EQUAL_UINT32(1, j.diary.trip().id);
  j.go(5 * 3600, 0);
  TEST_ASSERT_FALSE(j.diary.trip().open);
  TEST_ASSERT_EQUAL_UINT32(j.diary.stop(1).moment.utcSeconds, j.diary.trip().end.utcSeconds);
  TEST_ASSERT_EQUAL_UINT32(0, j.recorder.lostEvents());
}

void test_journey_switched_off_overnight() {
  Journey first;
  first.go(3600, 60);
  first.go(400, 0);  // sosta registrata, poi si toglie corrente
  const uint32_t trip = first.diary.trip().id;
  Journey second(first.card.file, first.utc + 10 * 3600, first.metres);
  TEST_ASSERT_TRUE(second.diary.openStop() != nullptr);
  second.go(600, 60);
  TEST_ASSERT_TRUE(second.diary.stop(0).ended);
  TEST_ASSERT_UINT32_WITHIN(1, 606, second.diary.stop(0).minutes);
  TEST_ASSERT_TRUE(second.diary.trip().open);
  TEST_ASSERT_NOT_EQUAL(trip, second.diary.trip().id);  // un viaggio nuovo
}

void test_journey_counts_unsaved_events() {
  Journey j;
  j.card.failAfter = 0;
  j.go(600, 60);
  TEST_ASSERT_EQUAL_UINT32(1, j.recorder.lostEvents());
  TEST_ASSERT_FALSE(j.diary.trip().open);
}

// --- Menu -------------------------------------------------------------------------------------
static MenuView look(const DiaryMenu& menu) {
  MenuView v;
  menu.view(v);
  return v;
}

static void typeNumber(DiaryMenu& menu, const char* digits) {  // partendo da zeri
  for (const char* p = digits; *p; ++p) {
    for (int i = 0; i < *p - '0'; ++i) menu.pressA();
    menu.pressC();
  }
}

void test_menu_refuel_now_then_complete() {
  FakeCard card;
  Diary d(card);
  DiaryMenu menu(d);
  const Moment now = at(1782036672u, 287654);
  menu.start();
  TEST_ASSERT_EQUAL_UINT32(2, look(menu).lineCount);
  menu.pressB(now);
  TEST_ASSERT_EQUAL_STRING("RIFORNIMENTO SALVATO", look(menu).title);
  menu.pressB(now);
  TEST_ASSERT_FALSE(menu.open());

  menu.start();
  TEST_ASSERT_EQUAL_STRING("Da completare: 1", look(menu).lines[1]);
  menu.pressC();
  menu.pressB(now);
  TEST_ASSERT_EQUAL_STRING("21/06 10:11  287654 km", look(menu).lines[0]);
  menu.pressB(now);
  TEST_ASSERT_TRUE(look(menu).editing);
  typeNumber(menu, "04550");
  menu.pressB(now);
  TEST_ASSERT_EQUAL_STRING("euro", look(menu).unit);
  typeNumber(menu, "08190");
  menu.pressB(now);
  TEST_ASSERT_EQUAL_STRING("KM DEL CRUSCOTTO?", look(menu).title);
  menu.pressB(now);
  TEST_ASSERT_EQUAL_UINT32(287654, menu.editor().value());  // parte dalla stima
  menu.pressB(now);
  TEST_ASSERT_EQUAL_STRING("Si', pieno", look(menu).lines[0]);
  menu.pressB(now);
  TEST_ASSERT_EQUAL_STRING("RIFORNIMENTO COMPLETO", look(menu).title);
  TEST_ASSERT_EQUAL_UINT32(0, d.pendingCount());
  TEST_ASSERT_EQUAL_UINT32(4550, d.refuel(0).details.centilitres);
  TEST_ASSERT_EQUAL_UINT32(8190, d.refuel(0).details.costCents);
}

void test_menu_unknown_odometer_is_never_filled_with_the_estimate() {
  FakeCard card;
  Diary d(card);
  DiaryMenu menu(d);
  d.addRefuel(at(0, 287654));
  menu.start();
  menu.pressC();
  menu.pressB(kUnknown);
  menu.pressB(kUnknown);
  typeNumber(menu, "04000");
  menu.pressB(kUnknown);
  menu.pressB(kUnknown);  // costo a zero: non lo so
  menu.pressC();          // "Non li so"
  menu.pressB(kUnknown);
  menu.pressB(kUnknown);
  TEST_ASSERT_EQUAL_STRING("SALVATO IN PARTE", look(menu).title);
  TEST_ASSERT_EQUAL_UINT32(1, d.pendingCount());
  TEST_ASSERT_EQUAL_UINT32(4000, d.pending(0)->details.centilitres);
  TEST_ASSERT_EQUAL_UINT32(0, d.pending(0)->details.odometerKm);
}

void test_menu_convert_stop() {
  FakeCard card;
  Diary d(card);
  DiaryMenu menu(d);
  d.addStop(at(1782036672u, 100));
  d.addStop(at(1782040272u, 150));
  menu.start();
  menu.pressC();
  TEST_ASSERT_EQUAL_STRING("Era un rifornimento", look(menu).lines[1]);
  menu.pressB(kUnknown);
  TEST_ASSERT_EQUAL_STRING("21/06 11:11  150 km", look(menu).lines[0]);  // la piu' recente
  menu.pressC();
  menu.pressB(kUnknown);
  TEST_ASSERT_EQUAL_UINT32(1, d.pendingCount());
  TEST_ASSERT_EQUAL_UINT32(100000, d.pending(0)->moment.odometerMetres);
}

void test_menu_says_when_the_card_fails() {
  FakeCard card;
  Diary d(card);
  DiaryMenu menu(d);
  card.failAfter = 0;
  menu.start();
  menu.pressB(kUnknown);
  TEST_ASSERT_EQUAL_STRING("NON SALVATO", look(menu).title);
  TEST_ASSERT_EQUAL_UINT32(0, d.refuelCount());
}

void test_menu_long_list_scrolls_and_wraps() {
  FakeCard card;
  Diary d(card);
  DiaryMenu menu(d);
  for (uint32_t i = 0; i < 9; ++i) d.addRefuel(at(0, i));
  menu.start();
  menu.pressC();
  menu.pressB(kUnknown);
  for (int i = 0; i < 9; ++i) menu.pressC();
  MenuView v = look(menu);
  TEST_ASSERT_EQUAL_UINT32(5, v.lineCount);
  TEST_ASSERT_EQUAL_UINT32(4, v.selected);
  TEST_ASSERT_EQUAL_STRING("Indietro", v.lines[4]);
  menu.pressC();
  TEST_ASSERT_EQUAL_STRING("ora ignota  0 km", look(menu).lines[0]);
  menu.pressA();
  menu.pressB(kUnknown);
  TEST_ASSERT_EQUAL_STRING("DIARIO", look(menu).title);
}

void test_date_formatting() {
  char out[16];
  formatDateTime(out, sizeof(out), 951782400u);
  TEST_ASSERT_EQUAL_STRING("29/02 00:00", out);
  formatDateTime(out, sizeof(out), 1798761599u);
  TEST_ASSERT_EQUAL_STRING("31/12 23:59", out);
  formatDateTime(out, sizeof(out), 1798761600u);
  TEST_ASSERT_EQUAL_STRING("01/01 00:00", out);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_refuel_is_saved_immediately_as_pending);
  RUN_TEST(test_refuel_without_time_or_position);
  RUN_TEST(test_completion_in_steps);
  RUN_TEST(test_completion_refuses_nonsense);
  RUN_TEST(test_consumption_full_to_full);
  RUN_TEST(test_consumption_needs_growing_odometer);
  RUN_TEST(test_stop_becomes_refuel_in_its_own_place);
  RUN_TEST(test_trip_and_notes);
  RUN_TEST(test_power_loss_at_every_byte);
  RUN_TEST(test_every_corrupted_byte_loses_at_most_two_lines);
  RUN_TEST(test_failed_write_changes_nothing_and_recovers);
  RUN_TEST(test_garbage_and_foreign_files);
  RUN_TEST(test_unknown_types_and_keys_are_tolerated);
  RUN_TEST(test_windows_line_endings);
  RUN_TEST(test_memory_limits_keep_pending);
  RUN_TEST(test_tracker_trip_with_traffic_light_and_stop);
  RUN_TEST(test_tracker_tunnel_is_not_a_stop);
  RUN_TEST(test_tracker_resume_after_power_off);
  RUN_TEST(test_journey_with_stop);
  RUN_TEST(test_journey_switched_off_overnight);
  RUN_TEST(test_journey_counts_unsaved_events);
  RUN_TEST(test_menu_refuel_now_then_complete);
  RUN_TEST(test_menu_unknown_odometer_is_never_filled_with_the_estimate);
  RUN_TEST(test_menu_convert_stop);
  RUN_TEST(test_menu_says_when_the_card_fails);
  RUN_TEST(test_menu_long_list_scrolls_and_wraps);
  RUN_TEST(test_date_formatting);
  return UNITY_END();
}
