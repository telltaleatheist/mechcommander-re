// The campaign calendar's months past 11 (docs/calendar.md), guarded (FIX (A)): the original's MonthLength reads past
// its 12 lengths into its stack frame, and the names past their tables into the strings after them. Run under the
// address sanitizer, a read past the table fails the run.
#include <cstdint>
#include <cstring>

#include "Lib/hbTime.h"
#include "check.h"

TEST(calendar_month_guards) {
  HBDate d;
  // In range, as the original: 3000 a leap year (its thousandth-year rule), the names with the rest of their table.
  EXPECT(d.MonthLength(1, 3000) == 29);
  EXPECT(d.MonthLength(1, 3100) == 28);
  EXPECT(d.MonthLength(11, 3001) == 31);
  EXPECT(std::strcmp(d.GetShortMonth(11), "Dec") == 0);
  EXPECT(std::strncmp(d.GetLongMonth(8), "SeptemberOctober  ", 18) == 0);
  for (int32_t m = 12; m < 256; ++m) {
    EXPECT(d.MonthLength(uint8_t(m), 3001) == 0);
    EXPECT(d.MonthLength(uint8_t(m), 3000) == 0);
    EXPECT(d.GetShortMonth(uint8_t(m))[0] == 0);
    EXPECT(d.GetLongMonth(uint8_t(m))[0] == 0);
    // A date with such a month: its months add nothing, its year 3001 one year of minutes.
    HBDate x;
    x.month = uint8_t(m);
    x.day = 1;
    x.year = 3001;
    EXPECT(d.HBDateToLong(&x) == 365 * 1440);
  }
}
