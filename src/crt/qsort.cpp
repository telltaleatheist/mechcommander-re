// The C library's qsort, step for step as the exe's copy (docs/heaps.md, Sorting).
#include "crt/qsort.h"

#include <cstdint>

namespace {

// 0x00761c1d: byte by byte, nothing when the two are the same.
void swapItems(uint8_t* a, uint8_t* b, size_t width) {
  if (a == b) return;
  while (width--) {
    uint8_t t = *a;
    *a++ = *b;
    *b++ = t;
  }
}

// 0x00761bcf: for 8 items or fewer, the largest swapped to the end, again and again; of equal largest, the first.
void shortsort(uint8_t* lo, uint8_t* hi, size_t width, CrtCompare comp) {
  while (hi > lo) {
    uint8_t* max = lo;
    for (uint8_t* p = lo + width; p <= hi; p += width)
      if (comp(p, max) > 0) max = p;
    swapItems(max, hi, width);
    hi -= width;
  }
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00761a7b _qsort (qsort)
// Quicksort on the middle item, swapped to the front; the smaller side next and the larger kept on a stack of 30;
// 8 items or fewer by shortsort.
void crt_qsort(void* base, size_t num, size_t width, CrtCompare comp) {
  if (num < 2 || width == 0) return;
  uint8_t* lostk[30];
  uint8_t* histk[30];
  int stkptr = 0;
  uint8_t* lo = static_cast<uint8_t*>(base);
  uint8_t* hi = lo + width * (num - 1);
  for (;;) {
    size_t size = size_t(hi - lo) / width + 1;
    if (size <= 8) {
      shortsort(lo, hi, width, comp);
    } else {
      uint8_t* mid = lo + (size / 2) * width;
      swapItems(mid, lo, width);
      uint8_t* loguy = lo;
      uint8_t* higuy = hi + width;
      for (;;) {
        do {
          loguy += width;
        } while (loguy <= hi && comp(loguy, lo) <= 0);
        do {
          higuy -= width;
        } while (higuy > lo && comp(higuy, lo) >= 0);
        if (higuy < loguy) break;
        swapItems(loguy, higuy, width);
      }
      swapItems(lo, higuy, width);
      // Signed, as the original compares them (a jl).
      if (int32_t(higuy - 1 - lo) >= int32_t(hi - loguy)) {
        if (lo + width < higuy) {
          lostk[stkptr] = lo;
          histk[stkptr] = higuy - width;
          ++stkptr;
        }
        if (loguy < hi) {
          lo = loguy;
          continue;
        }
      } else {
        if (loguy < hi) {
          lostk[stkptr] = loguy;
          histk[stkptr] = hi;
          ++stkptr;
        }
        if (lo + width < higuy) {
          hi = higuy - width;
          continue;
        }
      }
    }
    if (--stkptr < 0) return;
    lo = lostk[stkptr];
    hi = histk[stkptr];
  }
}
