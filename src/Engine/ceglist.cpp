// The draw list (the original's L:\mcx\Engine\Ceglist.cpp). docs/drawlist.md.
#include "Engine/ceglist.h"

#include "Lib/Heap.h"

ElementBuffer* ElementList = nullptr;
Element** ElementBuffer::sortQueue = nullptr;

namespace {
// The groups' slots in the block: room for one even when the list is given none (FIX (A), docs/drawlist.md).
int32_t groupSlots(int32_t maxGroups) { return maxGroups > 0 ? maxGroups : 1; }
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006b1470 ?draw@ElementGroup@@QAEXXZ (ElementGroup::draw)
void ElementGroup::draw() {
  Element** e = buffer->elements + start;
  for (int32_t n = count; n > 0; --n, ++e) {
    (*e)->draw();
    ++numElements;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006b14b0 ?sort@ElementGroup@@QAEXXZ (ElementGroup::sort)
// Greatest depth first: each place takes the deepest of those from it on, swapping as it goes (not stable: equal
// depths can change order, docs/drawlist.md). Then first and last are the first and last elements' depths.
void ElementGroup::sort() {
  if (count == 0 || sortable == 0) return;
  Element** list = buffer->elements + start;
  if (count > 1 && ElementBuffer::sortQueue == nullptr) {
    Element** end = list + count;
    for (Element** i = list; i != end; ++i)
      for (Element** j = i; j != end; ++j) {
        Element* a = *i;
        if (a->depth < (*j)->depth) {
          *i = *j;
          *j = a;
        }
      }
  }
  first = list[0]->depth;
  last = list[count - 1]->depth;
}

// MCX.EXE 2.99.7.2601 @ 0x006b1540 ?reset@ElementGroup@@QAEXPAVElementBuffer@@@Z (ElementGroup::reset)
// first and last are left as they were.
void ElementGroup::reset(ElementBuffer* b) {
  count = 0;
  buffer = b;
  depth = 0.0f;
  sortable = 1;
  start = b->count;
}

// MCX.EXE 2.99.7.2601 @ 0x006b1570 ??2ElementBuffer@@SAPAXI@Z (ElementBuffer::operator new)
void* ElementBuffer::operator new(size_t size) { return systemHeap->malloc(uint32_t(size)); }

// MCX.EXE 2.99.7.2601 @ 0x006b1590 ??3ElementBuffer@@SAXPAX@Z (ElementBuffer::operator delete)
void ElementBuffer::operator delete(void* p) { systemHeap->free(p); }

ElementGroup** ElementBuffer::order() const { return reinterpret_cast<ElementGroup**>(groups + groupSlots(maxGroups)); }

// MCX.EXE 2.99.7.2601 @ 0x006b15b0 ?add@ElementBuffer@@QAEXPAVElement@@@Z (ElementBuffer::add)
// Into the open group; nothing for a null element or a full list. The group's last takes a depth past it, else its
// first one below it (so a group's first element sets only last).
void ElementBuffer::add(Element* element) {
  if (!element || count >= maxElements) return;
  elements[count] = element;
  const float d = element->depth;
  ++count;
  ElementGroup* g = current;
  ++g->count;
  if (g->last < d) {
    g->last = element->depth;
    return;
  }
  if (element->depth < g->first) g->first = element->depth;
}

// MCX.EXE 2.99.7.2601 @ 0x006b1610 ?draw@ElementBuffer@@QAEXXZ (ElementBuffer::draw)
void ElementBuffer::draw() {
  ElementGroup** g = order();
  for (int32_t n = numGroups; n > 0; --n, ++g) (*g)->draw();
}

// MCX.EXE 2.99.7.2601 @ 0x006b1640 ?init@ElementBuffer@@QAEJJJJ@Z (ElementBuffer::init)
// The second argument isn't used. A count of no groups is meant to be one (the original sets it, then sets it again
// to the 0 given), kept as 0. Returns 0, the heap's error, or 0xeeeb0003 with no memory.
int32_t ElementBuffer::init(int32_t elementsMax, int32_t, int32_t groupsMax) {
  if (groupsMax == 0) maxGroups = 1;
  maxGroups = groupsMax;
  maxElements = elementsMax;
  // FIX (A): the port's pointers and groups by their own sizes, and room for one group (docs/drawlist.md).
  const int32_t slots = groupSlots(groupsMax);
  const uint32_t bytes = uint32_t(size_t(elementsMax) * sizeof(Element*) +
                                  size_t(slots) * (sizeof(ElementGroup) + sizeof(ElementGroup*)));
  heap = new HeapManager;
  int32_t r = heap->createHeap(bytes);
  if (r == 0) {
    r = heap->commitHeap(bytes);
    if (r == 0) {
      elements = reinterpret_cast<Element**>(heap->getHeapPtr());
      groups = reinterpret_cast<ElementGroup*>(heap->getHeapPtr() + size_t(elementsMax) * sizeof(Element*));
      reset();
      r = 0;
    }
  }
  return r;
}

// MCX.EXE 2.99.7.2601 @ 0x006b16e0 ?sort@ElementBuffer@@QAEXXZ (ElementBuffer::sort)
// The open group sorted, then the groups' order bubble-sorted by depth, greatest first, at most one pass a group.
void ElementBuffer::sort() {
  int32_t passes = numGroups;
  if (passes == 0) return;
  current->sort();
  ElementGroup** end = lastGroup;
  ElementGroup** begin = order();
  while (begin != end) {
    bool swapped = false;
    for (ElementGroup** p = begin; p != end; ++p) {
      if (p[0]->depth < p[1]->depth) {
        swapped = true;
        ElementGroup* a = p[0];
        p[0] = p[1];
        p[1] = a;
      }
    }
    if (!swapped || --passes == 0) return;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006b1770 ?free@ElementBuffer@@QAEXXZ (ElementBuffer::free)
void ElementBuffer::free() {
  if (heap) {
    delete heap;
    heap = nullptr;
  }
  if (sortQueue) {
    ::operator delete(sortQueue);
    sortQueue = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006b17b0 ?reset@ElementBuffer@@QAEXXZ (ElementBuffer::reset)
void ElementBuffer::reset() {
  count = 0;
  current = groups;
  numGroups = 1;
  groups[0].reset(this);
  lastGroup = order();
  *lastGroup = current;
}

// MCX.EXE 2.99.7.2601 @ 0x006b17f0 ?openGroup@ElementBuffer@@QAEXXZ (ElementBuffer::openGroup)
// The open group sorted and the next opened, at depth 0. With the groups all used, MaxObjectsDrawn is set and the
// open group stays open. A list of one group never sorts or opens.
void ElementBuffer::openGroup() {
  if (maxGroups == 1) return;
  current->sort();
  if (maxGroups < numGroups + 1) {
    MaxObjectsDrawn = 1;
    return;
  }
  ++numGroups;
  ++current;
  current->reset(this);
  ++lastGroup;
  *lastGroup = current;
}

// MCX.EXE 2.99.7.2601 @ 0x006b1850 ?openGroup@ElementBuffer@@QAEXJH@Z (ElementBuffer::openGroup)
// As openGroup(), the new group at `depth` (first and last too), sorted or not.
void ElementBuffer::openGroup(int32_t d, int32_t sortable) {
  if (maxGroups == 1) return;
  current->sort();
  if (maxGroups < numGroups + 1) {
    MaxObjectsDrawn = 1;
    return;
  }
  ++numGroups;
  ++current;
  current->reset(this);
  ++lastGroup;
  *lastGroup = current;
  const float f = float(d);
  current->depth = f;
  current->sortable = sortable;
  current->first = f;
  current->last = f;
}
