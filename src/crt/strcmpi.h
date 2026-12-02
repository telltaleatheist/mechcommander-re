#pragma once
// The C runtime's _strcmpi (MCX.EXE 0x00778520) in the "C" locale: compared as lower case, the difference of the
// first pair that differs.
inline int crt_strcmpi(const char* a, const char* b) {
  for (;; ++a, ++b) {
    const int x = static_cast<unsigned char>(*a), y = static_cast<unsigned char>(*b);
    const int lx = x >= 'A' && x <= 'Z' ? x + 0x20 : x, ly = y >= 'A' && y <= 'Z' ? y + 0x20 : y;
    if (lx != ly || !lx) return lx - ly;
  }
}

// The C runtime's tolower (MCX.EXE 0x00760519) in the "C" locale: 'A'..'Z' lowered, anything else (negative too)
// as it is.
inline int crt_tolower(int c) { return c >= 'A' && c <= 'Z' ? c + 0x20 : c; }
