#include "Diary.h"

#include <stdio.h>
#include <string.h>

#include "Crc32.h"

// Riga: S1;<id>;<utc>;<tipo>[;chiave=valore...];*<CRC32>
struct Diary::Line {
  uint32_t id;
  uint32_t utc;
  char type[3];
  bool hasPosition;
  GeoPoint position;
  uint32_t odometer, ref, litres, cost, kilometres, minutes;
  int8_t full;
  bool hasText;
};

namespace {

// Azzera davvero: un memset su dati non piu' letti puo' essere eliminato.
void wipe(void* data, size_t size) {
  volatile uint8_t* p = static_cast<volatile uint8_t*>(data);
  while (size-- > 0) *p++ = 0;
}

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

void appendMoment(char* out, size_t size, const Moment& m) {
  size_t used = strlen(out);
  if (m.hasPosition) {
    snprintf(out + used, size - used, ";p=%ld,%ld", static_cast<long>(m.position.latE7),
             static_cast<long>(m.position.lonE7));
    used = strlen(out);
  }
  if (m.odometerMetres > 0) snprintf(out + used, size - used, ";o=%lu", static_cast<unsigned long>(m.odometerMetres));
}

}  // namespace

Diary::Diary(DiarySink& sink)
    : sink_(sink),
      blind_(false),
      tailDirty_(false),
      nextId_(1),
      goodLines_(0),
      badLines_(0),
      notes_(0),
      trip_(),
      refuels_(),
      refuelCount_(0),
      stops_(),
      stopCount_(0),
      partial_(),
      partialLength_(0),
      partialOverflow_(false) {}

// --- Rilettura ---------------------------------------------------------------------

void Diary::beginBlind(uint32_t nextId) {
  beginLoad();
  wipe(refuels_, sizeof(refuels_));
  wipe(stops_, sizeof(stops_));
  wipe(partial_, sizeof(partial_));
  blind_ = true;
  nextId_ = nextId;
}

void Diary::beginLoad() {
  blind_ = false;
  tailDirty_ = false;
  nextId_ = 1;
  goodLines_ = badLines_ = notes_ = 0;
  memset(&trip_, 0, sizeof(trip_));
  refuelCount_ = stopCount_ = 0;
  partialLength_ = 0;
  partialOverflow_ = false;
}

void Diary::load(const char* data, size_t length) {
  for (size_t i = 0; i < length; ++i) {
    const char c = data[i];
    if (c != '\n') {
      if (partialLength_ < kMaxLine) {
        partial_[partialLength_++] = c;
      } else {
        partialOverflow_ = true;
      }
      continue;
    }
    if (partialLength_ > 0 && partial_[partialLength_ - 1] == '\r') --partialLength_;  // aperto con Windows
    if (partialOverflow_ || partialLength_ > 0) {
      if (!partialOverflow_ && applyLine(partial_, partialLength_)) {
        ++goodLines_;
      } else {
        ++badLines_;
      }
    }
    partialLength_ = 0;
    partialOverflow_ = false;
  }
}

void Diary::finishLoad() {
  // Una coda senza "a capo" e' una scrittura interrotta. Se il controllo torna
  // la riga e' completa e si tiene; in ogni caso la prossima va a capo.
  tailDirty_ = partialLength_ > 0 || partialOverflow_;
  if (tailDirty_) {
    if (!partialOverflow_ && applyLine(partial_, partialLength_)) {
      ++goodLines_;
    } else {
      ++badLines_;
    }
  }
  partialLength_ = 0;
  partialOverflow_ = false;
}

bool Diary::applyLine(const char* text, size_t length) {
  // ";*" + 8 cifre esadecimali
  if (length < 14 || length > kMaxLine) return false;
  const size_t bodyLength = length - 10;
  if (text[bodyLength] != ';' || text[bodyLength + 1] != '*') return false;
  uint32_t expected = 0;
  for (size_t i = bodyLength + 2; i < length; ++i) {
    const char c = text[i];
    const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
    if (digit < 0) return false;
    expected = expected << 4 | static_cast<uint32_t>(digit);
  }
  if (crc32(text, bodyLength) != expected) return false;

  char body[kMaxLine + 1];
  memcpy(body, text, bodyLength);
  body[bodyLength] = '\0';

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
      } else if (field[0] == 't') {
        line.hasText = true;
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
  if (index < 4 || line.id == 0 || line.id == UINT32_MAX) return false;
  if (line.id < nextId_) return true;  // gia' applicata: doppione innocuo
  nextId_ = line.id + 1;
  apply(line);
  return true;
}

bool Diary::apply(const Line& l) {
  Moment moment;
  moment.utcSeconds = l.utc;
  moment.hasPosition = l.hasPosition;
  moment.position = l.position;
  moment.odometerMetres = l.odometer;

  if (strcmp(l.type, "TS") == 0) {
    memset(&trip_, 0, sizeof(trip_));
    trip_.id = l.id;
    trip_.start = moment;
    trip_.open = true;
  } else if (strcmp(l.type, "DP") == 0) {
    const Stop* open = openStop();
    if (open != nullptr) {
      Stop* stop = &stops_[stopCount_ - 1];
      const uint32_t from = stop->moment.utcSeconds;
      stop->minutes = from && l.utc > from ? (l.utc - from) / 60 : l.minutes;
      stop->ended = true;
      // Spento durante una sosta lunga: il viaggio era finito li'.
      if (trip_.open && stop->minutes >= kTripEndMinutes) {
        trip_.end = stop->moment;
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
    if (!trip_.open) return false;
    // Senza dati propri vale l'inizio della sosta in corso.
    const Stop* open = openStop();
    trip_.end = !l.utc && !l.hasPosition && !l.odometer && open != nullptr ? open->moment : moment;
    trip_.open = false;
  } else if (strcmp(l.type, "ST") == 0) {
    if (stopCount_ == kMaxStops) memmove(stops_, stops_ + 1, sizeof(Stop) * --stopCount_);
    Stop& stop = stops_[stopCount_++];
    memset(&stop, 0, sizeof(stop));
    stop.id = l.id;
    stop.moment = moment;
  } else if (strcmp(l.type, "SE") == 0) {
    Stop* stop = mutableStop(l.ref);
    if (stop == nullptr) return false;
    stop->minutes = l.minutes;
    stop->ended = true;
  } else if (strcmp(l.type, "RF") == 0) {
    Refuel refuel;
    memset(&refuel, 0, sizeof(refuel));
    refuel.id = l.id;
    refuel.order = l.ref ? l.ref : l.id;
    refuel.moment = moment;
    refuel.details.fullTank = -1;
    if (Stop* stop = mutableStop(l.ref)) stop->converted = true;
    insertRefuel(refuel);
  } else if (strcmp(l.type, "RD") == 0) {
    Refuel* refuel = mutableRefuel(l.ref);
    if (refuel == nullptr) return false;
    if (l.litres) refuel->details.centilitres = l.litres;
    if (l.cost) refuel->details.costCents = l.cost;
    if (l.kilometres) refuel->details.odometerKm = l.kilometres;
    if (l.full >= 0) refuel->details.fullTank = l.full;
  } else if (strcmp(l.type, "NT") == 0) {
    ++notes_;
  }
  return true;
}

void Diary::insertRefuel(const Refuel& refuel) {
  if (refuelCount_ == kMaxRefuels) {
    // Si dimentica il piu' vecchio gia' completo; resta comunque nel file.
    size_t victim = 0;
    while (victim < refuelCount_ && refuels_[victim].pending()) ++victim;
    if (victim == refuelCount_) victim = 0;
    memmove(refuels_ + victim, refuels_ + victim + 1, sizeof(Refuel) * (refuelCount_ - victim - 1));
    --refuelCount_;
  }
  size_t at = refuelCount_;
  while (at > 0 && refuels_[at - 1].order > refuel.order) --at;
  memmove(refuels_ + at + 1, refuels_ + at, sizeof(Refuel) * (refuelCount_ - at));
  refuels_[at] = refuel;
  ++refuelCount_;
}

// --- Scrittura ----------------------------------------------------------------------

uint32_t Diary::write(const char* body) {
  // body: "<utc>;<tipo>..." L'"a capo" iniziale isola un'eventuale riga spezzata.
  char text[kMaxLine + 4];
  const uint32_t id = nextId_;
  const size_t start = tailDirty_ ? 1 : 0;
  text[0] = '\n';
  const int bodyLength = snprintf(text + start, sizeof(text) - start, "S1;%lu;%s", static_cast<unsigned long>(id), body);
  if (bodyLength < 0 || static_cast<size_t>(bodyLength) + 10 > kMaxLine) return 0;
  const uint32_t crc = crc32(text + start, static_cast<size_t>(bodyLength));
  const size_t lineLength = static_cast<size_t>(bodyLength) + 10;
  snprintf(text + start + bodyLength, sizeof(text) - start - static_cast<size_t>(bodyLength), ";*%08lX\n",
           static_cast<unsigned long>(crc));
  if (!sink_.append(text, start + lineLength + 1)) {
    tailDirty_ = true;  // puo' esserne rimasto un pezzo
    ++nextId_;          // e se invece e' passata intera, l'id non va riusato
    return 0;
  }
  tailDirty_ = false;
  if (blind_) {
    ++nextId_;
    return id;
  }
  return applyLine(text + start, lineLength) ? id : 0;
}

uint32_t Diary::depart(const Moment& moment, uint32_t stopMinutes) {
  char body[128];
  snprintf(body, sizeof(body), "%lu;DP", static_cast<unsigned long>(moment.utcSeconds));
  if (stopMinutes > 0) {
    const size_t used = strlen(body);
    snprintf(body + used, sizeof(body) - used, ";m=%lu", static_cast<unsigned long>(stopMinutes));
  }
  appendMoment(body, sizeof(body), moment);
  return write(body);
}

uint32_t Diary::endTripAtStop() { return write("0;TE"); }

uint32_t Diary::markLoss() { return write("0;GP"); }

uint32_t Diary::startTrip(const Moment& moment) {
  if (trip_.open) return 0;
  char body[128];
  snprintf(body, sizeof(body), "%lu;TS", static_cast<unsigned long>(moment.utcSeconds));
  appendMoment(body, sizeof(body), moment);
  return write(body);
}

uint32_t Diary::endTrip(const Moment& moment) {
  if (!trip_.open) return 0;
  char body[128];
  snprintf(body, sizeof(body), "%lu;TE", static_cast<unsigned long>(moment.utcSeconds));
  appendMoment(body, sizeof(body), moment);
  return write(body);
}

uint32_t Diary::addStop(const Moment& moment) {
  char body[128];
  snprintf(body, sizeof(body), "%lu;ST", static_cast<unsigned long>(moment.utcSeconds));
  appendMoment(body, sizeof(body), moment);
  return write(body);
}

uint32_t Diary::endStop(uint32_t stopId, uint32_t minutes) {
  const Stop* stop = mutableStop(stopId);
  if (stop == nullptr || stop->ended) return 0;
  char body[64];
  snprintf(body, sizeof(body), "0;SE;r=%lu;m=%lu", static_cast<unsigned long>(stopId),
           static_cast<unsigned long>(minutes));
  return write(body);
}

uint32_t Diary::addRefuel(const Moment& moment) {
  char body[128];
  snprintf(body, sizeof(body), "%lu;RF", static_cast<unsigned long>(moment.utcSeconds));
  appendMoment(body, sizeof(body), moment);
  return write(body);
}

uint32_t Diary::refuelFromStop(uint32_t stopId) {
  const Stop* stop = mutableStop(stopId);
  if (stop == nullptr || stop->converted) return 0;
  // Ora, posizione e chilometri sono quelli della sosta, non di adesso.
  char body[128];
  snprintf(body, sizeof(body), "%lu;RF;r=%lu", static_cast<unsigned long>(stop->moment.utcSeconds),
           static_cast<unsigned long>(stopId));
  appendMoment(body, sizeof(body), stop->moment);
  return write(body);
}

uint32_t Diary::completeRefuel(uint32_t refuelId, const RefuelDetails& d) {
  if (findRefuel(refuelId) == nullptr) return 0;
  if (!d.centilitres && !d.costCents && !d.odometerKm && d.fullTank < 0) return 0;
  char body[128];
  size_t used = static_cast<size_t>(snprintf(body, sizeof(body), "0;RD;r=%lu", static_cast<unsigned long>(refuelId)));
  const uint32_t values[] = {d.centilitres, d.costCents, d.odometerKm};
  const char keys[] = {'l', 'c', 'k'};
  for (int i = 0; i < 3; ++i) {
    if (values[i] == 0) continue;
    used += static_cast<size_t>(
        snprintf(body + used, sizeof(body) - used, ";%c=%lu", keys[i], static_cast<unsigned long>(values[i])));
  }
  if (d.fullTank >= 0) snprintf(body + used, sizeof(body) - used, ";f=%d", d.fullTank ? 1 : 0);
  return write(body);
}

uint32_t Diary::addNote(uint32_t eventId, const char* text) {
  const size_t length = strlen(text);
  if (length == 0 || length > kMaxNote || eventId == 0 || eventId >= nextId_) return 0;
  char body[kMaxLine];
  size_t used = static_cast<size_t>(snprintf(body, sizeof(body), "0;NT;r=%lu;t=", static_cast<unsigned long>(eventId)));
  for (size_t i = 0; i < length; ++i) {
    const unsigned char c = static_cast<unsigned char>(text[i]);
    const bool special = c < 0x20 || c == ';' || c == '%' || c == '*' || c == 0x7F;
    if (used + 4 >= sizeof(body)) return 0;
    if (special) {
      used += static_cast<size_t>(snprintf(body + used, sizeof(body) - used, "%%%02X", c));
    } else {
      body[used++] = static_cast<char>(c);
      body[used] = '\0';
    }
  }
  return write(body);
}

// --- Domande -------------------------------------------------------------------------

Refuel* Diary::mutableRefuel(uint32_t id) {
  for (size_t i = 0; i < refuelCount_; ++i) {
    if (refuels_[i].id == id) return &refuels_[i];
  }
  return nullptr;
}

const Refuel* Diary::findRefuel(uint32_t id) const { return const_cast<Diary*>(this)->mutableRefuel(id); }

Stop* Diary::mutableStop(uint32_t id) {
  for (size_t i = 0; i < stopCount_; ++i) {
    if (stops_[i].id == id) return &stops_[i];
  }
  return nullptr;
}

const Stop* Diary::openStop() const {
  return stopCount_ > 0 && !stops_[stopCount_ - 1].ended ? &stops_[stopCount_ - 1] : nullptr;
}

size_t Diary::pendingCount() const {
  size_t count = 0;
  for (size_t i = 0; i < refuelCount_; ++i) count += refuels_[i].pending() ? 1 : 0;
  return count;
}

const Refuel* Diary::pending(size_t index) const {
  for (size_t i = 0; i < refuelCount_; ++i) {
    if (refuels_[i].pending() && index-- == 0) return &refuels_[i];
  }
  return nullptr;
}

uint32_t Diary::milliEuroPerLitre(const RefuelDetails& d) {
  if (!d.centilitres || !d.costCents) return 0;
  return static_cast<uint32_t>((d.costCents * 1000ULL + d.centilitres / 2) / d.centilitres);
}

bool Diary::fuelStats(uint32_t refuelId, FuelStats& out) const {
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

bool Diary::latestFuelStats(FuelStats& out) const {
  for (size_t i = refuelCount_; i > 0; --i) {
    if (fuelStats(refuels_[i - 1].id, out)) return true;
  }
  return false;
}
