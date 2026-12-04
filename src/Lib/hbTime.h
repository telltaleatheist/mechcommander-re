#pragma once
// The campaign calendar (the original's L:\mcx\Lib\hbTime.cpp): a date and time from the year 3000 on, and minutes
// counted from then. Nothing in the game calls it; every function is ported for preservation, never called.
// docs/calendar.md.
#include <cstdint>

// 6 bytes, as the original's; passed by value in two stack dwords.
class HBDate {
 public:
  uint8_t minute = 0;   // +0x00
  uint8_t hour = 0;     // +0x01 0 to 23
  uint8_t day = 0;      // +0x02 LongToHBDate counts it from 0, HBDateToLong from 1 (docs/calendar.md)
  uint8_t month = 0;    // +0x03 0 to 11
  int16_t year = 3000;  // +0x04

  // MCX.EXE 2.99.7.2601 @ 0x006b46e0 ??0HBDate@@QAE@XZ (HBDate::HBDate): never called; preserved
  HBDate();
  HBDate(const HBDate&) = default;  // the 6 bytes copied, as the original passes a date by value

  // MCX.EXE 2.99.7.2601 @ 0x006b4700 ?LongToHBDate@HBDate@@QAE?AV1@J@Z (HBDate::LongToHBDate): never called;
  // preserved
  HBDate LongToHBDate(int32_t minutes);
  // MCX.EXE 2.99.7.2601 @ 0x006b4850 ?HBDateToLong@HBDate@@QAEJPAV1@@Z (HBDate::HBDateToLong): never called;
  // preserved
  int32_t HBDateToLong(HBDate* date);
  // MCX.EXE 2.99.7.2601 @ 0x006b4900 ?IsLeapYear@HBDate@@QAEHF@Z (HBDate::IsLeapYear): never called; preserved
  int32_t IsLeapYear(int16_t year);
  // MCX.EXE 2.99.7.2601 @ 0x006b4950 ?MonthLength@HBDate@@QAEEEF@Z (HBDate::MonthLength): never called; preserved
  uint8_t MonthLength(uint8_t month, int16_t year);
  // MCX.EXE 2.99.7.2601 @ 0x006b49b0 ?GetHour@HBDate@@QAEEH@Z (HBDate::GetHour): never called; preserved
  uint8_t GetHour(int32_t military);
  // MCX.EXE 2.99.7.2601 @ 0x006b49e0 ?GetShortMonth@HBDate@@QAEPADE@Z (HBDate::GetShortMonth): never called;
  // preserved
  const char* GetShortMonth(uint8_t month);
  // MCX.EXE 2.99.7.2601 @ 0x006b4a00 ?GetLongMonth@HBDate@@QAEPADE@Z (HBDate::GetLongMonth): never called; preserved
  const char* GetLongMonth(uint8_t month);

  // MCX.EXE 2.99.7.2601 @ 0x006b4a20 ??4HBDate@@QAEXV0@@Z (HBDate::operator=): never called; preserved
  void operator=(HBDate date);
  // MCX.EXE 2.99.7.2601 @ 0x006b4a50 ??4HBDate@@QAEXJ@Z (HBDate::operator=): never called; preserved
  void operator=(int32_t minutes);
  // MCX.EXE 2.99.7.2601 @ 0x006b4a90 ??YHBDate@@QAEXV0@@Z (HBDate::operator+=): never called; preserved
  void operator+=(HBDate date);
  // MCX.EXE 2.99.7.2601 @ 0x006b4ae0 ??YHBDate@@QAEXJ@Z (HBDate::operator+=): never called; preserved
  void operator+=(int32_t minutes);
  // MCX.EXE 2.99.7.2601 @ 0x006b4b20 ??ZHBDate@@QAEXV0@@Z (HBDate::operator-=): never called; preserved
  void operator-=(HBDate date);
  // MCX.EXE 2.99.7.2601 @ 0x006b4b80 ??ZHBDate@@QAEXJ@Z (HBDate::operator-=): never called; preserved
  void operator-=(int32_t minutes);
};
