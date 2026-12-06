#pragma once
// _strcmpi (MCX.EXE 0x00778520).
inline int crt_strcmpi(const char* a, const char* b) {
  for (;; ++a, ++b) {
    const int x = static_cast<unsigned char>(*a), y = static_cast<unsigned char>(*b);
    const int lx = x >= 'A' && x <= 'Z' ? x + 0x20 : x, ly = y >= 'A' && y <= 'Z' ? y + 0x20 : y;
    if (lx != ly || !lx) return lx - ly;
  }
}

// tolower (MCX.EXE 0x00760519).
inline int crt_tolower(int c) { return c >= 'A' && c <= 'Z' ? c + 0x20 : c; }
