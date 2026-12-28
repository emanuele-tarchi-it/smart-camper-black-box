// Protocollo JBD/Xiaoxiang, sola lettura. Nessuna dipendenza da Arduino o BLE.
// Fonti e incertezze: docs/bms-jbd-protocol.md
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace jbd {

// Le uniche richieste che il firmware sa costruire. Non esiste un'API per
// inviare byte arbitrari: aggiungere una scrittura richiede di cambiare qui.
enum class Request : uint8_t { BasicInfo = 0x03, CellVoltages = 0x04 };
constexpr size_t kRequestSize = 7;
const uint8_t* requestBytes(Request request);

uint16_t checksum(const uint8_t* data, size_t length);

constexpr size_t kOverhead = 7;      // DD cmd stato len ... chkH chkL 77
constexpr size_t kMaxPayload = 96;   // limite di plausibilita' per 0x03 e 0x04
constexpr size_t kMaxFrame = kMaxPayload + kOverhead;

struct Frame {
  uint8_t raw[kMaxFrame];
  size_t size;
  uint8_t command() const { return raw[1]; }
  uint8_t status() const { return raw[2]; }
  uint8_t payloadLength() const { return raw[3]; }
  const uint8_t* payload() const { return raw + 4; }
};

enum class FrameEvent : uint8_t {
  None,         // servono altri byte
  FrameOk,      // frame validato: header, lunghezza, checksum e footer
  BadHeader,    // 0xDD seguito da un comando che non abbiamo chiesto
  BadLength,    // lunghezza non plausibile
  BadChecksum,
  BadFooter,
  Overflow      // buffer pieno, contenuto scartato
};
const char* toString(FrameEvent event);

// Ricompone frame da notifiche BLE spezzate in punti qualsiasi.
// Uso: push(...) e poi next(...) finche' non restituisce None.
// Dopo un errore scarta un byte e cerca il prossimo 0xDD.
class FrameAssembler {
 public:
  FrameAssembler() : size_(0), overflow_(false) {}
  void push(const uint8_t* data, size_t length);
  FrameEvent next(Frame& out);
  void reset() { size_ = 0; overflow_ = false; }
  size_t pending() const { return size_; }

 private:
  void drop(size_t count);
  uint8_t buffer_[2 * kMaxFrame];
  size_t size_;
  bool overflow_;
};

constexpr size_t kMaxTemps = 8;
constexpr size_t kMaxCells = 32;

struct BasicInfo {
  int32_t voltageMv;
  int32_t currentMa;  // positiva = carica, negativa = scarica
  int32_t remainingMah;
  int32_t nominalMah;
  uint16_t cycles;
  uint16_t protection;
  uint8_t socPercent;
  uint8_t fetStatus;  // bit0 = MOS carica, bit1 = MOS scarica
  uint8_t cellCount;
  uint8_t tempCount;                // sensori salvati in tempDeciC
  int16_t tempDeciC[kMaxTemps];     // decimi di grado
  int32_t powerMw() const;          // calcolata: tensione x corrente
};

struct CellVoltages {
  uint8_t count;
  uint16_t mv[kMaxCells];
  uint8_t minIndex;
  uint8_t maxIndex;
  uint16_t deltaMv() const { return mv[maxIndex] - mv[minIndex]; }
};

enum class DecodeError : uint8_t { Ok, WrongCommand, BmsError, BadPayload, Implausible };
const char* toString(DecodeError error);

// In caso di errore out non viene modificato.
DecodeError decodeBasicInfo(const Frame& frame, BasicInfo& out);
DecodeError decodeCellVoltages(const Frame& frame, CellVoltages& out);

}  // namespace jbd
