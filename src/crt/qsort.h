#pragma once
// qsort (docs/heaps.md, Sorting).
#include <cstddef>

using CrtCompare = int (*)(const void*, const void*);

// MCX.EXE 2.99.7.2601 @ 0x00761a7b _qsort (qsort)
void crt_qsort(void* base, size_t num, size_t width, CrtCompare comp);
