"""The campaign calendar, HBDate (Lib\\hbTime.cpp, docs/calendar.md), against the original x86.

    .venv/bin/python tests/differential/test_hbdate.py [calls] [seed]

Every function (nothing in the game calls them) on random dates and minute counts: the minutes near the ends of
years, leap years and months (the last day of a leap year, which LongToHBDate takes too far), negative ones and
ones up to 2^31; dates with fields in range and out of it (any minute, hour and day byte), years around 3000 and
anywhere in 16 bits (before 3000, past 3100 and 3400, negative), their months 0 to 11; the short arguments with
random high bits on the stack. After each call: its result (a date's 6 bytes, a number, or a month's name and the
rest of its table), and the date it was called on, all 6 bytes.

Left out: a month past 11, guarded in the port (FIX (A), checked by calendar_month_guards in mcgtests): MonthLength
reads past its table into its stack frame, and the names past their tables.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import Original, finish, load_probe  # noqa: E402

CTOR, LONG_TO_DATE, DATE_TO_LONG, IS_LEAP, MONTH_LENGTH = 0x006b46e0, 0x006b4700, 0x006b4850, 0x006b4900, 0x006b4950
GET_HOUR, SHORT_MONTH, LONG_MONTH = 0x006b49b0, 0x006b49e0, 0x006b4a00
ASSIGN_DATE, ASSIGN_LONG, ADD_DATE, ADD_LONG, SUB_DATE, SUB_LONG = (0x006b4a20, 0x006b4a50, 0x006b4a90, 0x006b4ae0,
                                                                    0x006b4b20, 0x006b4b80)
YEAR = 365 * 1440
LEAP = 366 * 1440
NAMES = ['HBDate', 'LongToHBDate', 'HBDateToLong', 'IsLeapYear', 'MonthLength', 'GetHour', 'GetShortMonth',
         'GetLongMonth', 'operator=(HBDate)', 'operator=(long)', 'operator+=(HBDate)', 'operator+=(long)',
         'operator-=(HBDate)', 'operator-=(long)']


def u(v):
    return v & 0xffffffff


def leap(y):
    return y % 4 == 0 and not (y % 100 == 0 and y % 1000 != 0)


STARTS = [0]  # the minutes from 3000 to the start of each year from 3000 to 3410
for _y in range(3000, 3410):
    STARTS.append(STARTS[-1] + (LEAP if leap(_y) else YEAR))


def start(y):
    return STARTS[y - 3000]


LEAP_YEARS = [y for y in range(3000, 3410) if leap(y)]


def minutes(r):
    k = r.random()
    if k < 0.3:
        return r.randrange(0, 2 * LEAP)
    if k < 0.4:  # the last day of a leap year (taken a year too far)
        return start(r.choice(LEAP_YEARS)) + YEAR + r.randrange(1440)
    if k < 0.55:  # near a year's or a month's end: the whole years from 3000 on, a few days either side
        return start(r.randrange(3000, 3410)) + r.choice([YEAR, LEAP, 31 * 1440, 59 * 1440, 60 * 1440, 0]) + \
            r.randrange(-3000, 3000)
    if k < 0.7:
        return r.randrange(-100000, 0)
    if k < 0.97:
        return r.randrange(0, 60 * YEAR)
    return r.randrange(-(1 << 31), 1 << 31)


def year(r):
    k = r.random()
    if k < 0.6:
        return r.randrange(2990, 3110)
    if k < 0.8:
        return r.choice([3000, 3100, 3200, 3400, 4000, 2999, 2000, 1000, 0, -4, -100, -1000, 32767, -32768])
    if k < 0.97:
        return r.randrange(-3000, 6000)
    return r.randrange(-32768, 32768)


def date(r):
    """6 bytes: minute, hour, day, month (0 to 11), year."""
    if r.random() < 0.7:
        m, h, d = r.randrange(60), r.randrange(24), r.randrange(32)
    else:
        m, h, d = r.randrange(256), r.randrange(256), r.randrange(256)
    return bytes([m, h, d, r.randrange(12)]) + struct.pack('<h', year(r))


def main():
    calls = int(sys.argv[1]) if len(sys.argv) > 1 else 20000
    r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 82)
    p = load_probe()
    p.probe_hb_call.argtypes = [ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32, ctypes.c_int32, ctypes.c_char_p,
                                ctypes.c_char_p]
    p.probe_hb_call.restype = ctypes.c_int32
    o = Original()
    this, other, ret = o.alloc(8), o.alloc(8), o.alloc(8)
    seen = [0] * len(NAMES)
    leap_end = 0
    for n in range(calls):
        op = r.randrange(len(NAMES))
        d, e = date(r), date(r)
        a = b = 0
        junk = r.randrange(1 << 16) << 16  # what the stack held above a short argument
        junk8 = r.randrange(1 << 24) << 8  # and above a byte
        if op in (1, 9, 11, 13):
            a = minutes(r)
        elif op == 3:
            a = year(r)
        elif op == 4:
            a, b = r.randrange(12), year(r)
        elif op == 5:
            a = r.choice([0, 1, r.randrange(-5, 5), r.randrange(-(1 << 31), 1 << 31)])
        elif op in (6, 7):
            a = r.randrange(12)
        o.write(this, d + b'\xcc\xcc')
        o.write(other, e + b'\xcc\xcc')
        o.write(ret, bytes(8))
        by_value = (u(struct.unpack('<I', e[:4])[0]), u(struct.unpack('<H', e[4:])[0] | junk))
        want_out = None
        if op == 0:
            o.call(CTOR, ecx=this)
            want = 0
        elif op == 1:
            got_ret = o.call(LONG_TO_DATE, ecx=this, stack_args=(ret, u(a)))
            if got_ret != ret:
                finish(False, f'FAIL: call {n}: LongToHBDate({a}) returned {got_ret:#x}, not its result\'s place')
            want, want_out = 0, o.read(ret, 6)
            y = 3000 + next((k for k in range(0, 410) if start(3001 + k) > a), 410) if 0 <= a < start(3410) else 0
            leap_end += bool(y) and leap(y) and a - start(y) >= YEAR
        elif op == 2:
            want = struct.unpack('<i', struct.pack('<I', o.call(DATE_TO_LONG, ecx=this, stack_args=(other,))))[0]
        elif op == 3:
            want = o.call(IS_LEAP, ecx=this, stack_args=(u((a & 0xffff) | junk),))
        elif op == 4:
            want = o.call(MONTH_LENGTH, ecx=this, stack_args=(u(a | junk8), u((b & 0xffff) | junk))) & 0xff
        elif op == 5:
            want = o.call(GET_HOUR, ecx=this, stack_args=(u(a),)) & 0xff
        elif op in (6, 7):
            at = o.call(SHORT_MONTH if op == 6 else LONG_MONTH, ecx=this, stack_args=(u(a | junk8),))
            s = o.read(at, 128)
            want, want_out = 0, s[:s.index(0)][:127]
        elif op in (8, 10, 12):
            o.call((ASSIGN_DATE, ADD_DATE, SUB_DATE)[(op - 8) // 2], ecx=this, stack_args=by_value)
            want = 0
        else:
            o.call((ASSIGN_LONG, ADD_LONG, SUB_LONG)[(op - 9) // 2], ecx=this, stack_args=(u(a),))
            want = 0
        port_date = ctypes.create_string_buffer(d, 6)
        out = ctypes.create_string_buffer(128)
        got = p.probe_hb_call(op, port_date, a, b, e, out)
        what = f'call {n}: {NAMES[op]} on {d.hex()} (a {a}, b {b}, other {e.hex()})'
        if got != want:
            finish(False, f'FAIL: {what}: port {got}, original {want}')
        if port_date.raw[:6] != o.read(this, 6):
            finish(False, f'FAIL: {what}: the date after: port {port_date.raw[:6].hex()}, '
                          f'original {o.read(this, 6).hex()}')
        if want_out is not None:
            got_out = out.raw[:6] if op == 1 else out.value
            if got_out != want_out:
                finish(False, f'FAIL: {what}: the result: port {got_out!r}, original {want_out!r}')
        seen[op] += 1
    counts = ', '.join(f'{NAMES[k]} {seen[k]}' for k in range(len(NAMES)))
    finish(True, f'OK: HBDate, {calls} calls ({counts}; {leap_end} counts in the last day of a leap year), against the '
                 f'original')


if __name__ == '__main__':
    main()
