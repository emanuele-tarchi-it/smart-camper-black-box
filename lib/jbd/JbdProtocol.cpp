#include "JbdProtocol.h"

#include <string.h>

namespace jbd {
namespace {

const uint8_t kStart = 0xDD;
const uint8_t kEnd = 0x77;
const uint8_t kBasicRequest[kRequestSize] = {0xDD, 0xA5, 0x03, 0x00, 0xFF, 0xFD, 0x77};
const uint8_t kCellsRequest[kRequestSize] = {0xDD, 0xA5, 0x04, 0x00, 0xFF, 0xFC, 0x77};
const size_t kBasicFixedLength = 23;  // fino al numero di sensori incluso
const int32_t kZeroCelsiusRaw = 2731;

uint16_t u16(const uint8_t* p) { return static_cast<uint16_t>((p[0] << 8) | p[1]); }

bool knownCommand(uint8_t command) {
  return command == static_cast<uint8_t>(Request::BasicInfo) ||
         command == static_cast<uint8_t>(Request::CellVoltages);
}

bool checksumMatches(const uint8_t* raw, size_t payloadLength) {
  const uint16_t received = u16(raw + 4 + payloadLength);
  if (checksum(raw + 2, payloadLength + 2) == received) return true;
  // Le fonti non chiariscono se lo stato rientra nella somma. Con stato 0 non
  // cambia nulla; per le risposte di errore, che sono vuote, valgono entrambe.
  return raw[2] != 0 && payloadLength == 0 && checksum(raw + 3, 1) == received;
}

}  // namespace

const uint8_t* requestBytes(Request request) {
  return request == Request::BasicInfo ? kBasicRequest : kCellsRequest;
}

uint16_t checksum(const uint8_t* data, size_t length) {
  uint16_t sum = 0;
  for (size_t i = 0; i < length; ++i) sum = static_cast<uint16_t>(sum + data[i]);
  return static_cast<uint16_t>(~sum + 1);
}

void FrameAssembler::push(const uint8_t* data, size_t length) {
  if (length > sizeof(buffer_) - size_) {
    size_ = 0;
    overflow_ = true;
    return;
  }
  memcpy(buffer_ + size_, data, length);
  size_ += length;
}

void FrameAssembler::drop(size_t count) {
  size_ -= count;
  memmove(buffer_, buffer_ + count, size_);
}

FrameEvent FrameAssembler::next(Frame& out) {
  if (overflow_) {
    overflow_ = false;
    return FrameEvent::Overflow;
  }
  size_t skip = 0;
  while (skip < size_ && buffer_[skip] != kStart) ++skip;
  if (skip > 0) drop(skip);

  if (size_ < 2) return FrameEvent::None;
  if (!knownCommand(buffer_[1])) {
    drop(1);
    return FrameEvent::BadHeader;
  }
  if (size_ < 4) return FrameEvent::None;
  const size_t payloadLength = buffer_[3];
  if (payloadLength > kMaxPayload) {
    drop(1);
    return FrameEvent::BadLength;
  }
  const size_t total = payloadLength + kOverhead;
  if (size_ < total) return FrameEvent::None;
  if (buffer_[total - 1] != kEnd) {
    drop(1);
    return FrameEvent::BadFooter;
  }
  if (!checksumMatches(buffer_, payloadLength)) {
    drop(1);
    return FrameEvent::BadChecksum;
  }
  memcpy(out.raw, buffer_, total);
  out.size = total;
  drop(total);
  return FrameEvent::FrameOk;
}

int32_t BasicInfo::powerMw() const {
  return static_cast<int32_t>(static_cast<int64_t>(voltageMv) * currentMa / 1000);
}

DecodeError decodeBasicInfo(const Frame& frame, BasicInfo& out) {
  if (frame.command() != static_cast<uint8_t>(Request::BasicInfo)) return DecodeError::WrongCommand;
  if (frame.status() != 0) return DecodeError::BmsError;
  const size_t length = frame.payloadLength();
  if (length < kBasicFixedLength) return DecodeError::BadPayload;
  const uint8_t* p = frame.payload();
  const size_t sensors = p[22];
  // Byte in piu' dopo le temperature sono ammessi (firmware recenti) e ignorati.
  if (length < kBasicFixedLength + 2 * sensors) return DecodeError::BadPayload;
  if (p[19] > 100) return DecodeError::Implausible;

  BasicInfo info;
  memset(&info, 0, sizeof(info));
  info.voltageMv = u16(p) * 10;
  info.currentMa = static_cast<int16_t>(u16(p + 2)) * 10;
  info.remainingMah = u16(p + 4) * 10;
  info.nominalMah = u16(p + 6) * 10;
  info.cycles = u16(p + 8);
  // p[10..11] data di produzione, p[12..15] bilanciamento: non usati in M1.
  info.protection = u16(p + 16);
  // p[18] versione software: non usata in M1.
  info.socPercent = p[19];
  info.fetStatus = p[20];
  info.cellCount = p[21];
  info.tempCount = static_cast<uint8_t>(sensors < kMaxTemps ? sensors : kMaxTemps);
  for (size_t i = 0; i < info.tempCount; ++i) {
    info.tempDeciC[i] = static_cast<int16_t>(u16(p + kBasicFixedLength + 2 * i) - kZeroCelsiusRaw);
  }
  out = info;
  return DecodeError::Ok;
}

DecodeError decodeCellVoltages(const Frame& frame, CellVoltages& out) {
  if (frame.command() != static_cast<uint8_t>(Request::CellVoltages)) return DecodeError::WrongCommand;
  if (frame.status() != 0) return DecodeError::BmsError;
  const size_t length = frame.payloadLength();
  if (length == 0 || length % 2 != 0 || length / 2 > kMaxCells) return DecodeError::BadPayload;

  CellVoltages cells;
  memset(&cells, 0, sizeof(cells));
  cells.count = static_cast<uint8_t>(length / 2);
  for (uint8_t i = 0; i < cells.count; ++i) {
    cells.mv[i] = u16(frame.payload() + 2 * i);
    if (cells.mv[i] < cells.mv[cells.minIndex]) cells.minIndex = i;
    if (cells.mv[i] > cells.mv[cells.maxIndex]) cells.maxIndex = i;
  }
  out = cells;
  return DecodeError::Ok;
}

const char* toString(FrameEvent event) {
  switch (event) {
    case FrameEvent::None: return "in attesa";
    case FrameEvent::FrameOk: return "ok";
    case FrameEvent::BadHeader: return "header inatteso";
    case FrameEvent::BadLength: return "lunghezza non plausibile";
    case FrameEvent::BadChecksum: return "checksum errato";
    case FrameEvent::BadFooter: return "footer errato";
    case FrameEvent::Overflow: return "buffer pieno";
  }
  return "?";
}

const char* toString(DecodeError error) {
  switch (error) {
    case DecodeError::Ok: return "ok";
    case DecodeError::WrongCommand: return "comando inatteso";
    case DecodeError::BmsError: return "il BMS segnala errore";
    case DecodeError::BadPayload: return "payload incoerente";
    case DecodeError::Implausible: return "valori non plausibili";
  }
  return "?";
}

}  // namespace jbd
