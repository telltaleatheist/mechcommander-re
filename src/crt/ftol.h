#pragma once
// The C runtime's _ftol (MCX.EXE 0x00760258), which the compiler calls for every float-to-int cast: truncated to a
// 64-bit integer (fistp qword) and the low 32 bits kept. So a value past 32 bits wraps (-3e9 gives 1294967296) and
// one past 64 bits or NaN gives 0 (the x87's 0x8000000000000000). docs/discoveries.md.
#include <cmath>
#include <cstdint>

inline int32_t crt_ftol(double v) {
  if (!(v > -9223372036854775808.0 && v < 9223372036854775808.0)) return 0;
  return int32_t(uint32_t(uint64_t(int64_t(v))));
}
