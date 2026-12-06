#pragma once
// _acos (docs/discoveries.md, "Sounds straight behind you").
#include <cmath>
#include <cstdint>
#include <cstring>

// MCX.EXE 2.99.7.2601 @ 0x0075a9a0 __matherr (main.cpp).
inline int32_t game_matherr_acos(double arg, double* retval) {
  if (arg >= 1.0) *retval = 0.0;
  if (!(arg > -1.0)) {
    const uint64_t u = 0x400921fb54442eeaull;
    std::memcpy(retval, &u, 8);
  }
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x007611e0 _acos.
inline double crt_acos(double x) {
  const double a = std::fabs(x);
  if (a < 1.0) {
    const double s = std::sqrt((1.0 + x) * (1.0 - x));
    return std::atan2(s, x);
  }
  if (a == 1.0) return x < 0.0 ? 3.141592653589793 : 0.0;
  double r = std::nan("");
  game_matherr_acos(x, &r);
  return r;
}
