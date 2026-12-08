#pragma once
#include <cstddef>
#include <cstdint>

#include "Engine/celement.h"

class ElementBuffer;
class HeapManager;

struct ElementGroup {
  int32_t count;            // +0x00
  int32_t unused04[4];      // +0x04
  float first;              // +0x14
  float last;               // +0x18
  float depth;              // +0x1c
  int32_t start;            // +0x20
  int32_t sortable;         // +0x24
  ElementBuffer* buffer;    // +0x28

  // MCX.EXE 2.99.7.2601 @ 0x006b1470 ?draw@ElementGroup@@QAEXXZ (ElementGroup::draw)
  void draw();
  // MCX.EXE 2.99.7.2601 @ 0x006b14b0 ?sort@ElementGroup@@QAEXXZ (ElementGroup::sort)
  void sort();
  // MCX.EXE 2.99.7.2601 @ 0x006b1540 ?reset@ElementGroup@@QAEXPAVElementBuffer@@@Z (ElementGroup::reset)
  void reset(ElementBuffer* buffer);
};

class ElementBuffer {
 public:
  HeapManager* heap = nullptr;       // +0x00
  Element** elements = nullptr;      // +0x04
  int32_t maxElements = 0;           // +0x08
  int32_t count = 0;                 // +0x0c
  int32_t maxGroups = 0;             // +0x10
  int32_t numGroups = 0;             // +0x14
  ElementGroup* groups = nullptr;    // +0x18
  ElementGroup* current = nullptr;   // +0x1c
  ElementGroup** lastGroup = nullptr;// +0x20 the last entry of the groups' order (it follows the groups)

  // MCX.EXE 2.99.7.2601 @ 0x007f0958 ?sortQueue@ElementBuffer@@1PAPAVElement@@A
  static Element** sortQueue;

  // MCX.EXE 2.99.7.2601 @ 0x006b1570 ??2ElementBuffer@@SAPAXI@Z (ElementBuffer::operator new)
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x006b1590 ??3ElementBuffer@@SAXPAX@Z (ElementBuffer::operator delete)
  static void operator delete(void* p) noexcept;

  // MCX.EXE 2.99.7.2601 @ 0x006b15b0 ?add@ElementBuffer@@QAEXPAVElement@@@Z (ElementBuffer::add)
  void add(Element* element);
  // MCX.EXE 2.99.7.2601 @ 0x006b1610 ?draw@ElementBuffer@@QAEXXZ (ElementBuffer::draw)
  void draw();
  // MCX.EXE 2.99.7.2601 @ 0x006b1640 ?init@ElementBuffer@@QAEJJJJ@Z (ElementBuffer::init)
  int32_t init(int32_t maxElements, int32_t unused, int32_t maxGroups);
  // MCX.EXE 2.99.7.2601 @ 0x006b16e0 ?sort@ElementBuffer@@QAEXXZ (ElementBuffer::sort)
  void sort();
  // MCX.EXE 2.99.7.2601 @ 0x006b1770 ?free@ElementBuffer@@QAEXXZ (ElementBuffer::free)
  void free();
  // MCX.EXE 2.99.7.2601 @ 0x006b17b0 ?reset@ElementBuffer@@QAEXXZ (ElementBuffer::reset)
  void reset();
  // MCX.EXE 2.99.7.2601 @ 0x006b17f0 ?openGroup@ElementBuffer@@QAEXXZ (ElementBuffer::openGroup)
  void openGroup();
  // MCX.EXE 2.99.7.2601 @ 0x006b1850 ?openGroup@ElementBuffer@@QAEXJH@Z (ElementBuffer::openGroup)
  void openGroup(int32_t depth, int32_t sortable);

  ElementGroup** order() const;
};

// MCX.EXE 2.99.7.2601 @ 0x007f094c ?ElementList@@3PAVElementBuffer@@A
extern ElementBuffer* ElementList;
