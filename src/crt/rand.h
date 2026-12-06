#pragma once
// _rand (MCX.EXE 0x00760417), _srand (MCX.EXE 0x0076040d).
#include <cstdint>

namespace crt {
inline uint32_t& randSeed() {
  static uint32_t seed = 1;
  return seed;
}
}  // namespace crt

inline void crt_srand(uint32_t seed) { crt::randSeed() = seed; }
inline int crt_rand() {
  uint32_t& s = crt::randSeed();
  s = s * 214013u + 2531011u;
  return int((s >> 16) & 0x7fff);
}
