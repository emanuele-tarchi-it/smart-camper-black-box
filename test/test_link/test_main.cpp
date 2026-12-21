// Collegamento: decisioni di riconnessione, avvisi, stato mostrato e sessioni
// complete contro un BMS simulato. Tutti i frame sono SINTETICI, costruiti qui
// sotto campo per campo secondo docs/bms-jbd-protocol.md.
#include <string.h>
#include <unity.h>

#include <vector>

#include "LinkMachine.h"
#include "Notices.h"
#include "UiText.h"

typedef LinkMachine::Step Step;
typedef PollScheduler::Action Action;
typedef std::vector<uint8_t> Bytes;

void setUp() {}
void tearDown() {}

#define ASSERT_STEP(expected, machine) \
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Step::expected), static_cast<int>((machine).step()))

// --- Costruzione dei frame -------------------------------------------------------
struct BasicFields {
  int16_t centiVolt, centiAmpere;
  uint16_t remaining, nominal;  // decine di mAh
  uint16_t protection;
  uint8_t soc, fet;
  int16_t deciCelsius;
};

static void put16(Bytes& out, uint16_t value) {
  out.push_back(static_cast<uint8_t>(value >> 8));
  out.push_back(static_cast<uint8_t>(value));
}

static Bytes wrap(uint8_t command, const Bytes& payload) {
  Bytes frame;
  frame.push_back(0xDD);
  frame.push_back(command);
  frame.push_back(0x00);
  frame.push_back(static_cast<uint8_t>(payload.size()));
  frame.insert(frame.end(), payload.begin(), payload.end());
  put16(frame, jbd::checksum(&frame[2], frame.size() - 2));
  frame.push_back(0x77);
  return frame;
}

static Bytes basicFrame(const BasicFields& f) {
  Bytes p;
  put16(p, static_cast<uint16_t>(f.centiVolt));
  put16(p, static_cast<uint16_t>(f.centiAmpere));
  put16(p, f.remaining);
  put16(p, f.nominal);
  put16(p, 12);  // cicli
  put16(p, 0);   // data di produzione
  put16(p, 0);   // bilanciamento celle 1-16
  put16(p, 0);   // bilanciamento celle 17-32
  put16(p, f.protection);
  p.push_back(0x20);  // versione software
  p.push_back(f.soc);
  p.push_back(f.fet);
  p.push_back(4);  // celle
  p.push_back(1);  // sensori
  put16(p, static_cast<uint16_t>(2731 + f.deciCelsius));
  return wrap(0x03, p);
}

static Bytes cellsFrame() {
  Bytes p;
  put16(p, 3321);
  put16(p, 3318);
  put16(p, 3330);
  put16(p, 3325);
  return wrap(0x04, p);
}

static const BasicFields kNormal = {1328, -1234, 27840, 32000, 0, 87, 3, 215};

static jbd::BasicInfo decode(const BasicFields& fields) {
  jbd::FrameAssembler assembler;
  jbd::Frame frame;
  const Bytes bytes = basicFrame(fields);
  assembler.push(&bytes[0], bytes.size());
  TEST_ASSERT_TRUE(assembler.next(frame) == jbd::FrameEvent::FrameOk);
  jbd::BasicInfo info;
  TEST_ASSERT_TRUE(jbd::decodeBasicInfo(frame, info) == jbd::DecodeError::Ok);
  return info;
}

static BmsSnapshot snapshotOf(const BasicFields& fields) {
  BmsSnapshot s;
  memset(&s, 0, sizeof(s));
  s.state = LinkState::Connected;
  s.hasBasic = true;
  s.basicMs = 1000;
  s.basic = decode(fields);
  return s;
}

// --- Avvisi ------------------------------------------------------------------------
void test_no_notices_when_all_is_well() {
  TEST_ASSERT_EQUAL_UINT32(0, NoticeList(snapshotOf(kNormal)).count());
}

void test_no_notices_without_data() {
  BmsSnapshot s;
  memset(&s, 0, sizeof(s));  // MOS a zero, ma non e' un dato del BMS
  TEST_ASSERT_EQUAL_UINT32(0, NoticeList(s).count());
}

void test_each_protection_bit_from_frame_to_text() {
  const char* expected[] = {"CELLA: TENSIONE ALTA",  "CELLA: TENSIONE BASSA",  "TENSIONE TOTALE ALTA",
                            "TENSIONE TOTALE BASSA", "CARICA: TEMP. ALTA",   "CARICA: TEMP. BASSA",
                            "SCARICA: TEMP. ALTA", "SCARICA: TEMP. BASSA", "CARICA: CORR. ALTA",
                            "SCARICA: CORR. ALTA", "CORTO CIRCUITO",        "BMS: ERRORE INTERNO",
                            "BMS: BLOCCO SOFTWARE",  "PROTEZIONE IGNOTA", "PROTEZIONE IGNOTA",
                            "PROTEZIONE IGNOTA"};
  for (int bit = 0; bit < 16; ++bit) {
    BasicFields fields = kNormal;
    fields.protection = static_cast<uint16_t>(1u << bit);
    const NoticeList notices(snapshotOf(fields));
    TEST_ASSERT_EQUAL_UINT32(1, notices.count());
    TEST_ASSERT_EQUAL_STRING(expected[bit], notices.at(0).text);
    TEST_ASSERT_TRUE(notices.at(0).level == Notice::Level::Alarm);
  }
}

void test_notices_order_rotation_and_limit() {
  BasicFields fields = kNormal;
  fields.protection = 0xFFFF;
  fields.fet = 0;
  BmsSnapshot s = snapshotOf(fields);
  s.sameNameCount = 2;
  const NoticeList all(s);
  TEST_ASSERT_EQUAL_UINT32(19, all.count());
  TEST_ASSERT_TRUE(all.at(15).level == Notice::Level::Alarm);
  TEST_ASSERT_EQUAL_STRING("CARICA DISATTIVATA", all.at(16).text);
  TEST_ASSERT_EQUAL_STRING("SCARICA DISATTIVATA", all.at(17).text);
  TEST_ASSERT_EQUAL_STRING("2 BMS OMONIMI", all.at(18).text);
  TEST_ASSERT_EQUAL_UINT32(0, all.indexAt(0, 2500));
  TEST_ASSERT_EQUAL_UINT32(1, all.indexAt(2500, 2500));
  TEST_ASSERT_EQUAL_UINT32(0, all.indexAt(19 * 2500, 2500));
}

// --- Stato mostrato ----------------------------------------------------------------
void test_status_view() {
  BmsSnapshot s = snapshotOf(kNormal);
  StatusView view = statusView(s, 2000, 5000);
  TEST_ASSERT_EQUAL_STRING("CONNESSO", view.title);
  TEST_ASSERT_TRUE(view.health == Health::Good);
  view = statusView(s, 6001, 5000);
  TEST_ASSERT_EQUAL_STRING("DATI VECCHI", view.title);
  TEST_ASSERT_TRUE(view.health == Health::Bad);
  s.state = LinkState::Disconnected;
  TEST_ASSERT_EQUAL_STRING("DISCONNESSO", statusView(s, 2000, 5000).title);
  s.state = LinkState::Retrying;
  s.retryAtMs = 5000;
  TEST_ASSERT_EQUAL_STRING("RIPROVO 3 s", statusView(s, 2001, 5000).title);
  TEST_ASSERT_EQUAL_STRING("RIPROVO 0 s", statusView(s, 9000, 5000).title);
  s.state = LinkState::Scanning;
  TEST_ASSERT_EQUAL_STRING("CERCO IL BMS", statusView(s, 2000, 5000).title);
  TEST_ASSERT_TRUE(statusView(s, 2000, 5000).health == Health::Busy);
}

// --- Riconnessione -------------------------------------------------------------------
void test_machine_happy_path_and_loss() {
  LinkMachine m;
  ASSERT_STEP(Scan, m);
  m.onScanned(true);
  ASSERT_STEP(Connect, m);
  m.onConnected(true);
  ASSERT_STEP(Read, m);
  m.onData();
  m.onLinkEnded();
  ASSERT_STEP(Wait, m);
  TEST_ASSERT_EQUAL_UINT32(2000, m.waitMs());
  TEST_ASSERT_EQUAL_UINT16(1, m.failures());
  m.onWaited();
  ASSERT_STEP(Scan, m);
}

void test_machine_keeps_trying_with_bounded_wait() {
  LinkMachine m;
  for (int i = 0; i < 1000; ++i) {
    m.onScanned(false);
    ASSERT_STEP(Wait, m);
    TEST_ASSERT_TRUE(m.waitMs() <= 15000);
    m.onWaited();
    ASSERT_STEP(Scan, m);
  }
  TEST_ASSERT_EQUAL_UINT32(15000, m.waitMs());
  TEST_ASSERT_EQUAL_UINT16(1000, m.failures());
}

void test_machine_mute_connection_does_not_reset_wait() {
  LinkMachine m;
  const uint32_t expected[] = {2000, 4000, 8000, 15000};
  for (uint32_t wait : expected) {
    m.onScanned(true);
    m.onConnected(true);
    m.onLinkEnded();  // collegato, ma nessun dato
    TEST_ASSERT_EQUAL_UINT32(wait, m.waitMs());
    m.onWaited();
  }
}

void test_machine_ignores_events_out_of_place() {
  LinkMachine m;
  m.onConnected(true);
  m.onLinkEnded();
  m.onWaited();
  m.onData();
  ASSERT_STEP(Scan, m);
  TEST_ASSERT_EQUAL_UINT16(0, m.failures());
}

// --- Sessioni complete -----------------------------------------------------------------
enum class Fault { None, SplitSmall, CorruptThird, TruncateThird, NoCells, Silent };

struct Result {
  int basicOk, cellsOk, badFrames;
  bool timedOut;
  uint32_t endMs;
  bool wrongData;
};

// Fa girare insieme ritmo delle richieste, ricomposizione e decodifica contro un
// BMS finto che risponde dopo 100 ms.
static Result runSession(Fault fault, uint32_t durationMs, uint32_t silentAfterMs = UINT32_MAX) {
  const PollScheduler::Timing timing = {1500, 3000, 1000, 10000};
  PollScheduler scheduler(timing);
  jbd::FrameAssembler assembler;
  Result r = {0, 0, 0, false, 0, false};
  std::vector<std::pair<uint32_t, Bytes> > inbox;
  int replies = 0;
  scheduler.begin(0);
  for (uint32_t now = 0; now < durationMs; now += 10) {
    while (!inbox.empty() && inbox.front().first <= now) {
      const Bytes part = inbox.front().second;
      inbox.erase(inbox.begin());
      assembler.push(&part[0], part.size());
      jbd::Frame frame;
      for (;;) {
        const jbd::FrameEvent event = assembler.next(frame);
        if (event == jbd::FrameEvent::None) break;
        if (event != jbd::FrameEvent::FrameOk) {
          ++r.badFrames;
          continue;
        }
        jbd::BasicInfo info;
        jbd::CellVoltages cells;
        if (jbd::decodeBasicInfo(frame, info) == jbd::DecodeError::Ok) {
          ++r.basicOk;
          if (info.socPercent != 87 || info.currentMa != -12340) r.wrongData = true;
          scheduler.onResponse(jbd::Request::BasicInfo, now);
        } else if (jbd::decodeCellVoltages(frame, cells) == jbd::DecodeError::Ok) {
          ++r.cellsOk;
          if (cells.count != 4 || cells.deltaMv() != 12) r.wrongData = true;
          scheduler.onResponse(jbd::Request::CellVoltages, now);
        }
      }
    }
    const Action action = scheduler.next(now);
    if (action == Action::LinkTimeout) {
      r.timedOut = true;
      r.endMs = now;
      return r;
    }
    if (action == Action::None) continue;
    assembler.reset();
    if (now >= silentAfterMs || fault == Fault::Silent) continue;
    if (action == Action::SendCells && fault == Fault::NoCells) continue;
    Bytes reply = action == Action::SendBasic ? basicFrame(kNormal) : cellsFrame();
    ++replies;
    if (fault == Fault::CorruptThird && replies % 3 == 0) reply[6] ^= 0x10;
    if (fault == Fault::TruncateThird && replies % 3 == 0) reply.resize(reply.size() / 2);
    const size_t chunk = fault == Fault::SplitSmall ? 3 : 20;
    for (size_t at = 0, n = 0; at < reply.size(); at += chunk, ++n) {
      const size_t end = at + chunk < reply.size() ? at + chunk : reply.size();
      inbox.push_back(std::make_pair(now + 100 + static_cast<uint32_t>(n) * 10,
                                     Bytes(reply.begin() + at, reply.begin() + end)));
    }
  }
  r.endMs = durationMs;
  return r;
}

void test_session_clean() {
  const Result r = runSession(Fault::None, 60000);
  TEST_ASSERT_FALSE(r.timedOut);
  TEST_ASSERT_EQUAL_INT(40, r.basicOk);  // uno ogni 1,5 s
  TEST_ASSERT_GREATER_OR_EQUAL_INT(18, r.cellsOk);
  TEST_ASSERT_EQUAL_INT(0, r.badFrames);
  TEST_ASSERT_FALSE(r.wrongData);
}

void test_session_tiny_fragments() {
  const Result r = runSession(Fault::SplitSmall, 60000);
  TEST_ASSERT_EQUAL_INT(40, r.basicOk);
  TEST_ASSERT_EQUAL_INT(0, r.badFrames);
}

void test_session_survives_corrupt_frames() {
  const Result r = runSession(Fault::CorruptThird, 60000);
  TEST_ASSERT_FALSE(r.timedOut);
  TEST_ASSERT_GREATER_THAN_INT(0, r.badFrames);
  // Le risposte si ripetono batteria, celle, batteria: rovinando la terza si
  // perde esattamente meta' delle 40 letture della batteria.
  TEST_ASSERT_EQUAL_INT(20, r.basicOk);
  TEST_ASSERT_FALSE(r.wrongData);  // nessun valore corrotto arriva al display
}

void test_session_survives_truncated_frames() {
  const Result r = runSession(Fault::TruncateThird, 60000);
  TEST_ASSERT_FALSE(r.timedOut);
  // Le risposte si ripetono batteria, celle, batteria: rovinando la terza si
  // perde esattamente meta' delle 40 letture della batteria.
  TEST_ASSERT_EQUAL_INT(20, r.basicOk);
  TEST_ASSERT_FALSE(r.wrongData);
}

void test_session_without_cells_keeps_battery_data() {
  const Result r = runSession(Fault::NoCells, 60000);
  TEST_ASSERT_FALSE(r.timedOut);
  TEST_ASSERT_EQUAL_INT(0, r.cellsOk);
  TEST_ASSERT_GREATER_THAN_INT(30, r.basicOk);
}

void test_session_silence_ends_the_link() {
  Result r = runSession(Fault::Silent, 60000);
  TEST_ASSERT_TRUE(r.timedOut);
  TEST_ASSERT_EQUAL_UINT32(10000, r.endMs);
  r = runSession(Fault::None, 60000, 20000);
  TEST_ASSERT_TRUE(r.timedOut);
  TEST_ASSERT_UINT32_WITHIN(1600, 29000, r.endMs);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_no_notices_when_all_is_well);
  RUN_TEST(test_no_notices_without_data);
  RUN_TEST(test_each_protection_bit_from_frame_to_text);
  RUN_TEST(test_notices_order_rotation_and_limit);
  RUN_TEST(test_status_view);
  RUN_TEST(test_machine_happy_path_and_loss);
  RUN_TEST(test_machine_keeps_trying_with_bounded_wait);
  RUN_TEST(test_machine_mute_connection_does_not_reset_wait);
  RUN_TEST(test_machine_ignores_events_out_of_place);
  RUN_TEST(test_session_clean);
  RUN_TEST(test_session_tiny_fragments);
  RUN_TEST(test_session_survives_corrupt_frames);
  RUN_TEST(test_session_survives_truncated_frames);
  RUN_TEST(test_session_without_cells_keeps_battery_data);
  RUN_TEST(test_session_silence_ends_the_link);
  return UNITY_END();
}
