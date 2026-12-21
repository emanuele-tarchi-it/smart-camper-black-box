#include "Odometer.h"

#include "Crc32.h"

namespace {

const double kMinLearnMetres = 50000;     // sotto 50 km pesa troppo l'arrotondamento
const double kMaxMemoryMetres = 1000000;  // la storia pesa al massimo come 1000 km
const double kMinFactor = 0.90;
const double kMaxFactor = 1.10;
const double kMaxMetres = 9999999000.0;
const uint8_t kVersion = 1;

void put64(uint8_t* out, uint64_t value) {
  for (int i = 0; i < 8; ++i) out[i] = static_cast<uint8_t>(value >> (8 * i));
}
uint64_t get64(const uint8_t* in) {
  uint64_t value = 0;
  for (int i = 7; i >= 0; --i) value = value << 8 | in[i];
  return value;
}
uint32_t get32(const uint8_t* in) {
  return in[0] | in[1] << 8 | in[2] << 16 | static_cast<uint32_t>(in[3]) << 24;
}
void put32(uint8_t* out, uint32_t value) {
  for (int i = 0; i < 4; ++i) out[i] = static_cast<uint8_t>(value >> (8 * i));
}

}  // namespace

void Odometer::addGpsMetres(double metres) {
  if (metres > 0) gpsMetres_ += metres;
}

Odometer::Correction Odometer::correct(double realMetres) {
  Correction result = Correction::Started;
  if (started_) {
    result = Correction::ValueOnly;
    if (gpsMetres_ >= kMinLearnMetres) {
      const double ratio = (realMetres - baseMetres_) / gpsMetres_;
      if (ratio < kMinFactor || ratio > kMaxFactor) {
        result = Correction::Implausible;
      } else {
        // Media pesata sui chilometri: un tratto lungo conta piu' di uno corto.
        factor_ = (factor_ * learnedMetres_ + ratio * gpsMetres_) / (learnedMetres_ + gpsMetres_);
        learnedMetres_ += gpsMetres_;
        if (learnedMetres_ > kMaxMemoryMetres) learnedMetres_ = kMaxMemoryMetres;
        result = Correction::Learned;
      }
    }
  }
  started_ = true;
  baseMetres_ = realMetres;
  gpsMetres_ = 0;
  return result;
}

// Versione, avviato, fattore x1e6, base in cm, metri appresi, GPS in dm, CRC.
void Odometer::store(uint8_t (&out)[kStoredSize]) const {
  out[0] = kVersion;
  out[1] = started_ ? 1 : 0;
  put32(out + 2, static_cast<uint32_t>(factor_ * 1e6 + 0.5));
  put64(out + 6, static_cast<uint64_t>(baseMetres_ * 100 + 0.5));
  put32(out + 14, static_cast<uint32_t>(learnedMetres_ + 0.5));
  put32(out + 18, static_cast<uint32_t>(gpsMetres_ * 10 + 0.5));  // decimetri
  out[22] = out[23] = 0;
  put32(out + 24, crc32(out, 24));
}

bool Odometer::load(const uint8_t* data, size_t size) {
  if (size != kStoredSize || data[0] != kVersion || get32(data + 24) != crc32(data, 24)) return false;
  const double factor = get32(data + 2) / 1e6;
  const double base = static_cast<double>(get64(data + 6)) / 100;
  if (factor < kMinFactor || factor > kMaxFactor || base > kMaxMetres) return false;
  started_ = data[1] != 0;
  factor_ = factor;
  baseMetres_ = base;
  learnedMetres_ = get32(data + 14);
  gpsMetres_ = get32(data + 18) / 10.0;
  return true;
}
