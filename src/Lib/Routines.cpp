#include "Lib/Routines.h"

#include <cstring>

// MCX.EXE 2.99.7.2601 @ 0x0064d9e0 ?memclear@@YAXPAXH@Z (memclear)
// FIX (A): docs/fixes.md (memclear).
// FIX (bug): docs/fixes.md (memclear).
void memclear(void* dest, int length) {
  if (length > 0) std::memset(dest, 0, size_t(length));
}

// MCX.EXE 2.99.7.2601 @ 0x0064da60 ?memfill@@YAXPAXH@Z (memfill)
// FIX (A): docs/fixes.md (memfill).
void memfill(void* dest, int length) {
  if (length > 0) std::memset(dest, 0xff, size_t(length));
}
