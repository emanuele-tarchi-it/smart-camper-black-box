#include "Nmea.h"

#include <string.h>

namespace {

bool digit(char c) { return c >= '0' && c <= '9'; }

// Legge un decimale senza segno e lo restituisce moltiplicato per 10^decimals.
bool parseScaled(const char* text, uint8_t decimals, int64_t& out) {
  if (!digit(*text)) return false;
  int64_t value = 0;
  int digits = 0;
  while (digit(*text)) {
    if (++digits > 9) return false;
    value = value * 10 + (*text++ - '0');
  }
  if (*text == '.') {
    ++text;
    while (digit(*text)) {
      if (decimals > 0) {
        value = value * 10 + (*text - '0');
        --decimals;
      }
      ++text;
    }
  }
  if (*text != '\0') return false;
  while (decimals-- > 0) value *= 10;
  out = value;
  return true;
}

// ddmm.mmmm / dddmm.mmmm in decimilionesimi di grado.
bool parseCoordinate(const char* text, const char* side, char positive, char negative, int maxDegrees, int32_t& out) {
  int64_t raw;
  if (!parseScaled(text, 7, raw)) return false;
  if ((side[0] != positive && side[0] != negative) || side[1] != '\0') return false;
  const int64_t kMinute = 10000000;
  const int64_t degrees = raw / (100 * kMinute);
  const int64_t minutes = raw % (100 * kMinute);
  if (minutes >= 60 * kMinute) return false;
  const int64_t value = degrees * kMinute + (minutes + 30) / 60;
  if (value > maxDegrees * kMinute) return false;
  out = static_cast<int32_t>(side[0] == positive ? value : -value);
  return true;
}

int twoDigits(const char* text) { return digit(text[0]) && digit(text[1]) ? (text[0] - '0') * 10 + text[1] - '0' : -1; }

int hexValue(char c) {
  if (digit(c)) return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

int daysInMonth(int year, int month) {
  static const int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return month == 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0) ? 29 : kDays[month - 1];
}

bool parseTime(const char* time, const char* date, uint32_t& out) {
  if (strlen(time) < 6 || strlen(date) != 6) return false;
  const int hour = twoDigits(time), minute = twoDigits(time + 2), second = twoDigits(time + 4);
  const int day = twoDigits(date), month = twoDigits(date + 2), year = twoDigits(date + 4);
  if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 60) return false;
  if (year < 0 || month < 1 || month > 12 || day < 1 || day > daysInMonth(2000 + year, month)) return false;
  out = utcToSeconds(2000 + year, month, day, hour, minute, second);
  return true;
}

}  // namespace

uint32_t utcToSeconds(int year, int month, int day, int hour, int minute, int second) {
  uint32_t days = 0;
  for (int y = 1970; y < year; ++y) days += daysInMonth(y, 2) == 29 ? 366 : 365;
  for (int m = 1; m < month; ++m) days += static_cast<uint32_t>(daysInMonth(year, m));
  days += static_cast<uint32_t>(day - 1);
  return days * 86400u + static_cast<uint32_t>(hour * 3600 + minute * 60 + second);
}

NmeaParser::Event NmeaParser::feed(char c) {
  if (c == '$') {  // un nuovo inizio annulla sempre la frase a meta'
    length_ = 0;
    overflow_ = false;
    line_[length_++] = c;
    return Event::None;
  }
  if (length_ == 0) return Event::None;
  if (c == '\r' || c == '\n') {
    line_[length_] = '\0';
    const Event event = overflow_ ? Event::Bad : finish();
    length_ = 0;
    overflow_ = false;
    return event;
  }
  if (length_ >= kMaxSentence) {
    overflow_ = true;
  } else {
    line_[length_++] = c;
  }
  return Event::None;
}

NmeaParser::Event NmeaParser::finish() {
  // $TTFFF,...*HH
  char* star = strchr(line_, '*');
  if (star == nullptr || strlen(star) != 3) return Event::Bad;
  uint8_t sum = 0;
  for (const char* p = line_ + 1; p < star; ++p) sum = static_cast<uint8_t>(sum ^ static_cast<uint8_t>(*p));
  const int high = hexValue(star[1]);
  const int low = hexValue(star[2]);
  if (high < 0 || low < 0 || high * 16 + low != sum) return Event::Bad;
  *star = '\0';

  char* fields[kMaxFields];
  size_t count = 0;
  char* p = line_ + 1;
  while (count < kMaxFields) {
    fields[count++] = p;
    p = strchr(p, ',');
    if (p == nullptr) break;
    *p++ = '\0';
  }
  if (strlen(fields[0]) != 5) return Event::Other;
  if (strcmp(fields[0] + 2, "RMC") == 0) return readRmc(fields, count) ? Event::Rmc : Event::Bad;
  if (strcmp(fields[0] + 2, "GGA") == 0) return readGga(fields, count) ? Event::Gga : Event::Bad;
  return Event::Other;
}

bool NmeaParser::readRmc(char** f, size_t count) {
  if (count < 10) return false;
  data_.timeValid = parseTime(f[1], f[9], data_.utcSeconds);
  GeoPoint point;
  int64_t milliKnots = 0;
  const bool valid = f[2][0] == 'A' && parseCoordinate(f[3], f[4], 'N', 'S', 90, point.latE7) &&
                     parseCoordinate(f[5], f[6], 'E', 'W', 180, point.lonE7);
  data_.fix = valid;
  if (!valid) {
    data_.speedMmS = 0;
    return true;  // frase corretta, posizione non disponibile
  }
  data_.position = point;
  if (!parseScaled(f[7], 3, milliKnots) || milliKnots > 1000000) milliKnots = 0;
  data_.speedMmS = static_cast<int32_t>((milliKnots * 1852 + 1800) / 3600);  // 1 nodo = 1852 m/h
  return true;
}

bool NmeaParser::readGga(char** f, size_t count) {
  if (count < 9) return false;
  int64_t value = 0;
  data_.quality = parseScaled(f[6], 0, value) && value < 10 ? static_cast<uint8_t>(value) : 0;
  data_.satellites = parseScaled(f[7], 0, value) && value < 100 ? static_cast<uint8_t>(value) : 0;
  data_.hdopCenti = parseScaled(f[8], 2, value) && value < 10000 ? static_cast<uint16_t>(value) : 0;
  return true;
}
