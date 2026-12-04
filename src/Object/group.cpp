// object\group: a group of movers (the original's L:\mcx\Object\group.cpp; only its memory so far). docs/teams.md.
#include "Object/group.h"

#include "Lib/Heap.h"

MoverGroupHooks groupHooks;

void* MoverGroup::operator new(size_t size) noexcept {
  return systemHeap != nullptr ? heapObjectNew(systemHeap, size, 0x44) : nullptr;  // FIX (A): no heap, none
}

void MoverGroup::operator delete(void* p) noexcept {
  if (p != nullptr) heapObjectDelete(systemHeap, p);
}
