#pragma once
// A table of pointers the original keeps in one of its heaps, 4 bytes an entry. FIX (A): the heap's table holds
// each object's block (its 32-bit address, 4 bytes as the original's pointer), and the port's pointers sit beside
// it, so the heap fills and matches as the original's did (docs/heaps.md, "Objects in a heap").
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "Lib/Heap.h"

uint32_t heapBlockOf(const class PacketFile* file);  // its block in systemHeap
uint32_t heapBlockOf(const class Shape* shape);      // its block in the sprite manager's data heap

template <class T>
struct HeapTable {
  uint32_t* words = nullptr;  // the table in its heap
  T** ptrs = nullptr;         // the port's
  int32_t count = 0;

  // A table of `bytes` from `heap` (nullptr: the heap's malloc failed). Not cleared, as the heap's malloc.
  bool make(UserHeap* heap, uint32_t bytes) {
    words = static_cast<uint32_t*>(heap->malloc(bytes));
    if (words == nullptr) return false;
    count = int32_t(bytes / 4);
    // The port's entries cover the heap's whole block (its size in the 8-byte header): an entry written past the
    // table's end but inside its block's slack is the original's quirk, kept in our memory.
    uint32_t blockSize;
    std::memcpy(&blockSize, reinterpret_cast<uint8_t*>(words) - 8, 4);
    ptrs = static_cast<T**>(std::calloc(((blockSize & ~1u) - 8) / 4 + 1, sizeof(T*)));
    return true;
  }
  void set(int32_t i, T* p) {
    ptrs[i] = p;
    words[i] = heapBlockOf(p);
  }
  T* operator[](int32_t i) const { return ptrs[i]; }
  // The port's side let go (the heap's table freed, or left, by the caller).
  void forget() {
    std::free(ptrs);
    ptrs = nullptr;
    count = 0;
  }
};

// FIX (A): a table of frames reads each entry through its block (SpriteManager::shapeAt): the Shape living in that
// block now, as the original's pointer reads it, or nullptr when none does (an entry left naming a frame let go,
// docs/appearance.md, "Tables naming a frame let go"). Defined in sprtmgr.cpp.
class Shape;
template <>
Shape* HeapTable<Shape>::operator[](int32_t i) const;
