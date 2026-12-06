#pragma once
#include <cstdio>

// _assert (MCX.EXE 0x00761671).
// FIX (A): docs/fixes.md (crt_assert).
inline void crt_assert(const char* expr, const char* file, int line) {
  std::fprintf(stderr, "Assertion failed: %s, file %s, line %d\n", expr, file, line);
}
