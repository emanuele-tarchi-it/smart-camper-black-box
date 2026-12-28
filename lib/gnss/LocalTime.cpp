#include "LocalTime.h"

#include "Nmea.h"

namespace {
const uint32_t kDay = 86400;
const uint32_t kHour = 3600;

// 01:00 UTC dell'ultima domenica di un mese di 31 giorni.
uint32_t lastSunday(int year, int month) {
  const uint32_t last = utcToSeconds(year, month, 31, 1, 0, 0);
  const uint32_t weekday = (last / kDay + 4) % 7;  // il 1/1/1970 era giovedi'; 0 = domenica
  return last - weekday * kDay;
}

int yearOf(uint32_t utcSeconds) {
  int year = 1970 + static_cast<int>(utcSeconds / kDay / 366);  // mai oltre l'anno giusto
  while (year < 2105 && utcSeconds >= utcToSeconds(year + 1, 1, 1, 0, 0, 0)) ++year;
  return year;
}
}  // namespace

void calendarDay(uint32_t seconds, int& year, int& month, int& day) {
  year = yearOf(seconds);
  month = 12;
  while (month > 1 && seconds < utcToSeconds(year, month, 1, 0, 0, 0)) --month;
  day = 1 + static_cast<int>((seconds - utcToSeconds(year, month, 1, 0, 0, 0)) / kDay);
}

LocalTime italianTime(uint32_t utcSeconds, bool automatic) {
  LocalTime local = {utcSeconds + kHour, false};
  if (!automatic) return local;
  const int year = yearOf(utcSeconds);
  local.summer = utcSeconds >= lastSunday(year, 3) && utcSeconds < lastSunday(year, 10);
  if (local.summer) local.seconds += kHour;
  return local;
}
