#pragma once
// The C runtime's acos with the game's own _matherr (docs/discoveries.md, "Sounds straight behind you"): what the
// original's acos gives for every input, out-of-range ones included. The platform's acos gives NaN past 1 and -1;
// the original's gives 0 or 3.14159265359, which a dot product of two unit vectors a hair past -1 reaches.
#include <cmath>
#include <cstdint>
#include <cstring>

// MCX.EXE 2.99.7.2601 @ 0x0075a9a0 __matherr (main.cpp): the game's math error handler. For acos's domain error
// (its argument past 1 or -1, or NaN): 0 at 1 and above, 3.14159265359 (pi to the twelve places its source has,
// 0x400921fb54442eea) at -1 and below; 1, the value taken. Every other error: 0, the runtime's own answer kept (only
// acos's reaches it here). Its x87 compares count NaN as below both, so NaN gives 3.14159265359.
inline int32_t game_matherr_acos(double arg, double* retval) {
  if (arg >= 1.0) *retval = 0.0;
  if (!(arg > -1.0)) {
    const uint64_t u = 0x400921fb54442eeaull;
    std::memcpy(retval, &u, 8);
  }
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x007611e0 _acos (the runtime's x87 acos): inside -1..1, atan2 of sqrt((1+x)(1-x)) and x,
// each step at double precision as the x87 runs at 53 bits; exactly 1 or -1, 0 or pi; past them (infinities and NaN
// too), a domain error the game's _matherr answers.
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
