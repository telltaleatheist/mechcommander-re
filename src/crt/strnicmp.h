#pragma once
// The C runtime's _strnicmp (MCX.EXE 0x00778650) in the "C" locale: compared as lower case, the difference of the
// first pair that differs.
#include <cstddef>

inline int crt_strnicmp(const char* a, const char* b, size_t n) {
  for (size_t i = 0; i < n; i++) {
    const int x = static_cast<unsigned char>(a[i]), y = static_cast<unsigned char>(b[i]);
    const int lx = x >= 'A' && x <= 'Z' ? x + 0x20 : x, ly = y >= 'A' && y <= 'Z' ? y + 0x20 : y;
    if (lx != ly) return lx - ly;
    if (!lx) return 0;
  }
  return 0;
}
