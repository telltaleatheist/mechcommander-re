#pragma once
// The C runtime's rand and srand (MCX.EXE 0x00760417 _rand, 0x0076040d _srand): one seed for the whole game, the
// same numbers on every system (the platform's rand differs).
#include <cstdint>

namespace crt {
inline uint32_t& randSeed() {
  static uint32_t seed = 1;  // the runtime's holdrand before any srand
  return seed;
}
}  // namespace crt

inline void crt_srand(uint32_t seed) { crt::randSeed() = seed; }
inline int crt_rand() {
  uint32_t& s = crt::randSeed();
  s = s * 214013u + 2531011u;
  return int((s >> 16) & 0x7fff);
}
