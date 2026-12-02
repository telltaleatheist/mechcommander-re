// lib\routines: clearing and filling memory (docs/heaps.md, Routines).
#include "Lib/Routines.h"

#include <cstring>

// MCX.EXE 2.99.7.2601 @ 0x0064d9e0 ?memclear@@YAXPAXH@Z (memclear)
// Zeros, a byte at a time up to a 4-byte boundary, then dwords, then bytes. The original has an MMX path beside
// this one, taken when Processor is 2, with the same result; the port takes the plain path (FIX (A),
// docs/platform.md). FIX (bug): a negative length writes nothing; the original writes on until it faults.
void memclear(void* dest, int length) {
  if (length > 0) std::memset(dest, 0, size_t(length));
}

// MCX.EXE 2.99.7.2601 @ 0x0064da60 ?memfill@@YAXPAXH@Z (memfill)
// 0xff bytes, the same steps as memclear, its MMX path taking 8 bytes of 0xff at a time (nothing calls it). The
// port takes the plain path (FIX (A)). FIX (bug): a negative length, as memclear.
void memfill(void* dest, int length) {
  if (length > 0) std::memset(dest, 0xff, size_t(length));
}
