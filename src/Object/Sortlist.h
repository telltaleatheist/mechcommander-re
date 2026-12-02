#pragma once
// object\sortlist: a list of (value, id) pairs sorted by value (the original's L:\mcx\Object\Sortlist.cpp).
// docs/heaps.md, Sorting.
#include <cstdint>

struct SortListNode {
  float value;  // +0x0
  int32_t id;   // +0x4
};

class SortList {
 public:
  SortListNode* list = nullptr;  // +0x0 from objectCache
  int32_t maxSize = 0;           // +0x4

  int32_t init(int32_t size);
  void clear(int32_t setToMin);
  void sort(int32_t descendingOrder);
  void destroy();
};

int descendingCompare(const void* a, const void* b);
int ascendingCompare(const void* a, const void* b);
