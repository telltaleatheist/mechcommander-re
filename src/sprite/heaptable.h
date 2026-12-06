#pragma once
// FIX (A): docs/fixes.md (HeapTable<Shape>).
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "Lib/Heap.h"

uint32_t heapBlockOf(const class PacketFile* file);
uint32_t heapBlockOf(const class Shape* shape);

template <class T>
struct HeapTable {
  uint32_t* words = nullptr;
  T** ptrs = nullptr;
  int32_t count = 0;

  bool make(UserHeap* heap, uint32_t bytes) {
    words = static_cast<uint32_t*>(heap->malloc(bytes));
    if (words == nullptr) return false;
    count = int32_t(bytes / 4);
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
  void forget() {
    std::free(ptrs);
    ptrs = nullptr;
    count = 0;
  }
};

// FIX (A): docs/fixes.md (Shape).
class Shape;
template <>
Shape* HeapTable<Shape>::operator[](int32_t i) const;
