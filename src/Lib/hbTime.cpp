// The campaign calendar (the original's L:\mcx\Lib\hbTime.cpp): docs/calendar.md. Nothing in the game calls it.
#include "Lib/hbTime.h"

namespace {
constexpr int32_t MINUTES_A_DAY = 1440;
constexpr int32_t MINUTES_A_YEAR = 365 * MINUTES_A_DAY;       // 0x80520
constexpr int32_t MINUTES_A_LEAP_YEAR = 366 * MINUTES_A_DAY;  // 0x80ac0

// The original's sums are 32-bit and wrap.
int32_t add32(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
int32_t sub32(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }

// 0x007806e0 and 0x00780708: one string each; a month's name is where it starts (3 and 9 characters on).
const char SHORT_MONTHS[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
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

// Minutes since the start of 3000 as a date: whole years off first, then months, days, hours. The day comes out
// counted from 0. Quirk (kept): in a leap year, a count in its last day takes off 366 days (the test is "a year or
// more", then a leap year's length), leaving it negative: the date stays 1 January 0:00 of the next year, its
// minute the negative count's low byte. docs/calendar.md.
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

// A date as minutes since the start of 3000. Quirks (kept): the day counts from 1 here (from 0 in LongToHBDate), and
// the months before it add the date's own month's length that many times, not each earlier month's. A year before
// 3000 adds no years. docs/calendar.md.
int32_t HBDate::HBDateToLong(HBDate* date) {
  int32_t n = int32_t(date->minute) +
              int32_t((uint32_t(date->hour) + uint32_t(date->day) * 24 - 24) * 60);
  const uint8_t m = date->month;
  for (uint32_t k = m; k != 0; --k) n = add32(n, int32_t(MonthLength(m, date->year)) * MINUTES_A_DAY);
  for (int16_t y = date->year; y > 3000; --y)
    n = add32(n, IsLeapYear(y) != 0 ? MINUTES_A_LEAP_YEAR : MINUTES_A_YEAR);
  return n;
}

// Every fourth year, but not a hundredth one unless it is a thousandth: 3000 is a leap year, 3100 to 3900 aren't.
// Quirk (kept): Gregorian's is the four hundredth (docs/discoveries.md).
int32_t HBDate::IsLeapYear(int16_t y) {
  const int32_t v = y;
  if (v % 4 != 0) return 0;
  if (v % 100 == 0 && v % 1000 != 0) return 0;
  return 1;
}

uint8_t HBDate::MonthLength(uint8_t m, int16_t y) {
  const uint8_t lengths[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m == 1 && IsLeapYear(y) != 0) return 29;
  // FIX (A): a month past 11 reads past the original's table into its stack frame (the saved registers and the
  // return address); 0 here.
  if (m > 11) return 0;
  return lengths[m];
}

// The hour, 0 to 23 with military, else 0 to 11.
uint8_t HBDate::GetHour(int32_t military) {
  if (military != 0) return hour;
  return uint8_t(hour % 12);
}

// The month's name and the rest of the table after it (the caller takes 3 characters).
const char* HBDate::GetShortMonth(uint8_t m) {
  // FIX (A): past 11 the original points past its table, into the strings after it; an empty string here.
  if (m > 11) return "";
  return SHORT_MONTHS + m * 3;
}

// The month's name padded to 9, and the rest of the table after it (the caller takes 9 characters).
const char* HBDate::GetLongMonth(uint8_t m) {
  if (m > 11) return "";  // FIX (A), as GetShortMonth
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

// The difference, 0 at least (the sign of the 32-bit difference).
void HBDate::operator-=(HBDate date) {
  const int32_t a = HBDateToLong(this);
  int32_t d = sub32(a, HBDateToLong(&date));
  if (d < 0) d = 0;
  *this = LongToHBDate(d);
}

// Quirk (kept): when the minutes can be taken off (the difference not negative), the date is set to the start, 1
// January 3000 0:00 (LongToHBDate(0)), not to the difference; when they can't, it is left as it was.
// docs/calendar.md.
void HBDate::operator-=(int32_t minutes) {
  if (sub32(HBDateToLong(this), minutes) >= 0) *this = LongToHBDate(0);
}
