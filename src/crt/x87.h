#pragma once
// docs/abl.md, "The interpreter".
#include <cmath>
#include <cstdint>
#include <cstring>

inline float x87Result(float result, float a, float b) {
  if (!std::isnan(result)) return result;
  uint32_t ua, ub, r;
  std::memcpy(&ua, &a, 4);
  std::memcpy(&ub, &b, 4);
  bool na = std::isnan(a), nb = std::isnan(b);
  if (na && nb) {
    uint32_t ma = ua & 0x7fffffu, mb = ub & 0x7fffffu;
    r = (ma > mb || (ma == mb && ua < ub) ? ua : ub) | 0x400000u;
  } else if (na) {
    r = ua | 0x400000u;
  } else if (nb) {
    r = ub | 0x400000u;
  } else {
    r = 0xffc00000u;
  }
  float f;
  std::memcpy(&f, &r, 4);
  return f;
}
