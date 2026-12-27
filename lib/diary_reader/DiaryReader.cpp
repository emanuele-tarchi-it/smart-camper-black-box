#include "DiaryReader.h"

#include <string.h>

// Riga: S1;<numero>;<utc>;<tipo>[;chiave=valore...]
struct DiaryReader::Line {
  uint32_t id;
  uint32_t utc;
  char type[3];
  bool hasPosition;
  GeoPoint position;
  uint32_t odometer, ref, litres, cost, kilometres, minutes;
  int8_t full;
};

namespace {

bool parseNumber(const char*& p, int64_t limit, int64_t& out) {
  const bool negative = *p == '-';
  if (negative) ++p;
  if (*p < '0' || *p > '9') return false;
  int64_t value = 0;
  while (*p >= '0' && *p <= '9') {
    value = value * 10 + (*p++ - '0');
    if (value > limit) return false;
  }
  out = negative ? -value : value;
  return true;
}

bool parseU32(const char* text, uint32_t& out) {
  int64_t value;
  if (!parseNumber(text, 0xFFFFFFFFLL, value) || *text != '\0' || value < 0) return false;
  out = static_cast<uint32_t>(value);
  return true;
}

}  // namespace

void DiaryReader::clear() {
  last_ = losses_ = 0;
  memset(&trip_, 0, sizeof(trip_));
  memset(refuels_, 0, sizeof(refuels_));
  memset(stops_, 0, sizeof(stops_));
  refuelCount_ = stopCount_ = 0;
}

bool DiaryReader::add(uint32_t number, const char* text, size_t length) {
  if (length >= kMaxDiaryText) return false;
  char body[kMaxDiaryText];
  memcpy(body, text, length);
  body[length] = '\0';
  if (strlen(body) != length) return false;

  Line line;
  memset(&line, 0, sizeof(line));
  line.full = -1;
  int index = 0;
  for (char* field = body; field != nullptr; ++index) {
    char* next = strchr(field, ';');
    if (next != nullptr) *next++ = '\0';
    if (index == 0) {
      if (strcmp(field, "S1") != 0) return false;
    } else if (index == 1) {
      if (!parseU32(field, line.id)) return false;
    } else if (index == 2) {
      if (!parseU32(field, line.utc)) return false;
    } else if (index == 3) {
      if (strlen(field) != 2) return false;
      memcpy(line.type, field, 3);
    } else if (field[0] != '\0' && field[1] == '=') {
      const char* value = field + 2;
      uint32_t number = 0;
      if (field[0] == 'p') {
        int64_t lat, lon;
        if (!parseNumber(value, 900000000, lat) || *value++ != ',' || !parseNumber(value, 1800000000, lon) || *value)
          return false;
        line.position.latE7 = static_cast<int32_t>(lat);
        line.position.lonE7 = static_cast<int32_t>(lon);
        line.hasPosition = true;
      } else if (strchr("orlckmf", field[0]) != nullptr) {
        if (!parseU32(value, number)) return false;
        switch (field[0]) {
          case 'o': line.odometer = number; break;
          case 'r': line.ref = number; break;
          case 'l': line.litres = number; break;
          case 'c': line.cost = number; break;
          case 'k': line.kilometres = number; break;
          case 'm': line.minutes = number; break;
          case 'f': line.full = number ? 1 : 0; break;
        }
      }  // chiavi sconosciute: scritte da una versione futura, si ignorano
    }
    field = next;
  }
  if (index < 4 || line.id == 0 || line.id != number) return false;
  if (line.id <= last_) return true;  // gia' vista: doppione innocuo
  last_ = line.id;
  apply(line);
  return true;
}

void DiaryReader::apply(const Line& l) {
  Moment moment;
  moment.utcSeconds = l.utc;
  moment.hasPosition = l.hasPosition;
  moment.position = l.position;
  moment.odometerMetres = l.odometer;

  if (strcmp(l.type, "DP") == 0) {
    if (openStop() != nullptr) {
      Stop& stop = stops_[stopCount_ - 1];
      const uint32_t from = stop.moment.utcSeconds;
      stop.minutes = from && l.utc > from ? (l.utc - from) / 60 : l.minutes;
      stop.ended = true;
      // Spento durante una sosta lunga: il viaggio era finito li'.
      if (trip_.open && stop.minutes >= kTripEndMinutes) {
        trip_.end = stop.moment;
        trip_.open = false;
      }
    }
    if (!trip_.open) {
      memset(&trip_, 0, sizeof(trip_));
      trip_.id = l.id;
      trip_.start = moment;
      trip_.open = true;
    }
  } else if (strcmp(l.type, "TE") == 0) {
    if (!trip_.open) return;
    trip_.end = openStop() != nullptr ? openStop()->moment : moment;
    trip_.open = false;
  } else if (strcmp(l.type, "ST") == 0) {
    if (stopCount_ == kMaxStops) memmove(stops_, stops_ + 1, sizeof(Stop) * --stopCount_);
    Stop& stop = stops_[stopCount_++];
    memset(&stop, 0, sizeof(stop));
    stop.id = l.id;
    stop.moment = moment;
  } else if (strcmp(l.type, "RF") == 0) {
    Refuel refuel;
    memset(&refuel, 0, sizeof(refuel));
    refuel.id = l.id;
    refuel.moment = moment;
    refuel.details.fullTank = -1;
    insertRefuel(refuel);
  } else if (strcmp(l.type, "RD") == 0) {
    Refuel* refuel = mutableRefuel(l.ref);
    if (refuel == nullptr) return;
    if (l.litres) refuel->details.centilitres = l.litres;
    if (l.cost) refuel->details.costCents = l.cost;
    if (l.kilometres) refuel->details.odometerKm = l.kilometres;
    if (l.full >= 0) refuel->details.fullTank = l.full;
  } else if (strcmp(l.type, "GP") == 0) {
    ++losses_;
  }  // tipi sconosciuti: scritti da una versione futura, si ignorano
}

void DiaryReader::insertRefuel(const Refuel& refuel) {
  if (refuelCount_ == kMaxRefuels) {
    // Si dimentica il piu' vecchio gia' completo; resta comunque nel file.
    size_t victim = 0;
    while (victim < refuelCount_ && refuels_[victim].pending()) ++victim;
    if (victim == refuelCount_) victim = 0;
    memmove(refuels_ + victim, refuels_ + victim + 1, sizeof(Refuel) * (refuelCount_ - victim - 1));
    --refuelCount_;
  }
  refuels_[refuelCount_++] = refuel;
}

Refuel* DiaryReader::mutableRefuel(uint32_t id) {
  for (size_t i = 0; i < refuelCount_; ++i) {
    if (refuels_[i].id == id) return &refuels_[i];
  }
  return nullptr;
}

const Refuel* DiaryReader::findRefuel(uint32_t id) const { return const_cast<DiaryReader*>(this)->mutableRefuel(id); }

const Stop* DiaryReader::openStop() const {
  return stopCount_ > 0 && !stops_[stopCount_ - 1].ended ? &stops_[stopCount_ - 1] : nullptr;
}

size_t DiaryReader::pendingCount() const {
  size_t count = 0;
  for (size_t i = 0; i < refuelCount_; ++i) count += refuels_[i].pending() ? 1 : 0;
  return count;
}

const Refuel* DiaryReader::pending(size_t index) const {
  for (size_t i = 0; i < refuelCount_; ++i) {
    if (refuels_[i].pending() && index-- == 0) return &refuels_[i];
  }
  return nullptr;
}

uint32_t DiaryReader::milliEuroPerLitre(const RefuelDetails& d) {
  if (!d.centilitres || !d.costCents) return 0;
  return static_cast<uint32_t>((d.costCents * 1000ULL + d.centilitres / 2) / d.centilitres);
}

bool DiaryReader::fuelStats(uint32_t refuelId, FuelStats& out) const {
  size_t index = 0;
  while (index < refuelCount_ && refuels_[index].id != refuelId) ++index;
  if (index == refuelCount_) return false;
  const Refuel& last = refuels_[index];
  if (last.pending() || last.details.fullTank != 1) return false;
  uint64_t litres = 0;
  uint64_t cost = 0;
  for (size_t i = index;; --i) {
    const Refuel& r = refuels_[i];
    if (r.pending()) return false;
    if (i != index && r.details.fullTank == 1) {
      if (last.details.odometerKm <= r.details.odometerKm) return false;
      out.kilometres = last.details.odometerKm - r.details.odometerKm;
      out.centilitres = static_cast<uint32_t>(litres);
      out.costCents = static_cast<uint32_t>(cost);
      return true;
    }
    litres += r.details.centilitres;
    cost += r.details.costCents;
    if (i == 0) return false;  // nessun pieno precedente
  }
}

bool DiaryReader::latestFuelStats(FuelStats& out) const {
  for (size_t i = refuelCount_; i > 0; --i) {
    if (fuelStats(refuels_[i - 1].id, out)) return true;
  }
  return false;
}
