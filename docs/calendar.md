# The campaign calendar (`hbTime.cpp`, `src/Lib/hbTime.*`)

`HBDate` ("HB" as in the script commands' `hb`, for Honor Bound, the game's working title: `discoveries.md`) is a date
and time in the game's own century: a minute, hour, day, month and year, and a count of minutes from the start of the
year 3000. Nothing in MCX.EXE calls any of it (no call, no vtable, no pointer to it), so whatever dates the game shows don't
come from here. It is ported for preservation, every function with its address line, compiled and never called.

## The date

6 bytes, as the original's (a date passed by value takes two stack dwords):

| Offset | Field | Range |
|---|---|---|
| +0x00 | minute | 0 to 59 |
| +0x01 | hour | 0 to 23 |
| +0x02 | day | from 0 (`LongToHBDate`) or from 1 (`HBDateToLong`): see below |
| +0x03 | month | 0 (January) to 11 |
| +0x04 | year | a 16-bit number |

The constructor makes 0:00 on day 0 of January 3000.

## The functions

- **`IsLeapYear(year)`**: every fourth year, but not a hundredth one unless it is a thousandth. So 3000 is a leap
  year, and 3100 to 3900 are not (the Gregorian rule's exception is every four hundredth year: 3200 and 3600 would be).
  Negative years are taken as C's remainder takes them (-4 is a leap year).
- **`MonthLength(month, year)`**: 31, 28 (29 in a leap year), 31, 30, 31, 30, 31, 31, 30, 31, 30, 31.
- **`LongToHBDate(minutes)`**: whole years are taken off from 3000 on, then months, then days, hours and the
  minutes left. The day comes out counted from 0.
- **`HBDateToLong(date)`**: the minutes, hours and days (counted from 1), the months before it, then a year's
  minutes for each year from 3001 up to the date's. A year of 3000 or before adds no years.
- **`GetHour(military)`**: the hour, or the hour modulo 12 when not military (so 12 and 0 both give 0).
- **`GetShortMonth(month)`** and **`GetLongMonth(month)`**: a pointer into one string of the twelve names, 3
  characters each ("JanFeb...") or padded to 9 ("January  February ..."); the caller takes its 3 or 9 characters.
- **`operator=`** a date (copied) or minutes (`LongToHBDate`); **`operator+=`** a date or minutes (both turned into
  minutes, added, and turned back); **`operator-=`** a date (the difference, 0 at least) or minutes (below).

## Quirks (kept)

- **The day counts from 0 one way and from 1 the other.** `LongToHBDate` gives the first of the month as day 0;
  `HBDateToLong` takes day 1 as the first (it subtracts a day). So a date turned into minutes and back is a day
  earlier.
- **Months add their own length.** `HBDateToLong` adds, for a date in month m, m times the length of month m, not
  the lengths of the months before it: a date in March adds 2 times 31 days, where January and February make 59.
- **The last day of a leap year goes too far.** `LongToHBDate` takes a year off while the minutes are a year or more
  (365 days), and then takes a leap year's 366 days off a leap year. A count in a leap year's last day (from 365 to
  366 days in) goes negative: the date comes out as 0:00 on day 0 of January of the next year, its minute the low
  byte of the negative count.
- **Subtracting minutes resets the date.** `operator-=(minutes)`, when the minutes can be taken off (the date's
  count less them isn't negative), sets the date to `LongToHBDate(0)`, the start of 3000, instead of to the
  difference. When they can't, the date is left as it was. A candidate bug (its intent looks like the difference),
  but nothing calls it.
- The sums are 32-bit and wrap, the year 16-bit (a count past 2^31 minutes is negative and gives no years).

## Guarded (FIX (A))

- **A month past 11.** `MonthLength` reads its 12 lengths from a table on its stack: past 11 the original reads
  its own stack frame (the saved registers, the return address), which the port's can't match. The port gives 0.
  `HBDateToLong` with such a month then adds no months. `GetShortMonth` and `GetLongMonth` past 11 point past their
  strings, into the exe's other data; the port gives an empty string. Only a date set by hand can have such a month
  (`LongToHBDate` never makes one).

## The calendar's functions and fields (`src/Lib/hbTime.*`, MC1-141)

Struct fields (the offset and what the header says the field holds):

### HBDate (`hbTime.h`)

| Field | Offset | Meaning |
|---|---|---|
| `hour` | +0x01 | 0 to 23 |
| `day` | +0x02 | LongToHBDate counts it from 0, HBDateToLong from 1 (docs/calendar.md) |
| `month` | +0x03 | 0 to 11 |

## Tests

- **`diff_hbdate`** (`tests/differential/test_hbdate.py`, about 15 seconds; seed 82, 20000 calls by default): every
  function on both sides with random dates (fields in range and any byte, years around 3000 and anywhere in 16 bits)
  and minute counts (near the ends of years and months, a leap year's last day, negative, up to 2^31), the short and
  byte arguments with random bits above them on the stack. After each call its result (a date, a number, or a name
  and the rest of its table) and the date it was called on, all 6 bytes. Seeds 1 to 3 by hand too.
  - **Left out:** a month past 11 (above).
- **`calendar_month_guards`** (`tests/test_calendar_bounds.cpp`, in `mcgtests`, run under the address sanitizer too):
  every month from 12 to 255 through `MonthLength`, the two names and `HBDateToLong`; and the in-range answers the
  original gives (3000 a leap year, 3100 not, the rest of the names' table).
