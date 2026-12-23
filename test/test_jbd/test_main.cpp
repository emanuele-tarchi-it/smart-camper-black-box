#include <string.h>
#include <unity.h>

#include "JbdProtocol.h"

using namespace jbd;

// --- Frame pubblicati (fonti in docs/bms-jbd-protocol.md) ---------------------
// A: powermon, 58,88 V / 0 A / 72 % / 15 celle / 2 sensori
static const uint8_t kDocBasic[] = {
    0xDD, 0x03, 0x00, 0x1B, 0x17, 0x00, 0x00, 0x00, 0x02, 0xD0, 0x03, 0xE8, 0x00, 0x00, 0x20, 0x78, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x48, 0x03, 0x0F, 0x02, 0x0B, 0x76, 0x0B, 0x82, 0xFB, 0xFF, 0x77};
// B: documento JBD, 66,23 V / -20,12 A (scarica) / 87 % / 17 celle / 4 sensori
static const uint8_t kDocDischarge[] = {
    0xDD, 0x03, 0x00, 0x1F, 0x19, 0xDF, 0xF8, 0x24, 0x0D, 0xA5, 0x0F, 0xA0, 0x00,
    0x02, 0x24, 0x91, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x12, 0x57, 0x03, 0x11,
    0x04, 0x0B, 0x98, 0x0B, 0xA9, 0x0B, 0x96, 0x0B, 0x97, 0xF8, 0x9A, 0x77};
// C: documento JBD, 15 celle
static const uint8_t kDocCells[] = {
    0xDD, 0x04, 0x00, 0x1E, 0x0F, 0x66, 0x0F, 0x63, 0x0F, 0x63, 0x0F, 0x64, 0x0F, 0x3E, 0x0F, 0x63, 0x0F, 0x37, 0x0F,
    0x5B, 0x0F, 0x65, 0x0F, 0x3B, 0x0F, 0x63, 0x0F, 0x63, 0x0F, 0x3C, 0x0F, 0x66, 0x0F, 0x3D, 0xF9, 0xF9, 0x77};
// D: lo stesso documento stampa anche questo 0x03 a cui mancano due byte
static const uint8_t kDocMalformed[] = {
    0xDD, 0x03, 0x00, 0x1B, 0x17, 0x00, 0x00, 0x00, 0x02, 0xD0, 0x03, 0xE8, 0x00, 0x00, 0x20, 0x78,
    0x00, 0x00, 0x00, 0x00, 0x10, 0x48, 0x03, 0x0F, 0x02, 0x0B, 0x76, 0x0B, 0x82, 0xFB, 0xFF, 0x77};

// --- Frame REALI, letti il 23/12/2026 dal BMS JBD del camper di Emanuele -------
// Dal log ripulito della prova M1: nessun indirizzo ne' numero di serie.
// 13,35 V / 0 A / 250,2 di 320,8 Ah / 78 % / 8,3 gradi / 4 celle / 1 ciclo
static const uint8_t kRealBasic[] = {
    0xDD, 0x03, 0x00, 0x22, 0x05, 0x37, 0x00, 0x00, 0x61, 0xBC, 0x7D, 0x50, 0x00, 0x01,
    0x33, 0x16, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xD6, 0x4E, 0x03, 0x04, 0x01, 0x0A,
    0xFE, 0x00, 0x00, 0x00, 0x7D, 0x50, 0x61, 0xBC, 0x00, 0x07, 0xF9, 0x49, 0x77};
static const uint8_t kRealCells[] = {0xDD, 0x04, 0x00, 0x08, 0x0D, 0x0A, 0x0D, 0x0B,
                                     0x0D, 0x0A, 0x0D, 0x0C, 0xFF, 0x99, 0x77};

// --- Frame SINTETICI, costruiti per il caso 4S 320 Ah: NON catturati dal BMS -
// 13,28 V / -12,34 A / 278,4 di 320 Ah / 87 % / 21,5 e -5,2 gradi
static const uint8_t kSynth4s[] = {
    0xDD, 0x03, 0x00, 0x1B, 0x05, 0x30, 0xFB, 0x2E, 0x6C, 0xC0, 0x7D, 0x00, 0x00, 0x0C, 0x34, 0x6F, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x57, 0x03, 0x04, 0x02, 0x0B, 0x82, 0x0A, 0x77, 0xFA, 0xA1, 0x77};
static const uint8_t kSynthSoc101[] = {
    0xDD, 0x03, 0x00, 0x19, 0x05, 0x30, 0x00, 0x00, 0x6C, 0xC0, 0x7D, 0x00, 0x00, 0x0C, 0x34, 0x6F,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x65, 0x03, 0x04, 0x01, 0x0B, 0x82, 0xFC, 0x40, 0x77};
static const uint8_t kSynthExtraBytes[] = {
    0xDD, 0x03, 0x00, 0x21, 0x05, 0x30, 0x01, 0xF4, 0x6C, 0xC0, 0x7D, 0x00, 0x00, 0x0C, 0x34, 0x6F, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x20, 0x57, 0x03, 0x04, 0x01, 0x0B, 0x82, 0x00, 0x00, 0x00, 0x7D, 0x00, 0x6C, 0x80, 0x00, 0xF9, 0xE8, 0x77};
// Dichiara 4 sensori ma ne contiene uno
static const uint8_t kSynthSensorLie[] = {
    0xDD, 0x03, 0x00, 0x19, 0x05, 0x30, 0x01, 0xF4, 0x6C, 0xC0, 0x7D, 0x00, 0x00, 0x0C, 0x34, 0x6F,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x57, 0x03, 0x04, 0x04, 0x0B, 0x82, 0xFB, 0x56, 0x77};
static const uint8_t kSynthCells4[] = {0xDD, 0x04, 0x00, 0x08, 0x0C, 0xF9, 0x0C, 0xF6,
                                       0x0D, 0x02, 0x0C, 0xFD, 0xFC, 0xD9, 0x77};
static const uint8_t kSynthCellsOdd[] = {0xDD, 0x04, 0x00, 0x03, 0x0C, 0xF9, 0x0C, 0xFE, 0xEC, 0x77};
static const uint8_t kErrorStatusInSum[] = {0xDD, 0x03, 0x80, 0x00, 0xFF, 0x80, 0x77};
static const uint8_t kErrorStatusNotInSum[] = {0xDD, 0x03, 0x80, 0x00, 0x00, 0x00, 0x77};

static FrameAssembler assembler;
static Frame frame;

void setUp() {
  assembler.reset();
  memset(&frame, 0, sizeof(frame));
}
void tearDown() {}

#define ASSERT_EVENT(expected, actual) \
  TEST_ASSERT_EQUAL_STRING(toString(FrameEvent::expected), toString(actual))
#define ASSERT_DECODE(expected, actual) \
  TEST_ASSERT_EQUAL_STRING(toString(DecodeError::expected), toString(actual))

template <size_t N>
static void load(const uint8_t (&bytes)[N]) {
  assembler.push(bytes, N);
  ASSERT_EVENT(FrameOk, assembler.next(frame));
  TEST_ASSERT_EQUAL_UINT32(N, frame.size);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(bytes, frame.raw, N);
}

static void drainExpectingNoFrame() {
  for (int i = 0; i < 300; ++i) {
    const FrameEvent event = assembler.next(frame);
    if (event == FrameEvent::None) return;
    TEST_ASSERT_TRUE(event != FrameEvent::FrameOk);
  }
  TEST_FAIL_MESSAGE("next() non termina");
}

// --- Richieste ---------------------------------------------------------------
void test_requests_are_the_two_read_commands() {
  const uint8_t basic[] = {0xDD, 0xA5, 0x03, 0x00, 0xFF, 0xFD, 0x77};
  const uint8_t cells[] = {0xDD, 0xA5, 0x04, 0x00, 0xFF, 0xFC, 0x77};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(basic, requestBytes(Request::BasicInfo), 7);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(cells, requestBytes(Request::CellVoltages), 7);
}

void test_request_checksums_match_formula() {
  const Request all[] = {Request::BasicInfo, Request::CellVoltages};
  for (Request request : all) {
    const uint8_t* b = requestBytes(request);
    TEST_ASSERT_EQUAL_HEX16((b[4] << 8) | b[5], checksum(b + 2, 2));
  }
}

// --- Decodifica ----------------------------------------------------------------
void test_decode_published_basic() {
  load(kDocBasic);
  BasicInfo info;
  ASSERT_DECODE(Ok, decodeBasicInfo(frame, info));
  TEST_ASSERT_EQUAL_INT32(58880, info.voltageMv);
  TEST_ASSERT_EQUAL_INT32(0, info.currentMa);
  TEST_ASSERT_EQUAL_INT32(7200, info.remainingMah);
  TEST_ASSERT_EQUAL_INT32(10000, info.nominalMah);
  TEST_ASSERT_EQUAL_UINT8(72, info.socPercent);
  TEST_ASSERT_EQUAL_UINT8(3, info.fetStatus);
  TEST_ASSERT_EQUAL_UINT8(15, info.cellCount);
  TEST_ASSERT_EQUAL_UINT8(2, info.tempCount);
  TEST_ASSERT_EQUAL_INT16(203, info.tempDeciC[0]);
  TEST_ASSERT_EQUAL_INT16(215, info.tempDeciC[1]);
}

void test_decode_published_discharge_is_negative() {
  load(kDocDischarge);
  BasicInfo info;
  ASSERT_DECODE(Ok, decodeBasicInfo(frame, info));
  TEST_ASSERT_EQUAL_INT32(66230, info.voltageMv);
  TEST_ASSERT_EQUAL_INT32(-20120, info.currentMa);
  TEST_ASSERT_EQUAL_INT32(-1332547, info.powerMw());
  TEST_ASSERT_EQUAL_INT32(34930, info.remainingMah);
  TEST_ASSERT_EQUAL_UINT8(87, info.socPercent);
  TEST_ASSERT_EQUAL_UINT8(4, info.tempCount);
}

void test_decode_real_basic() {
  load(kRealBasic);
  TEST_ASSERT_EQUAL_UINT32(41, frame.size);
  BasicInfo info;
  ASSERT_DECODE(Ok, decodeBasicInfo(frame, info));  // 9 byte in piu' dopo la temperatura
  TEST_ASSERT_EQUAL_INT32(13350, info.voltageMv);
  TEST_ASSERT_EQUAL_INT32(0, info.currentMa);
  TEST_ASSERT_EQUAL_INT32(0, info.powerMw());
  TEST_ASSERT_EQUAL_INT32(250200, info.remainingMah);
  TEST_ASSERT_EQUAL_INT32(320800, info.nominalMah);
  TEST_ASSERT_EQUAL_UINT8(78, info.socPercent);
  TEST_ASSERT_EQUAL_UINT16(1, info.cycles);
  TEST_ASSERT_EQUAL_HEX16(0x0000, info.protection);
  TEST_ASSERT_EQUAL_UINT8(3, info.fetStatus);  // MOS di carica e scarica attivi
  TEST_ASSERT_EQUAL_UINT8(4, info.cellCount);
  TEST_ASSERT_EQUAL_UINT8(1, info.tempCount);
  TEST_ASSERT_EQUAL_INT16(83, info.tempDeciC[0]);
}

void test_decode_real_cells() {
  load(kRealCells);
  CellVoltages cells;
  ASSERT_DECODE(Ok, decodeCellVoltages(frame, cells));
  TEST_ASSERT_EQUAL_UINT8(4, cells.count);
  const uint16_t expected[] = {3338, 3339, 3338, 3340};
  TEST_ASSERT_EQUAL_UINT16_ARRAY(expected, cells.mv, 4);
  TEST_ASSERT_EQUAL_UINT16(2, cells.deltaMv());
}

void test_decode_synthetic_4s() {
  load(kSynth4s);
  BasicInfo info;
  ASSERT_DECODE(Ok, decodeBasicInfo(frame, info));
  TEST_ASSERT_EQUAL_INT32(13280, info.voltageMv);
  TEST_ASSERT_EQUAL_INT32(-12340, info.currentMa);
  TEST_ASSERT_EQUAL_INT32(278400, info.remainingMah);
  TEST_ASSERT_EQUAL_INT32(320000, info.nominalMah);
  TEST_ASSERT_EQUAL_INT32(-163875, info.powerMw());
  TEST_ASSERT_EQUAL_UINT8(4, info.cellCount);
  TEST_ASSERT_EQUAL_INT16(-52, info.tempDeciC[1]);
}

void test_decode_accepts_extra_trailing_bytes() {
  load(kSynthExtraBytes);
  BasicInfo info;
  ASSERT_DECODE(Ok, decodeBasicInfo(frame, info));
  TEST_ASSERT_EQUAL_INT32(5000, info.currentMa);
  TEST_ASSERT_EQUAL_INT16(215, info.tempDeciC[0]);
}

void test_decode_rejects_bad_payloads_and_keeps_output() {
  BasicInfo info;
  load(kDocBasic);
  ASSERT_DECODE(Ok, decodeBasicInfo(frame, info));
  load(kSynthSoc101);
  ASSERT_DECODE(Implausible, decodeBasicInfo(frame, info));
  load(kSynthSensorLie);
  ASSERT_DECODE(BadPayload, decodeBasicInfo(frame, info));
  load(kSynthCells4);
  ASSERT_DECODE(WrongCommand, decodeBasicInfo(frame, info));
  TEST_ASSERT_EQUAL_INT32(58880, info.voltageMv);
  TEST_ASSERT_EQUAL_UINT8(72, info.socPercent);
}

void test_decode_bms_error_status() {
  BasicInfo info;
  load(kErrorStatusInSum);
  ASSERT_DECODE(BmsError, decodeBasicInfo(frame, info));
  load(kErrorStatusNotInSum);
  ASSERT_DECODE(BmsError, decodeBasicInfo(frame, info));
}

void test_decode_cells() {
  CellVoltages cells;
  load(kDocCells);
  ASSERT_DECODE(Ok, decodeCellVoltages(frame, cells));
  TEST_ASSERT_EQUAL_UINT8(15, cells.count);
  TEST_ASSERT_EQUAL_UINT16(3942, cells.mv[0]);
  TEST_ASSERT_EQUAL_UINT16(3895, cells.mv[cells.minIndex]);
  TEST_ASSERT_EQUAL_UINT16(47, cells.deltaMv());
  load(kSynthCells4);
  ASSERT_DECODE(Ok, decodeCellVoltages(frame, cells));
  TEST_ASSERT_EQUAL_UINT8(4, cells.count);
  TEST_ASSERT_EQUAL_UINT8(1, cells.minIndex);
  TEST_ASSERT_EQUAL_UINT8(2, cells.maxIndex);
  TEST_ASSERT_EQUAL_UINT16(12, cells.deltaMv());
  load(kSynthCellsOdd);
  ASSERT_DECODE(BadPayload, decodeCellVoltages(frame, cells));
  TEST_ASSERT_EQUAL_UINT8(4, cells.count);
}

// --- Ricomposizione --------------------------------------------------------------
void test_reassembles_every_split_point() {
  for (size_t cut = 1; cut < sizeof(kSynth4s); ++cut) {
    assembler.reset();
    assembler.push(kSynth4s, cut);
    ASSERT_EVENT(None, assembler.next(frame));
    assembler.push(kSynth4s + cut, sizeof(kSynth4s) - cut);
    ASSERT_EVENT(FrameOk, assembler.next(frame));
    ASSERT_EVENT(None, assembler.next(frame));
  }
}

void test_reassembles_real_fragments_20_20_1() {
  // Come sono arrivate davvero, con MTU 23.
  assembler.push(kRealBasic, 20);
  ASSERT_EVENT(None, assembler.next(frame));
  assembler.push(kRealBasic + 20, 20);
  ASSERT_EVENT(None, assembler.next(frame));
  assembler.push(kRealBasic + 40, 1);
  ASSERT_EVENT(FrameOk, assembler.next(frame));
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kRealBasic, frame.raw, sizeof(kRealBasic));
  ASSERT_EVENT(None, assembler.next(frame));
}

void test_late_fragments_after_new_request_are_dropped() {
  // Caso NON osservato nella prova. A ogni richiesta il firmware azzera i resti:
  // una coda arrivata dopo non deve comporre un frame ne' rovinare il successivo.
  assembler.push(kRealBasic, 20);
  ASSERT_EVENT(None, assembler.next(frame));
  assembler.reset();
  assembler.push(kRealBasic + 20, sizeof(kRealBasic) - 20);
  drainExpectingNoFrame();
  load(kRealBasic);
}

void test_reassembles_byte_by_byte() {
  for (size_t i = 0; i + 1 < sizeof(kDocCells); ++i) {
    assembler.push(kDocCells + i, 1);
    ASSERT_EVENT(None, assembler.next(frame));
  }
  assembler.push(kDocCells + sizeof(kDocCells) - 1, 1);
  ASSERT_EVENT(FrameOk, assembler.next(frame));
}

void test_two_frames_in_one_notification() {
  uint8_t both[sizeof(kSynth4s) + sizeof(kSynthCells4)];
  memcpy(both, kSynth4s, sizeof(kSynth4s));
  memcpy(both + sizeof(kSynth4s), kSynthCells4, sizeof(kSynthCells4));
  assembler.push(both, sizeof(both));
  ASSERT_EVENT(FrameOk, assembler.next(frame));
  TEST_ASSERT_EQUAL_HEX8(0x03, frame.command());
  ASSERT_EVENT(FrameOk, assembler.next(frame));
  TEST_ASSERT_EQUAL_HEX8(0x04, frame.command());
  ASSERT_EVENT(None, assembler.next(frame));
}

void test_skips_leading_noise() {
  const uint8_t noise[] = {0x00, 0x77, 0x12, 0xFF};
  assembler.push(noise, sizeof(noise));
  assembler.push(kSynth4s, sizeof(kSynth4s));
  ASSERT_EVENT(FrameOk, assembler.next(frame));
}

void test_every_single_bit_corruption_is_rejected() {
  for (size_t i = 0; i < sizeof(kSynth4s); ++i) {
    for (int bit = 0; bit < 8; ++bit) {
      uint8_t bad[sizeof(kSynth4s)];
      memcpy(bad, kSynth4s, sizeof(bad));
      bad[i] = static_cast<uint8_t>(bad[i] ^ (1 << bit));
      assembler.reset();
      assembler.push(bad, sizeof(bad));
      drainExpectingNoFrame();
    }
  }
}

void test_bad_checksum_event_then_recovery() {
  uint8_t bad[sizeof(kSynth4s)];
  memcpy(bad, kSynth4s, sizeof(bad));
  bad[23] = 88;  // SOC alterato
  assembler.push(bad, sizeof(bad));
  ASSERT_EVENT(BadChecksum, assembler.next(frame));
  assembler.push(kSynth4s, sizeof(kSynth4s));
  ASSERT_EVENT(FrameOk, assembler.next(frame));
  BasicInfo info;
  ASSERT_DECODE(Ok, decodeBasicInfo(frame, info));
  TEST_ASSERT_EQUAL_UINT8(87, info.socPercent);
}

void test_bad_footer_length_and_header_events() {
  uint8_t bad[sizeof(kSynth4s)];
  memcpy(bad, kSynth4s, sizeof(bad));
  bad[sizeof(bad) - 1] = 0x00;
  assembler.push(bad, sizeof(bad));
  ASSERT_EVENT(BadFooter, assembler.next(frame));

  assembler.reset();
  const uint8_t hugeLength[] = {0xDD, 0x03, 0x00, 0xFF};
  assembler.push(hugeLength, sizeof(hugeLength));
  ASSERT_EVENT(BadLength, assembler.next(frame));

  assembler.reset();
  const uint8_t unknown[] = {0xDD, 0x05, 0x00, 0x00};
  assembler.push(unknown, sizeof(unknown));
  ASSERT_EVENT(BadHeader, assembler.next(frame));
}

void test_truncated_frame_never_completes() {
  for (size_t length = 0; length < sizeof(kSynth4s); ++length) {
    assembler.reset();
    assembler.push(kSynth4s, length);
    ASSERT_EVENT(None, assembler.next(frame));
  }
}

void test_truncated_then_valid_frame_recovers() {
  // Meta' frame, poi uno intero: il primo e' scartato, il secondo si salva.
  assembler.push(kSynth4s, 20);
  ASSERT_EVENT(None, assembler.next(frame));
  assembler.push(kSynth4s, sizeof(kSynth4s));
  FrameEvent event = FrameEvent::None;
  for (int i = 0; i < 50; ++i) {
    event = assembler.next(frame);
    if (event == FrameEvent::FrameOk || event == FrameEvent::None) break;
  }
  ASSERT_EVENT(FrameOk, event);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kSynth4s, frame.raw, sizeof(kSynth4s));
}

void test_published_malformed_example_is_rejected() {
  assembler.push(kDocMalformed, sizeof(kDocMalformed));
  ASSERT_EVENT(None, assembler.next(frame));  // dichiara piu' byte di quanti ne ha
  assembler.push(kDocBasic, sizeof(kDocBasic));
  ASSERT_EVENT(BadFooter, assembler.next(frame));
  ASSERT_EVENT(FrameOk, assembler.next(frame));
}

void test_overflow_is_reported_and_clears() {
  uint8_t junk[2 * kMaxFrame + 1];
  memset(junk, 0xDD, sizeof(junk));
  assembler.push(junk, sizeof(junk));
  ASSERT_EVENT(Overflow, assembler.next(frame));
  ASSERT_EVENT(None, assembler.next(frame));
  load(kSynth4s);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_requests_are_the_two_read_commands);
  RUN_TEST(test_request_checksums_match_formula);
  RUN_TEST(test_decode_published_basic);
  RUN_TEST(test_decode_published_discharge_is_negative);
  RUN_TEST(test_decode_real_basic);
  RUN_TEST(test_decode_real_cells);
  RUN_TEST(test_decode_synthetic_4s);
  RUN_TEST(test_decode_accepts_extra_trailing_bytes);
  RUN_TEST(test_decode_rejects_bad_payloads_and_keeps_output);
  RUN_TEST(test_decode_bms_error_status);
  RUN_TEST(test_decode_cells);
  RUN_TEST(test_reassembles_every_split_point);
  RUN_TEST(test_reassembles_real_fragments_20_20_1);
  RUN_TEST(test_late_fragments_after_new_request_are_dropped);
  RUN_TEST(test_reassembles_byte_by_byte);
  RUN_TEST(test_two_frames_in_one_notification);
  RUN_TEST(test_skips_leading_noise);
  RUN_TEST(test_every_single_bit_corruption_is_rejected);
  RUN_TEST(test_bad_checksum_event_then_recovery);
  RUN_TEST(test_bad_footer_length_and_header_events);
  RUN_TEST(test_truncated_frame_never_completes);
  RUN_TEST(test_truncated_then_valid_frame_recovers);
  RUN_TEST(test_published_malformed_example_is_rejected);
  RUN_TEST(test_overflow_is_reported_and_clears);
  return UNITY_END();
}
