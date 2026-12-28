// Tutte le coordinate sono SINTETICHE, vicino a 0 N 0 E, in mezzo all'oceano.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include <algorithm>
#include <string>

#include "Crc32.h"
#include "GpsView.h"
#include "LocalTime.h"
#include "MotionTracker.h"
#include "Nmea.h"
#include "NumberEditor.h"
#include "Odometer.h"

typedef NmeaParser::Event Event;
void setUp() {}
void tearDown() {}

#define ASSERT_EVENT(expected, actual) \
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Event::expected), static_cast<int>(actual))

static std::string sentence(const std::string& body) {
  uint8_t sum = 0;
  for (char c : body) sum = static_cast<uint8_t>(sum ^ static_cast<uint8_t>(c));
  char tail[8];
  snprintf(tail, sizeof(tail), "*%02X\r\n", sum);
  return "$" + body + tail;
}

static Event feed(NmeaParser& parser, const std::string& text) {
  Event last = Event::None;
  for (char c : text) {
    const Event event = parser.feed(c);
    if (event != Event::None) last = event;
  }
  return last;
}

// --- NMEA ------------------------------------------------------------------------
void test_rmc() {
  NmeaParser p;
  ASSERT_EVENT(Rmc, feed(p, sentence("GNRMC,101112.00,A,0030.00000,N,00115.00000,W,10.000,90.0,210626,,,A")));
  const GpsData& d = p.data();
  TEST_ASSERT_TRUE(d.fix);
  TEST_ASSERT_EQUAL_INT32(5000000, d.position.latE7);
  TEST_ASSERT_EQUAL_INT32(-12500000, d.position.lonE7);
  TEST_ASSERT_EQUAL_INT32(5144, d.speedMmS);  // 10 nodi
  TEST_ASSERT_TRUE(d.timeValid);
  TEST_ASSERT_EQUAL_UINT32(1782036672u, d.utcSeconds);
}

void test_gga() {
  NmeaParser p;
  ASSERT_EVENT(Gga, feed(p, sentence("GPGGA,101112.00,0030.0,N,00115.0,W,1,09,1.25,12.0,M,0.0,M,,")));
  TEST_ASSERT_EQUAL_UINT8(9, p.data().satellites);
  TEST_ASSERT_EQUAL_UINT16(125, p.data().hdopCenti);
  TEST_ASSERT_EQUAL_UINT8(1, p.data().quality);
}

void test_rmc_without_fix_keeps_last_position() {
  NmeaParser p;
  feed(p, sentence("GPRMC,101112.00,A,0030.0,N,00115.0,E,10.0,,210626,,,A"));
  ASSERT_EVENT(Rmc, feed(p, sentence("GPRMC,101113.00,V,,,,,,,210626,,,N")));
  TEST_ASSERT_FALSE(p.data().fix);
  TEST_ASSERT_EQUAL_INT32(0, p.data().speedMmS);
  TEST_ASSERT_EQUAL_INT32(5000000, p.data().position.latE7);
  TEST_ASSERT_TRUE(p.data().timeValid);
}

void test_bad_sentences_change_nothing() {
  NmeaParser p;
  std::string bad = sentence("GPRMC,101112.00,A,0030.0,N,00115.0,E,10.0,,210626,,,A");
  bad[20] = '9';
  ASSERT_EVENT(Bad, feed(p, bad));
  ASSERT_EVENT(Bad, feed(p, "$GPRMC,101112.00,A,0030.0\r\n"));  // troncata
  ASSERT_EVENT(Bad, feed(p, "$" + std::string(300, 'A') + "\r\n"));
  TEST_ASSERT_FALSE(p.data().fix);
  TEST_ASSERT_FALSE(p.data().timeValid);
  ASSERT_EVENT(Other, feed(p, sentence("GPGSV,1,1,00")));
  ASSERT_EVENT(None, feed(p, "rumore senza dollaro\r\n"));
}

void test_restart_in_the_middle() {
  NmeaParser p;
  const std::string good = sentence("GPRMC,101112.00,A,0030.0,N,00115.0,E,10.0,,210626,,,A");
  ASSERT_EVENT(Rmc, feed(p, good.substr(0, 25) + good));
  TEST_ASSERT_TRUE(p.data().fix);
}

void test_impossible_values_are_not_a_fix() {
  const char* bodies[] = {"GPRMC,101112.00,A,9130.0,N,00115.0,E,10.0,,210626,,,A",    // latitudine oltre 90
                          "GPRMC,101112.00,A,0075.0,N,00115.0,E,10.0,,210626,,,A",    // 75 primi
                          "GPRMC,101112.00,A,0030.0,X,00115.0,E,10.0,,210626,,,A",    // emisfero
                          "GPRMC,101112.00,A,0030.0,N,18130.0,E,10.0,,210626,,,A"};  // longitudine oltre 180
  for (const char* body : bodies) {
    NmeaParser p;
    ASSERT_EVENT(Rmc, feed(p, sentence(body)));
    TEST_ASSERT_FALSE(p.data().fix);
  }
  NmeaParser p;
  feed(p, sentence("GPRMC,251112.00,A,0030.0,N,00115.0,E,1.0,,310226,,,A"));  // ora 25, 31 febbraio
  TEST_ASSERT_FALSE(p.data().timeValid);
}

void test_every_single_character_corruption_is_rejected() {
  const std::string good = sentence("GPRMC,101112.00,A,0030.0,N,00115.0,E,10.0,,210626,,,A");
  for (size_t i = 1; i + 5 < good.size(); ++i) {
    std::string bad = good;
    bad[i] = bad[i] == '7' ? '8' : '7';
    NmeaParser p;
    feed(p, bad);
    TEST_ASSERT_FALSE(p.data().fix);
  }
}

void test_utc_seconds() {
  TEST_ASSERT_EQUAL_UINT32(0, utcToSeconds(1970, 1, 1, 0, 0, 0));
  TEST_ASSERT_EQUAL_UINT32(951782400u, utcToSeconds(2000, 2, 29, 0, 0, 0));
  TEST_ASSERT_EQUAL_UINT32(1798761599u, utcToSeconds(2026, 12, 31, 23, 59, 59));
}

// --- Distanza ----------------------------------------------------------------------
void test_distance() {
  const GeoPoint a = {0, 0};
  const GeoPoint oneDegreeEast = {0, 10000000};
  TEST_ASSERT_DOUBLE_WITHIN(1.0, 111195.08, distanceMetres(a, oneDegreeEast));
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0, distanceMetres(a, a));
  const GeoPoint west = {0, -1799990000};
  const GeoPoint east = {0, 1799990000};
  TEST_ASSERT_DOUBLE_WITHIN(1.0, 222.39, distanceMetres(west, east));  // attraverso il 180
}

const double kMetresPerE7 = 0.0111195080;

// --- Ora italiana ------------------------------------------------------------------------
static void localIs(uint32_t utc, uint32_t local, bool summer, bool automatic = true) {
  const LocalTime time = italianTime(utc, automatic);
  TEST_ASSERT_EQUAL_UINT32(local, time.seconds);
  TEST_ASSERT_EQUAL(summer, time.summer);
}

// Date dei cambi scritte a mano, non ricavate dal codice. 2024 e 2028 sono
// bisestili; nel 2027 e nel 2032 cade tutto agli estremi: 28 e 31.
void test_local_time_switches_at_the_exact_second() {
  const int days[][3] = {{2024, 31, 27}, {2025, 30, 26}, {2026, 29, 25}, {2027, 28, 31}, {2028, 26, 29},
                         {2029, 25, 28}, {2030, 31, 27}, {2032, 28, 31}, {2096, 25, 28}, {2100, 28, 31}};
  for (const auto& d : days) {
    const int year = d[0];
    // Alle 02:00 solari l'orologio passa alle 03:00.
    localIs(utcToSeconds(year, 3, d[1], 0, 59, 59), utcToSeconds(year, 3, d[1], 1, 59, 59), false);
    localIs(utcToSeconds(year, 3, d[1], 1, 0, 0), utcToSeconds(year, 3, d[1], 3, 0, 0), true);
    // Alle 03:00 legali torna alle 02:00.
    localIs(utcToSeconds(year, 10, d[2], 0, 59, 59), utcToSeconds(year, 10, d[2], 2, 59, 59), true);
    localIs(utcToSeconds(year, 10, d[2], 1, 0, 0), utcToSeconds(year, 10, d[2], 2, 0, 0), false);
  }
}

void test_local_time_every_day_has_one_answer() {
  for (int year = 2024; year <= 2060; ++year) {
    int changes = 0, summerDays = 0;
    bool summer = false;
    const uint32_t end = utcToSeconds(year + 1, 1, 1, 12, 0, 0);
    for (uint32_t noon = utcToSeconds(year, 1, 1, 12, 0, 0); noon < end; noon += 86400) {
      const bool now = italianTime(noon, true).summer;
      changes += now != summer;
      summerDays += now;
      summer = now;
    }
    TEST_ASSERT_EQUAL(2, changes);
    TEST_ASSERT_TRUE(summerDays == 210 || summerDays == 217);  // sempre settimane intere
  }
}

void test_local_time_midnight_and_leap_day() {
  localIs(utcToSeconds(2026, 12, 31, 23, 0, 0), utcToSeconds(2027, 1, 1, 0, 0, 0), false);  // capodanno in Italia
  localIs(utcToSeconds(2026, 12, 31, 22, 59, 59), utcToSeconds(2026, 12, 31, 23, 59, 59), false);
  localIs(utcToSeconds(2026, 6, 30, 22, 0, 0), utcToSeconds(2026, 7, 1, 0, 0, 0), true);
  localIs(utcToSeconds(2028, 2, 28, 23, 30, 0), utcToSeconds(2028, 2, 29, 0, 30, 0), false);
  localIs(utcToSeconds(2028, 2, 29, 23, 0, 0), utcToSeconds(2028, 3, 1, 0, 0, 0), false);
  localIs(utcToSeconds(2027, 2, 28, 23, 0, 0), utcToSeconds(2027, 3, 1, 0, 0, 0), false);
}

void test_local_time_without_automatic_change() {
  const uint32_t moments[] = {utcToSeconds(2026, 1, 1, 0, 0, 0),   utcToSeconds(2026, 3, 29, 0, 59, 59),
                              utcToSeconds(2026, 3, 29, 1, 0, 0),  utcToSeconds(2026, 7, 15, 12, 0, 0),
                              utcToSeconds(2026, 10, 25, 0, 59, 59), utcToSeconds(2026, 10, 25, 1, 0, 0)};
  for (uint32_t utc : moments) localIs(utc, utc + 3600, false, false);
}

// Guida un camper sintetico. Rumore e segnale sono inventati, non misurati.
struct Drive {
  MotionTracker motion;
  double x, y, kmh, total, driftX, driftY;
  uint32_t now, random;
  uint8_t satellites;
  uint16_t hdop;
  Drive() : x(0), y(0), kmh(0), total(0), driftX(0), driftY(0), now(1000), random(12345), satellites(9), hdop(120) {}
  double noise() {  // tra -1 e 1
    random = random * 1103515245u + 12345u;
    return (random >> 16 & 1023) / 511.5 - 1;
  }
  void at(double px, double py, double speed, bool fix = true) {
    MotionTracker::Sample s;
    s.timeMs = now;
    s.fix = fix;
    s.position.latE7 = static_cast<int32_t>(lround(py / kMetresPerE7));
    s.position.lonE7 = static_cast<int32_t>(lround(px / kMetresPerE7));
    s.speedMmS = static_cast<int32_t>(speed / 3.6 * 1000);
    s.satellites = satellites;
    s.hdopCenti = hdop;
    total += motion.update(s);
    now += 1000;
  }
  // Accelera e frena come un mezzo vero, al massimo 1,5 m/s2.
  void run(int seconds, double target, bool fix = true) {
    for (int i = 0; i < seconds; ++i) {
      kmh += std::max(-5.4, std::min(5.4, target - kmh));
      x += kmh / 3.6;
      at(x + driftX, driftY, kmh, fix);
    }
  }
  // Finestra: deriva lenta entro una quarantina di metri, 0-2 km/h, segnale che va e viene.
  void window(int seconds) {
    for (int i = 0; i < seconds; ++i) {
      driftX = driftX * 0.998 + noise() * 2;
      driftY = driftY * 0.998 + noise() * 2;
      const bool weak = i % 97 >= 60;
      satellites = weak ? 4 : 5;
      hdop = weak ? 450 : 370;
      at(x + driftX, driftY, (noise() + 1));
    }
  }
  void spike(double speed) { at(x + driftX, driftY, speed); }
  const MotionDiagnostics& diag() const { return motion.diagnostics(); }
  bool is(Motion state) const { return motion.state() == state; }
};

void test_motion_straight_drive_counts_from_the_first_metres() {
  Drive d;
  d.run(60, 0);
  d.run(5, 20);
  TEST_ASSERT_TRUE(d.is(Motion::MaybeDeparting));
  TEST_ASSERT_EQUAL_DOUBLE(0, d.total);  // non ancora confermati
  d.run(3600, 80);
  TEST_ASSERT_TRUE(d.is(Motion::Driving));
  TEST_ASSERT_DOUBLE_WITHIN(30, d.x, d.total);
  TEST_ASSERT_TRUE(d.diag().startMetres >= 90);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, d.total, d.diag().startMetres + d.diag().drivenMetres + d.diag().bridgedMetres);
  TEST_ASSERT_UINT32_WITHIN(3000, 61000, d.motion.departedMs());  // l'inizio vero
}

void test_motion_switched_on_while_driving() {
  Drive d;
  d.kmh = 80;
  d.run(300, 80);
  TEST_ASSERT_DOUBLE_WITHIN(40, d.x, d.total);
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().departures);
}

// La prova reale del 26/12/2026: una notte alla finestra, 1-2 km/h indicati.
void test_motion_night_at_the_window() {
  Drive d;
  d.window(10 * 3600);
  TEST_ASSERT_EQUAL_DOUBLE(0, d.total);
  TEST_ASSERT_TRUE(d.is(Motion::Parked));
  TEST_ASSERT_EQUAL_UINT32(0, d.diag().departures);
  // Il segnale intermittente basta a ingannare il filtro precedente, senza picchi.
  TEST_ASSERT_TRUE(d.diag().falseGapMetres > 300);
  TEST_ASSERT_EQUAL_DOUBLE(0, d.diag().falseSpikeMetres);
  TEST_ASSERT_EQUAL_UINT32(0, d.diag().spikes);
  TEST_ASSERT_TRUE(d.diag().maxDriftMetres > 20);
  TEST_ASSERT_UINT32_WITHIN(20, 10 * 60 * 37 / 97, d.diag().weakMs / 60000);
}

void test_motion_night_after_a_real_trip() {
  Drive d;
  d.run(600, 60);
  d.run(25, 0);
  const double before = d.total;
  d.window(10 * 3600);
  TEST_ASSERT_DOUBLE_WITHIN(30, d.x, before);
  TEST_ASSERT_EQUAL_DOUBLE(before, d.total);
  TEST_ASSERT_TRUE(d.is(Motion::Parked));
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().stops);
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().departures);
  TEST_ASSERT_UINT32_WITHIN(20000, 606000, d.motion.haltMs());
  // Il luogo della sosta e' dove ci si e' fermati, non dove porta la deriva.
  TEST_ASSERT_DOUBLE_WITHIN(5, d.x, d.motion.haltPoint().lonE7 * kMetresPerE7);
}

void test_motion_single_spikes_while_parked() {
  Drive d;
  d.satellites = 9;
  for (int i = 0; i < 200; ++i) {
    d.driftX = i % 2 ? 14 : -14;  // la posizione e' gia' lontana dall'ultimo punto contato
    d.run(120, 0);
    d.spike(i % 3 == 0 ? 40 : 8);
  }
  TEST_ASSERT_EQUAL_DOUBLE(0, d.total);
  TEST_ASSERT_EQUAL_UINT32(0, d.diag().departures);
  TEST_ASSERT_EQUAL_UINT32(0, d.diag().abandoned);
  TEST_ASSERT_UINT32_WITHIN(1, 200, d.diag().spikes);
  TEST_ASSERT_TRUE(d.diag().falseSpikeMetres > 2000);  // prima li avrebbe contati
  TEST_ASSERT_EQUAL_INT32(11111, d.diag().maxParkedMmS);
}

void test_motion_long_burst_is_discarded() {
  Drive d;
  d.run(600, 0);
  for (int i = 0; i < 12; ++i) {  // 12 s "in moto" a 12 km/h, ma la posizione va e viene
    d.driftX = i % 4 * 12;
    d.spike(12);
  }
  TEST_ASSERT_TRUE(d.is(Motion::MaybeDeparting));
  d.run(180, 0);
  TEST_ASSERT_TRUE(d.is(Motion::Parked));
  TEST_ASSERT_EQUAL_DOUBLE(0, d.total);
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().abandoned);
  TEST_ASSERT_TRUE(d.diag().discardedMetres > 0);
}

void test_motion_jump_after_hours_parked() {
  Drive d;
  d.run(8 * 3600, 0);
  const double home = d.x;
  d.x = 100000;  // dopo ore, 100 km "in regola" con il vecchio limite
  d.spike(5);
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().rejectedJumps);
  d.x = home;
  d.run(60, 0);
  d.x = 100000;  // questa volta insiste
  d.run(600, 0);
  TEST_ASSERT_EQUAL_DOUBLE(0, d.total);
  TEST_ASSERT_TRUE(d.is(Motion::Parked));
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().lostGaps);
  d.run(300, 50);  // e da li' riparte normalmente
  TEST_ASSERT_DOUBLE_WITHIN(30, d.x - 100000, d.total);
}

void test_motion_jumps_while_driving() {
  Drive d;
  d.run(100, 72);
  d.at(d.x + 50000, 0, 72);
  d.run(100, 72);
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().rejectedJumps);
  TEST_ASSERT_DOUBLE_WITHIN(60, d.x, d.total);
  d.x += 500000;  // riappare altrove, per esempio dopo un traghetto
  d.run(100, 72);
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().lostGaps);
  TEST_ASSERT_DOUBLE_WITHIN(200, d.x - 500000, d.total);
  // Lo stesso mentre si sta fermando.
  const double before = d.total;
  d.run(16, 0);
  d.x += 500000;
  d.run(60, 0);
  TEST_ASSERT_DOUBLE_WITHIN(160, before, d.total);
  TEST_ASSERT_TRUE(d.is(Motion::MaybeStopping));
}

void test_motion_manoeuvre_is_not_a_trip() {
  Drive d;
  d.run(120, 0);
  d.run(36, 4);  // 40 m a passo d'uomo
  d.run(60, 0);
  d.run(25, 9);  // avanti di 60 m
  d.run(300, 0);
  TEST_ASSERT_EQUAL_DOUBLE(0, d.total);
  TEST_ASSERT_TRUE(d.is(Motion::Parked));
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().abandoned);
  TEST_ASSERT_DOUBLE_WITHIN(15, 60, d.diag().discardedMetres);
}

void test_motion_queue_from_parked() {
  Drive d;
  d.run(120, 0);
  for (int i = 0; i < 15; ++i) {
    d.run(12, 7);
    d.run(25, 0);
  }
  d.run(300, 50);
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().departures);
  TEST_ASSERT_EQUAL_UINT32(0, d.diag().stops);
  TEST_ASSERT_UINT32_WITHIN(3000, 122000, d.motion.departedMs());
  TEST_ASSERT_DOUBLE_WITHIN(60, d.x, d.total);
}

void test_motion_traffic_lights() {
  Drive d;
  for (int i = 0; i < 10; ++i) {
    d.run(60, 45);
    d.run(90, 0);
    TEST_ASSERT_TRUE(d.is(Motion::MaybeStopping));
    const double before = d.total;
    d.run(60, 0);
    TEST_ASSERT_EQUAL_DOUBLE(before, d.total);
  }
  d.run(60, 45);
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().departures);
  TEST_ASSERT_EQUAL_UINT32(0, d.diag().stops);
  TEST_ASSERT_DOUBLE_WITHIN(40, d.x, d.total);  // frenate e ripartenze comprese
}

void test_motion_slow_road() {
  Drive d;
  d.run(60, 0);
  d.run(900, 8);  // mai sopra i 10 km/h
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().departures);
  TEST_ASSERT_DOUBLE_WITHIN(20, d.x, d.total);
}

void test_motion_poor_signal() {
  Drive d;
  d.satellites = 5;  // come alla finestra il 25/12/2026
  d.hdop = 370;
  d.run(60, 0);
  d.run(60, 15);
  TEST_ASSERT_TRUE(d.is(Motion::MaybeDeparting));  // 15 km/h non bastano
  d.run(600, 50);
  TEST_ASSERT_TRUE(d.is(Motion::Driving));
  TEST_ASSERT_DOUBLE_WITHIN(40, d.x, d.total);
  Drive unusable;
  unusable.satellites = 4;
  unusable.run(600, 50);
  TEST_ASSERT_EQUAL_DOUBLE(0, unusable.total);
  TEST_ASSERT_UINT32_WITHIN(2000, 600000, unusable.diag().weakMs);
}

void test_motion_tunnel() {
  Drive d;
  d.run(100, 72);
  d.run(120, 72, false);  // 2,4 km senza fix
  d.run(100, 72);
  TEST_ASSERT_DOUBLE_WITHIN(40, d.x, d.total);
  TEST_ASSERT_DOUBLE_WITHIN(60, 2400, d.diag().bridgedMetres);
  TEST_ASSERT_EQUAL_UINT32(0, d.diag().stops);
}

void test_motion_implausible_tunnels_are_not_invented() {
  Drive tooLong;
  tooLong.run(100, 72);
  tooLong.run(16 * 60, 72, false);
  const double before = tooLong.total;
  tooLong.run(1, 72);
  TEST_ASSERT_EQUAL_DOUBLE(before, tooLong.total);
  TEST_ASSERT_EQUAL_UINT32(1, tooLong.diag().lostGaps);
  TEST_ASSERT_TRUE(tooLong.is(Motion::Driving));

  Drive tooFast;
  tooFast.run(100, 72);
  tooFast.run(60, 72, false);
  tooFast.x += 5000;  // quasi 400 km/h di media
  tooFast.run(1, 72);
  TEST_ASSERT_EQUAL_DOUBLE(0, tooFast.diag().bridgedMetres);

  Drive tooSlow;  // entrata a passo d'uomo
  tooSlow.run(100, 72);
  tooSlow.run(20, 8);
  tooSlow.run(120, 40, false);
  tooSlow.run(1, 40);
  TEST_ASSERT_EQUAL_DOUBLE(0, tooSlow.diag().bridgedMetres);

  Drive parkedOne;  // da fermi una galleria non esiste
  parkedOne.run(100, 0);
  parkedOne.run(120, 72, false);
  parkedOne.run(1, 72);
  TEST_ASSERT_EQUAL_DOUBLE(0, parkedOne.total);
}

void test_motion_garage() {
  Drive d;
  d.run(300, 50);
  d.run(12, 0);  // fermo da poco quando il segnale sparisce
  const double before = d.total;
  d.run(3600, 0, false);
  d.driftX = 35;
  d.run(5, 0);
  TEST_ASSERT_TRUE(d.is(Motion::Parked));
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().stops);
  TEST_ASSERT_UINT32_WITHIN(15000, 305000, d.motion.haltMs());
  TEST_ASSERT_EQUAL_DOUBLE(before, d.total);
  d.run(300, 50);
  TEST_ASSERT_EQUAL_UINT32(2, d.diag().departures);
  // Rampa e corsia senza segnale: entrato in movimento, uscito dallo stesso posto.
  d.run(3600, 0, false);
  d.run(5, 0);
  TEST_ASSERT_EQUAL_UINT32(2, d.diag().stops);
}

void test_motion_short_and_long_stops() {
  Drive d;
  d.run(300, 50);
  d.run(3 * 60, 0);
  d.run(300, 50);
  TEST_ASSERT_EQUAL_UINT32(0, d.diag().stops);  // 3 minuti: non e' una sosta
  d.run(8 * 60, 0);
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().stops);
  TEST_ASSERT_UINT32_WITHIN(15000, 781000, d.motion.haltMs());  // l'inizio, non 5 minuti dopo
  d.run(300, 50);
  TEST_ASSERT_EQUAL_UINT32(2, d.diag().departures);
  TEST_ASSERT_DOUBLE_WITHIN(60, d.x, d.total);
}

void test_motion_switched_off_while_departing() {
  Odometer odometer;
  odometer.correct(1000e3);
  uint8_t saved[Odometer::kStoredSize];
  odometer.store(saved);
  Drive first;
  first.run(60, 0);
  first.run(8, 30);
  TEST_ASSERT_TRUE(first.is(Motion::MaybeDeparting));
  odometer.addGpsMetres(first.total);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 1000e3, odometer.metres());  // nulla di provvisorio
  Odometer after;  // corrente tolta e ridata mentre il camper prosegue
  TEST_ASSERT_TRUE(after.load(saved, sizeof(saved)));
  Drive second;
  second.kmh = 30;
  second.run(300, 50);
  after.addGpsMetres(second.total);
  TEST_ASSERT_DOUBLE_WITHIN(30, 1000e3 + second.x, after.metres());
  TEST_ASSERT_EQUAL_UINT32(1, second.diag().departures);
}

void test_motion_survives_the_clock_wrap() {
  Drive d;
  d.now = UINT32_MAX - 100000;  // millis() riparte da zero dopo 49 giorni
  d.run(60, 0);
  d.run(300, 50);
  d.run(400, 0);
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().departures);
  TEST_ASSERT_EQUAL_UINT32(1, d.diag().stops);
  TEST_ASSERT_DOUBLE_WITHIN(30, d.x, d.total);
}

void test_diagnostics_never_show_position_or_odometer() {
  GpsView g = {};
  g.everFixed = g.odometerSet = true;
  g.position.latE7 = -5000000;
  g.position.lonE7 = 1791234567;
  g.odometerMetres = 287654000;
  g.motion = Motion::MaybeDeparting;
  g.diagnostics.falseGapMetres = 799.6;
  g.diagnostics.weakMs = 61 * 60000;
  char text[40];
  std::string all;
  for (uint8_t i = 0; i < kDiagnosticLines; ++i) {
    formatDiagnostic(text, sizeof(text), g, i);
    all += std::string(text) + "\n";
  }
  TEST_ASSERT_EQUAL_STRING(
      "POSSIBILE PARTENZA\nEvitati: picchi 0 m\nEvitati: segnale 800 m\nPicchi 0, deriva 0 m\n"
      "Debole 61 min, partenze 0\n",
      all.c_str());
}

// --- Odometro ---------------------------------------------------------------------------
void test_odometer_start_and_learn() {
  Odometer o;
  TEST_ASSERT_FALSE(o.started());
  TEST_ASSERT_TRUE(o.correct(100000e3) == Odometer::Correction::Started);
  o.addGpsMetres(100e3);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 100100e3, o.metres());
  TEST_ASSERT_TRUE(o.correct(100104e3) == Odometer::Correction::Learned);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.04, o.factor());
  o.addGpsMetres(50e3);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 100156e3, o.metres());
  // 300 km a 1,00 dopo 100 km a 1,04: la media pesa i chilometri.
  o.correct(100156e3);
  Odometer w;
  w.correct(0);
  w.addGpsMetres(100e3);
  w.correct(104e3);
  w.addGpsMetres(300e3);
  w.correct(404e3);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.01, w.factor());
}

void test_odometer_does_not_learn_from_little_or_nonsense() {
  Odometer o;
  o.correct(100000e3);
  o.addGpsMetres(10e3);
  TEST_ASSERT_TRUE(o.correct(100011e3) == Odometer::Correction::ValueOnly);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, o.factor());
  o.addGpsMetres(100e3);
  TEST_ASSERT_TRUE(o.correct(110111e3) == Odometer::Correction::Implausible);  // cifra sbagliata
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, o.factor());
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 110111e3, o.metres());
}

void test_odometer_storage() {
  Odometer o;
  o.correct(287654e3);
  o.addGpsMetres(120e3);
  o.correct(287776e3);
  o.addGpsMetres(1234.5);
  uint8_t bytes[Odometer::kStoredSize];
  o.store(bytes);
  Odometer copy;
  TEST_ASSERT_TRUE(copy.load(bytes, sizeof(bytes)));
  TEST_ASSERT_TRUE(copy.started());
  TEST_ASSERT_DOUBLE_WITHIN(1.0, o.metres(), copy.metres());
  for (size_t i = 0; i < sizeof(bytes); ++i) {
    bytes[i] ^= 0x04;
    Odometer broken;
    TEST_ASSERT_FALSE(broken.load(bytes, sizeof(bytes)));
    TEST_ASSERT_FALSE(broken.started());
    bytes[i] ^= 0x04;
  }
  TEST_ASSERT_FALSE(copy.load(bytes, sizeof(bytes) - 1));
}

void test_crc32_known_value() { TEST_ASSERT_EQUAL_HEX32(0xCBF43926u, crc32("123456789", 9)); }

void test_number_editor() {
  NumberEditor e;
  char text[16], cursor[16];
  e.begin(287654, 6, 0);
  e.format(text, cursor, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("287654", text);
  TEST_ASSERT_EQUAL_STRING("^     ", cursor);
  e.increment();
  e.nextDigit();
  e.increment();
  e.increment();  // 8 -> 9 -> 0
  TEST_ASSERT_EQUAL_UINT32(307654, e.value());
  e.begin(4550, 5, 2);
  e.nextDigit();
  e.nextDigit();
  e.nextDigit();
  e.format(text, cursor, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("045.50", text);
  TEST_ASSERT_EQUAL_STRING("    ^ ", cursor);
}

void test_gps_view() {
  GpsView g = {};
  TEST_ASSERT_EQUAL_STRING("GPS SPENTO", gpsStatus(g, 0).title);
  g.enabled = true;
  TEST_ASSERT_EQUAL_STRING("GPS ASSENTE", gpsStatus(g, 0).title);
  g.receiving = true;
  TEST_ASSERT_EQUAL_STRING("CERCO SATELLITI", gpsStatus(g, 0).title);
  TEST_ASSERT_FALSE(gpsMoving(g, 0));
  g.everFixed = true;
  g.fixMs = 1000;
  g.speedMmS = 1500;
  TEST_ASSERT_EQUAL_STRING("GPS OK", gpsStatus(g, 2000).title);
  TEST_ASSERT_TRUE(gpsMoving(g, 2000));
  TEST_ASSERT_EQUAL_STRING("SEGNALE PERSO", gpsStatus(g, 5000).title);
  TEST_ASSERT_FALSE(gpsMoving(g, 5000));
  char text[16];
  formatDegrees(text, sizeof(text), -5000000, 'N', 'S');
  TEST_ASSERT_EQUAL_STRING("0.50000 S", text);
  formatDegrees(text, sizeof(text), 1799999999, 'E', 'W');
  TEST_ASSERT_EQUAL_STRING("180.00000 E", text);
  formatLocalTime(text, sizeof(text), utcToSeconds(2026, 1, 15, 14, 5, 59), true);
  TEST_ASSERT_EQUAL_STRING("15:05 solare", text);
  formatLocalTime(text, sizeof(text), utcToSeconds(2026, 7, 15, 14, 5, 59), true);
  TEST_ASSERT_EQUAL_STRING("16:05 legale", text);
  formatLocalTime(text, sizeof(text), utcToSeconds(2026, 7, 15, 14, 5, 59), false);
  TEST_ASSERT_EQUAL_STRING("15:05 solare", text);
  formatDate(text, sizeof(text), utcToSeconds(2026, 12, 31, 23, 0, 0), true);
  TEST_ASSERT_EQUAL_STRING("01/01/2027", text);
  formatDate(text, sizeof(text), utcToSeconds(2028, 2, 29, 12, 0, 0), true);
  TEST_ASSERT_EQUAL_STRING("29/02/2028", text);
  formatDate(text, sizeof(text), utcToSeconds(2026, 1, 1, 0, 0, 0), true);
  TEST_ASSERT_EQUAL_STRING("01/01/2026", text);
  formatClock(text, sizeof(text), utcToSeconds(2026, 7, 15, 22, 5, 0), true);
  TEST_ASSERT_EQUAL_STRING("00:05", text);
  formatLocalTime(text, sizeof(text), utcToSeconds(2026, 7, 15, 22, 0, 0), true);
  TEST_ASSERT_EQUAL_STRING("00:00 legale", text);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_rmc);
  RUN_TEST(test_gga);
  RUN_TEST(test_rmc_without_fix_keeps_last_position);
  RUN_TEST(test_bad_sentences_change_nothing);
  RUN_TEST(test_restart_in_the_middle);
  RUN_TEST(test_impossible_values_are_not_a_fix);
  RUN_TEST(test_every_single_character_corruption_is_rejected);
  RUN_TEST(test_utc_seconds);
  RUN_TEST(test_local_time_switches_at_the_exact_second);
  RUN_TEST(test_local_time_every_day_has_one_answer);
  RUN_TEST(test_local_time_midnight_and_leap_day);
  RUN_TEST(test_local_time_without_automatic_change);
  RUN_TEST(test_distance);
  RUN_TEST(test_motion_straight_drive_counts_from_the_first_metres);
  RUN_TEST(test_motion_switched_on_while_driving);
  RUN_TEST(test_motion_night_at_the_window);
  RUN_TEST(test_motion_night_after_a_real_trip);
  RUN_TEST(test_motion_single_spikes_while_parked);
  RUN_TEST(test_motion_long_burst_is_discarded);
  RUN_TEST(test_motion_jump_after_hours_parked);
  RUN_TEST(test_motion_jumps_while_driving);
  RUN_TEST(test_motion_manoeuvre_is_not_a_trip);
  RUN_TEST(test_motion_queue_from_parked);
  RUN_TEST(test_motion_traffic_lights);
  RUN_TEST(test_motion_slow_road);
  RUN_TEST(test_motion_poor_signal);
  RUN_TEST(test_motion_tunnel);
  RUN_TEST(test_motion_implausible_tunnels_are_not_invented);
  RUN_TEST(test_motion_garage);
  RUN_TEST(test_motion_short_and_long_stops);
  RUN_TEST(test_motion_switched_off_while_departing);
  RUN_TEST(test_motion_survives_the_clock_wrap);
  RUN_TEST(test_diagnostics_never_show_position_or_odometer);
  RUN_TEST(test_odometer_start_and_learn);
  RUN_TEST(test_odometer_does_not_learn_from_little_or_nonsense);
  RUN_TEST(test_odometer_storage);
  RUN_TEST(test_crc32_known_value);
  RUN_TEST(test_number_editor);
  RUN_TEST(test_gps_view);
  return UNITY_END();
}
