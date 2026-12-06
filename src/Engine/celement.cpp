#include "Engine/celement.h"

#include <cmath>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "crt/ftol.h"

PANE* globalPane = nullptr;
WINDOW* globalWindow = nullptr;
int32_t numElements = 0;
int32_t MaxObjectsDrawn = 0;

HeapManager* ElementPool::poolHeap = nullptr;
int32_t ElementPool::size = 0;
int32_t ElementPool::dataEdge = 0;
int32_t ElementPool::elementCount = 0;

// MCX.EXE 2.99.7.2601 @ 0x006b18d0 ??0Element@@QAE@J@Z (Element::Element)
Element::Element(int32_t d) : depth(float(d)) {}

// MCX.EXE 2.99.7.2601 @ 0x006b18f0 ??0Element@@QAE@M@Z (Element::Element)
Element::Element(float d) : depth(float(int16_t(crt_ftol(std::floor(double(d)))))) {}

// MCX.EXE 2.99.7.2601 @ 0x006b1930 ??2Element@@SAPAXI@Z (Element::operator new)
void* Element::operator new(size_t size) {
  void* p = ElementPool::addElement(int32_t(size));
  if (!p) Fatal(0xeeeb0003, nullptr, nullptr);
  return p;
}

// MCX.EXE 2.99.7.2601 @ 0x006b1960 ?addElement@ElementPool@@SAPAXJ@Z (ElementPool::addElement)
// FIX (A): docs/fixes.md (ElementPool::addElement).
void* ElementPool::addElement(int32_t bytes) {
  dataEdge -= bytes;
  ++elementCount;
  if (dataEdge < 0) return nullptr;
  return poolHeap->getHeapPtr() + ((2 * int64_t(dataEdge)) & ~int64_t(7));
}

// MCX.EXE 2.99.7.2601 @ 0x006b19a0 ?reset@ElementPool@@SAXXZ (ElementPool::reset)
void ElementPool::reset() {
  elementCount = 0;
  dataEdge = size;
}

// MCX.EXE 2.99.7.2601 @ 0x006b19c0 ?init@ElementPool@@SAJJ@Z (ElementPool::init)
int32_t ElementPool::init(int32_t bytes) {
  size = bytes;
  poolHeap = new HeapManager;
  // FIX (A): docs/fixes.md (ElementPool::init).
  const uint32_t room = 2 * uint32_t(bytes);
  int32_t r = poolHeap->createHeap(room);
  if (r == 0) {
    r = poolHeap->commitHeap(room);
    if (r == 0) {
      reset();
      r = 0;
    }
  }
  return r;
}

// MCX.EXE 2.99.7.2601 @ 0x006b1a30 ?free@ElementPool@@SAXXZ (ElementPool::free)
void ElementPool::free() {
  delete poolHeap;
  poolHeap = nullptr;
}
