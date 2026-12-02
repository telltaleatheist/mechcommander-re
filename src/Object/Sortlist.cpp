// object\sortlist: a list sorted by value (docs/heaps.md, Sorting).
#include "Object/Sortlist.h"

#include <cstring>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "crt/qsort.h"

// MCX.EXE 2.99.7.2601 @ 0x006b4d90 ?init@SortList@@QAEJJ@Z (SortList::init)
int32_t SortList::init(int32_t size) {
  maxSize = size;
  list = static_cast<SortListNode*>(objectCache->malloc(uint32_t(size) << 3));
  if (list == nullptr) Fatal(0, " Unable to init sortList ");
  return list == nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006b4dd0 ?clear@SortList@@QAEXH@Z (SortList::clear)
// Ids 0 up; every value the float with bits 0x7f7fc99e (about 3.4e38), or 0xff7fc99e (about -3.4e38) with setToMin.
void SortList::clear(int32_t setToMin) {
  for (int32_t i = 0; i < maxSize; i++) list[i].id = i;
  uint32_t bits = setToMin == 0 ? 0x7f7fc99eu : 0xff7fc99eu;
  for (int32_t i = 0; i < maxSize; i++) std::memcpy(&list[i].value, &bits, 4);
}

// MCX.EXE 2.99.7.2601 @ 0x006b4e20 ?descendingCompare@@YAHPBX0@Z (descendingCompare)
// The second test is the x87's "less" flag, which a NaN also sets: a NaN against anything is 1 (docs/heaps.md).
int descendingCompare(const void* a, const void* b) {
  float x = *static_cast<const float*>(a), y = *static_cast<const float*>(b);
  if (x > y) return -1;
  if (!(x >= y)) return 1;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006b4e60 ?ascendingCompare@@YAHPBX0@Z (ascendingCompare)
// A NaN against anything is -1, as descendingCompare's 1.
int ascendingCompare(const void* a, const void* b) {
  float x = *static_cast<const float*>(a), y = *static_cast<const float*>(b);
  if (x > y) return 1;
  if (!(x >= y)) return -1;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006b4ea0 ?sort@SortList@@QAEXH@Z (SortList::sort)
// By the C library's qsort, so equal values keep the order it leaves them in, as the original's.
void SortList::sort(int32_t descendingOrder) {
  crt_qsort(list, size_t(maxSize), sizeof(SortListNode), descendingOrder != 0 ? descendingCompare : ascendingCompare);
}

// MCX.EXE 2.99.7.2601 @ 0x006b4ee0 ?destroy@SortList@@QAEXXZ (SortList::destroy)
// Freed to systemHeap though init took it from objectCache: systemHeap's free turns away a pointer outside it, so
// the list is never given back (docs/heaps.md).
void SortList::destroy() {
  systemHeap->free(list);
  list = nullptr;
}
