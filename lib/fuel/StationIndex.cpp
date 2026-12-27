#include "StationIndex.h"

#include <string.h>

#include "Crc32.h"

namespace {
const uint32_t kCellSize = 8;     // id, indice della prima stazione
const uint32_t kStationSize = 4;  // scarti nella cella, 1/65536 di 0,1 gradi: 17 cm

uint32_t get32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }
uint16_t get16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
}  // namespace

bool StationIndex::open() {
  uint8_t h[kHeaderSize];
  stations_ = cells_ = 0;
  if (source_.size() < kHeaderSize || !source_.read(0, h, sizeof(h))) return false;
  if (memcmp(h, "SCBF", 4) != 0 || h[4] != 1 || get32(h + 88) != crc32(h, 88)) return false;
  const uint32_t cells = get32(h + 8);
  const uint32_t stations = get32(h + 12);
  const uint64_t expected = kHeaderSize + static_cast<uint64_t>(cells) * kCellSize + static_cast<uint64_t>(stations) * kStationSize;
  if (expected != source_.size()) return false;
  created_ = get32(h + 16);
  bodyCrc_ = get32(h + 20);
  memcpy(attribution_, h + 24, kAttributionSize);
  attribution_[kAttributionSize] = '\0';
  if (attribution_[0] == '\0') return false;  // senza fonte dichiarata non si usa
  cells_ = cells;
  stations_ = stations;
  return true;
}

bool StationIndex::verifyBody() {
  // CRC a pezzi: crc32 lavora su blocchi interi, qui si concatena a mano.
  uint8_t buffer[256];
  uint32_t crc = 0xFFFFFFFFu;
  for (uint32_t at = kHeaderSize; at < source_.size();) {
    const uint32_t left = source_.size() - at;
    const size_t count = left < sizeof(buffer) ? left : sizeof(buffer);
    if (!source_.read(at, buffer, count)) return false;
    for (size_t i = 0; i < count; ++i) {
      crc ^= buffer[i];
      for (int bit = 0; bit < 8; ++bit) crc = crc & 1 ? crc >> 1 ^ 0xEDB88320u : crc >> 1;
    }
    at += static_cast<uint32_t>(count);
  }
  return ~crc == bodyCrc_;
}

bool StationIndex::findCell(uint32_t id, uint32_t& first, uint32_t& end) {
  uint32_t low = 0;
  uint32_t high = cells_;
  uint8_t entry[kCellSize];
  while (low < high) {
    const uint32_t middle = low + (high - low) / 2;
    if (!source_.read(kHeaderSize + middle * kCellSize, entry, kCellSize)) {
      failed_ = true;
      return false;
    }
    const uint32_t found = get32(entry);
    if (found == id) {
      first = get32(entry + 4);
      end = stations_;
      if (middle + 1 < cells_) {
        if (!source_.read(kHeaderSize + (middle + 1) * kCellSize, entry, kCellSize)) {
          failed_ = true;
          return false;
        }
        end = get32(entry + 4);
      }
      failed_ = first > end || end > stations_;
      return !failed_;
    }
    if (found < id) {
      low = middle + 1;
    } else {
      high = middle;
    }
  }
  return false;
}

double StationIndex::nearestMetres(const GeoPoint& p, double maxMetres) {
  failed_ = false;
  if (stations_ == 0 || maxMetres > 5000) return -1;
  double best = -1;
  const int32_t latIndex = (p.latE7 + 900000000) / kCellE7;
  const int32_t lonIndex = static_cast<int32_t>((static_cast<int64_t>(p.lonE7) + 1800000000LL) / kCellE7);
  // Anche le celle accanto: il distributore puo' stare appena oltre il bordo.
  for (int32_t dLat = -1; dLat <= 1; ++dLat) {
    const int32_t lat = latIndex + dLat;
    if (lat < 0 || lat >= 1800) continue;
    for (int32_t dLon = -1; dLon <= 1; ++dLon) {
      const int32_t lon = (lonIndex + dLon + 3600) % 3600;
      uint32_t first, end;
      if (!findCell(cellId(lat, lon), first, end)) {
        if (failed_) return -1;
        continue;
      }
      uint8_t buffer[32 * kStationSize];
      while (first < end) {
        const uint32_t count = end - first < 32 ? end - first : 32;
        const uint32_t offset = kHeaderSize + cells_ * kCellSize + first * kStationSize;
        if (!source_.read(offset, buffer, count * kStationSize)) {
          failed_ = true;
          return -1;
        }
        for (uint32_t i = 0; i < count; ++i) {
          GeoPoint station;
          station.latE7 = lat * kCellE7 - 900000000 +
                          static_cast<int32_t>(static_cast<int64_t>(get16(buffer + i * 4)) * kCellE7 / 65536);
          station.lonE7 = static_cast<int32_t>(static_cast<int64_t>(lon) * kCellE7 - 1800000000LL +
                                               static_cast<int64_t>(get16(buffer + i * 4 + 2)) * kCellE7 / 65536);
          const double metres = distanceMetres(p, station);
          if (metres <= maxMetres && (best < 0 || metres < best)) best = metres;
        }
        first += count;
      }
    }
  }
  return best;
}
