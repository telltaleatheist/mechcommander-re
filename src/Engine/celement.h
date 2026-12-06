#pragma once
#include <cstddef>
#include <cstdint>

#include "Vfx/vfx.h"

class HeapManager;

// MCX.EXE 2.99.7.2601 @ 0x007f09c8 ?globalPane@@3PAU_pane@@A
extern PANE* globalPane;
// Its window (Camera::render sets both). MCX.EXE 2.99.7.2601 @ 0x007f09cc ?globalWindow@@3PAU_window@@A
extern WINDOW* globalWindow;
// MCX.EXE 2.99.7.2601 @ 0x007f0950 ?numElements@@3JA
extern int32_t numElements;
// MCX.EXE 2.99.7.2601 @ 0x007f0954 ?MaxObjectsDrawn@@3HA
extern int32_t MaxObjectsDrawn;

class ElementPool {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x007f0960 ?poolHeap@ElementPool@@2PAVHeapManager@@A
  static HeapManager* poolHeap;
  // MCX.EXE 2.99.7.2601 @ 0x007f0964 ?size@ElementPool@@2JA
  static int32_t size;
  // MCX.EXE 2.99.7.2601 @ 0x007f0968 ?dataEdge@ElementPool@@2JA: the lowest offset handed out
  static int32_t dataEdge;
  // MCX.EXE 2.99.7.2601 @ 0x007f096c ?elementCount@ElementPool@@2JA
  static int32_t elementCount;

  // MCX.EXE 2.99.7.2601 @ 0x006b1960 ?addElement@ElementPool@@SAPAXJ@Z (ElementPool::addElement)
  static void* addElement(int32_t bytes);
  // MCX.EXE 2.99.7.2601 @ 0x006b19a0 ?reset@ElementPool@@SAXXZ (ElementPool::reset)
  static void reset();
  // MCX.EXE 2.99.7.2601 @ 0x006b19c0 ?init@ElementPool@@SAJJ@Z (ElementPool::init)
  static int32_t init(int32_t bytes);
  // MCX.EXE 2.99.7.2601 @ 0x006b1a30 ?free@ElementPool@@SAXXZ (ElementPool::free)
  static void free();
};

// FIX (A): docs/fixes.md (ElementPool::addElement).
#define ELEMENT_SIZE(n)                                                                  \
  static constexpr uint32_t ORIGINAL_SIZE = (n);                                         \
  static void* operator new(size_t) { return Element::operator new(size_t(ORIGINAL_SIZE)); } \
  static void operator delete(void*) {}

class Element {
 public:
  float depth;          // +0x04
  int32_t active = 1;   // +0x08

  // MCX.EXE 2.99.7.2601 @ 0x006b18d0 ??0Element@@QAE@J@Z (Element::Element)
  explicit Element(int32_t depth);
  // MCX.EXE 2.99.7.2601 @ 0x006b18f0 ??0Element@@QAE@M@Z (Element::Element)
  explicit Element(float depth);
  virtual ~Element() = default;
  virtual void draw() {}

  // MCX.EXE 2.99.7.2601 @ 0x006b1930 ??2Element@@SAPAXI@Z (Element::operator new)
  static void* operator new(size_t size);
  static void operator delete(void*) {}
};
