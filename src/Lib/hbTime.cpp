#include "Lib/hbTime.h"

namespace {
constexpr int32_t MINUTES_A_DAY = 1440;
constexpr int32_t MINUTES_A_YEAR = 365 * MINUTES_A_DAY;       // 0x80520
constexpr int32_t MINUTES_A_LEAP_YEAR = 366 * MINUTES_A_DAY;  // 0x80ac0

int32_t add32(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
int32_t sub32(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }

// SHORT_MONTHS 0x007806e0
const char SHORT_MONTHS[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
// LONG_MONTHS 0x00780708
const char LONG_MONTHS[] = "January  February March    April    May      June     July     August   SeptemberOctober  "
                           "November December ";
}  // namespace

HBDate::HBDate() {
  minute = 0;
  hour = 0;
  day = 0;
  month = 0;
  year = 3000;
}

HBDate HBDate::LongToHBDate(int32_t n) {
  HBDate date;
  int16_t y = 3000;
  while (n >= MINUTES_A_YEAR || (n >= MINUTES_A_LEAP_YEAR && IsLeapYear(y) != 0)) {
    if (IsLeapYear(y) != 0)
      n -= MINUTES_A_LEAP_YEAR;
    else
      n -= MINUTES_A_YEAR;
    y = int16_t(uint16_t(y) + 1);
  }
  uint8_t m = 0;
  if (n >= int32_t(MonthLength(0, y)) * MINUTES_A_DAY) {
    do {
      n -= int32_t(MonthLength(m, y)) * MINUTES_A_DAY;
      ++m;
    } while (n >= int32_t(MonthLength(m, y)) * MINUTES_A_DAY);
  }
  if (n >= MINUTES_A_DAY) {
    const uint32_t days = uint32_t(n) / MINUTES_A_DAY;
    n = int32_t(uint32_t(n) % MINUTES_A_DAY);
    date.day = uint8_t(date.day + days);
  }
  if (n >= 60) {
    const uint32_t hours = uint32_t(n) / 60;
    n = int32_t(uint32_t(n) % 60);
    date.hour = uint8_t(date.hour + hours);
  }
  date.minute = uint8_t(n);
  date.month = m;
  date.year = y;
  return date;
}

int32_t HBDate::HBDateToLong(HBDate* date) {
  int32_t n = int32_t(date->minute) +
              int32_t((uint32_t(date->hour) + uint32_t(date->day) * 24 - 24) * 60);
  const uint8_t m = date->month;
  for (uint32_t k = m; k != 0; --k) n = add32(n, int32_t(MonthLength(m, date->year)) * MINUTES_A_DAY);
  for (int16_t y = date->year; y > 3000; --y)
    n = add32(n, IsLeapYear(y) != 0 ? MINUTES_A_LEAP_YEAR : MINUTES_A_YEAR);
  return n;
}

int32_t HBDate::IsLeapYear(int16_t y) {
  const int32_t v = y;
  if (v % 4 != 0) return 0;
  if (v % 100 == 0 && v % 1000 != 0) return 0;
  return 1;
}

uint8_t HBDate::MonthLength(uint8_t m, int16_t y) {
  const uint8_t lengths[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m == 1 && IsLeapYear(y) != 0) return 29;
  // FIX (A): docs/fixes.md (HBDate::MonthLength).
  if (m > 11) return 0;
  return lengths[m];
}

uint8_t HBDate::GetHour(int32_t military) {
  if (military != 0) return hour;
  return uint8_t(hour % 12);
}

const char* HBDate::GetShortMonth(uint8_t m) {
  // FIX (A): docs/fixes.md (HBDate::GetShortMonth).
  if (m > 11) return "";
  return SHORT_MONTHS + m * 3;
}

const char* HBDate::GetLongMonth(uint8_t m) {
  if (m > 11) return "";  // FIX (A): docs/fixes.md (HBDate::GetLongMonth).
  return LONG_MONTHS + m * 9;
}

void HBDate::operator=(HBDate date) {
  minute = date.minute;
  hour = date.hour;
  day = date.day;
  month = date.month;
  year = date.year;
}

void HBDate::operator=(int32_t minutes) { *this = LongToHBDate(minutes); }

void HBDate::operator+=(HBDate date) {
  const int32_t a = HBDateToLong(this);
  *this = LongToHBDate(add32(HBDateToLong(&date), a));
}

void HBDate::operator+=(int32_t minutes) { *this = LongToHBDate(add32(HBDateToLong(this), minutes)); }

void HBDate::operator-=(HBDate date) {
  const int32_t a = HBDateToLong(this);
  int32_t d = sub32(a, HBDateToLong(&date));
  if (d < 0) d = 0;
  *this = LongToHBDate(d);
}

void HBDate::operator-=(int32_t minutes) {
  if (sub32(HBDateToLong(this), minutes) >= 0) *this = LongToHBDate(0);
}
