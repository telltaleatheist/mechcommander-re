#pragma once
#include <cstdio>

// The C runtime's _assert (MCX.EXE 0x00761671): the original shows the failed test in a Windows message box
// (abort, retry, ignore). FIX (A): the port writes the same line to stderr and carries on, as "ignore".
inline void crt_assert(const char* expr, const char* file, int line) {
  std::fprintf(stderr, "Assertion failed: %s, file %s, line %d\n", expr, file, line);
}
