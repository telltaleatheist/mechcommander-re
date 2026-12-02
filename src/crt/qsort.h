#pragma once
// The C library's qsort as Visual C++ 6 shipped it (libc.lib qsort.obj, linked into MCX.EXE). Equal items end up in
// the order its steps leave them, so the game's sorts give the original's order on ties (docs/heaps.md, Sorting).
#include <cstddef>

using CrtCompare = int (*)(const void*, const void*);

// MCX.EXE 2.99.7.2601 @ 0x00761a7b _qsort (qsort)
void crt_qsort(void* base, size_t num, size_t width, CrtCompare comp);
