#pragma once
// The draw list's entries and the pool they live in (the original's L:\mcx\Engine\Celement.cpp). docs/drawlist.md.
#include <cstddef>
#include <cstdint>

#include "Vfx/vfx.h"

class HeapManager;

// The pane the draw list draws into (vport.obj; the rest of the viewport comes later).
// MCX.EXE 2.99.7.2601 @ 0x007f09c8 ?globalPane@@3PAU_pane@@A
extern PANE* globalPane;
// Its window (Camera::render sets both). MCX.EXE 2.99.7.2601 @ 0x007f09cc ?globalWindow@@3PAU_window@@A
extern WINDOW* globalWindow;
// Elements drawn, counted by ElementGroup::draw (nothing in the list resets it).
// MCX.EXE 2.99.7.2601 @ 0x007f0950 ?numElements@@3JA
extern int32_t numElements;
// Set to 1 when a group can't be opened (the list holds MaxGroups already).
// MCX.EXE 2.99.7.2601 @ 0x007f0954 ?MaxObjectsDrawn@@3HA
extern int32_t MaxObjectsDrawn;

// The pool every element is made in, emptied each frame: one block handed out from its end down. Static, as the
// original's.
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

// Each element class takes its original size from the pool (FIX (A): the port's classes are larger, with 64-bit
// pointers; the pool counts the original's sizes and holds twice the memory, docs/drawlist.md).
#define ELEMENT_SIZE(n)                                                                  \
  static constexpr uint32_t ORIGINAL_SIZE = (n);                                         \
  static void* operator new(size_t) { return Element::operator new(size_t(ORIGINAL_SIZE)); } \
  static void operator delete(void*) {}

// One entry in the draw list, drawn in depth order.
class Element {
 public:
  float depth;          // +0x04
  int32_t active = 1;   // +0x08 set to 1, not read by the list

  // MCX.EXE 2.99.7.2601 @ 0x006b18d0 ??0Element@@QAE@J@Z (Element::Element)
  explicit Element(int32_t depth);
  // MCX.EXE 2.99.7.2601 @ 0x006b18f0 ??0Element@@QAE@M@Z (Element::Element)
  explicit Element(float depth);
  virtual ~Element() = default;
  virtual void draw() {}

  // MCX.EXE 2.99.7.2601 @ 0x006b1930 ??2Element@@SAPAXI@Z (Element::operator new)
  // `size` is the original's size of the class (ELEMENT_SIZE).
  static void* operator new(size_t size);
  static void operator delete(void*) {}  // the pool is emptied whole
};
