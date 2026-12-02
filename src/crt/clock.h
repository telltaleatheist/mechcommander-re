#pragma once
// VC6's clock(): milliseconds since the program started (CLOCKS_PER_SEC 1000), from the display layer's
// GetTickCount (FIX (A): GetSystemTimeAsFileTime's in the original), so a test's clock moves it too.
#include <cstdint>

#include "gui/display.h"

inline uint32_t& crtClockStart() {
  static uint32_t start = display.tickCount();
  return start;
}
inline int32_t crt_clock() { return int32_t(display.tickCount() - crtClockStart()); }
