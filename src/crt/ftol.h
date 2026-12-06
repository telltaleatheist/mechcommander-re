#pragma once
// _ftol (MCX.EXE 0x00760258).
#include <cmath>
#include <cstdint>

inline int32_t crt_ftol(double v) {
  if (!(v > -9223372036854775808.0 && v < 9223372036854775808.0)) return 0;
  return int32_t(uint32_t(uint64_t(int64_t(v))));
}
