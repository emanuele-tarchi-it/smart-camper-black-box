// Tutte le coordinate sono SINTETICHE, vicino a 0 N 0 E, in mezzo all'oceano.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include <string>

#include "Crc32.h"
#include "GpsView.h"
#include "Nmea.h"
#include "NumberEditor.h"
#include "Odometer.h"
#include "TrackFilter.h"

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

struct Drive {
  TrackFilter filter;
  double east, total;
  uint32_t now;
  Drive() : east(0), total(0), now(0) {}
  void at(double x, double y, double kmh, bool fix = true) {
    TrackFilter::Sample s;
    s.timeMs = now;
    s.fix = fix;
    s.position.latE7 = static_cast<int32_t>(lround(y / kMetresPerE7));
    s.position.lonE7 = static_cast<int32_t>(lround(x / kMetresPerE7));
    s.speedMmS = static_cast<int32_t>(kmh / 3.6 * 1000);
    s.satellites = 9;
    s.hdopCenti = 120;
    total += filter.update(s);
    now += 1000;
  }
  void run(int seconds, double kmh, bool fix = true) {
    for (int i = 0; i < seconds; ++i) {
      east += kmh / 3.6;
      at(east, 0, kmh, fix);
    }
  }
};

void test_track_straight_drive() {
  Drive d;
  d.run(3601, 80);
  TEST_ASSERT_DOUBLE_WITHIN(30, 80000, d.total);
}

void test_track_parked_drift_adds_nothing() {
  Drive d;
  d.run(60, 50);
  const double before = d.total;
  uint32_t random = 12345;
  for (int i = 0; i < 8 * 3600; ++i) {  // una notte: rumore di +/- 15 m, 0-2 km/h
    random = random * 1103515245u + 12345u;
    const double dx = (random >> 16 & 1023) / 1023.0 * 30 - 15;
    random = random * 1103515245u + 12345u;
    const double dy = (random >> 16 & 1023) / 1023.0 * 30 - 15;
    d.at(d.east + dx, dy, (random >> 8 & 255) / 255.0 * 2.0);
  }
  TEST_ASSERT_DOUBLE_WITHIN(0.001, before, d.total);
  TEST_ASSERT_FALSE(d.filter.moving());
}

void test_track_tunnel_is_bridged() {
  Drive d;
  d.run(100, 72);
  d.run(120, 72, false);  // 2,4 km senza fix
  d.run(100, 72);
  TEST_ASSERT_DOUBLE_WITHIN(40, 319 * 20.0, d.total);
  TEST_ASSERT_DOUBLE_WITHIN(60, 2400, d.filter.bridgedMetres());
}

void test_track_long_blackout_is_not_invented() {
  Drive d;
  d.run(100, 72);
  d.run(3600, 72, false);
  const double before = d.total;
  d.run(1, 72);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, before, d.total);
  TEST_ASSERT_EQUAL_UINT32(1, d.filter.lostGaps());
}

void test_track_single_jump_is_ignored() {
  Drive d;
  d.run(100, 72);
  d.at(d.east + 50000, 0, 72);
  d.run(100, 72);
  TEST_ASSERT_EQUAL_UINT32(1, d.filter.rejectedJumps());
  TEST_ASSERT_DOUBLE_WITHIN(60, 200 * 20.0, d.total);
}

void test_track_persistent_jump_restarts_without_distance() {
  Drive d;
  d.run(100, 72);
  d.east += 500000;  // riacceso altrove, per esempio dopo un traghetto
  d.run(100, 72);
  TEST_ASSERT_DOUBLE_WITHIN(150, 200 * 20.0, d.total);
  TEST_ASSERT_EQUAL_UINT32(1, d.filter.lostGaps());
}

void test_track_weak_signal_is_not_used() {
  TrackFilter filter;
  TrackFilter::Sample s = {0, true, {0, 0}, 20000, 3, 120};  // 3 satelliti
  for (int i = 0; i < 100; ++i) {
    s.timeMs += 1000;
    s.position.lonE7 += 1800;
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0, filter.update(s));
  }
  s.satellites = 9;
  s.hdopCenti = 900;
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0, filter.update(s));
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
  formatUtcTime(text, sizeof(text), 86400u * 3 + 14 * 3600 + 5 * 60 + 59);
  TEST_ASSERT_EQUAL_STRING("14:05 UTC", text);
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
  RUN_TEST(test_distance);
  RUN_TEST(test_track_straight_drive);
  RUN_TEST(test_track_parked_drift_adds_nothing);
  RUN_TEST(test_track_tunnel_is_bridged);
  RUN_TEST(test_track_long_blackout_is_not_invented);
  RUN_TEST(test_track_single_jump_is_ignored);
  RUN_TEST(test_track_persistent_jump_restarts_without_distance);
  RUN_TEST(test_track_weak_signal_is_not_used);
  RUN_TEST(test_odometer_start_and_learn);
  RUN_TEST(test_odometer_does_not_learn_from_little_or_nonsense);
  RUN_TEST(test_odometer_storage);
  RUN_TEST(test_crc32_known_value);
  RUN_TEST(test_number_editor);
  RUN_TEST(test_gps_view);
  return UNITY_END();
}
