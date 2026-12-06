#pragma once
// FIX (A): docs/fixes.md (crt_clock).
#include <cstdint>

#include "gui/display.h"

inline uint32_t& crtClockStart() {
  static uint32_t start = display.tickCount();
  return start;
}
inline int32_t crt_clock() { return int32_t(display.tickCount() - crtClockStart()); }
