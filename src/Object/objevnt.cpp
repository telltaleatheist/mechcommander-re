// object\objevnt: an event handed to an object (L:\mcx\Object\Objevnt.cpp). docs/objects.md, "Events".
#include "Object/objevnt.h"

#include "Lib/Heap.h"
#include "Object/gameobj.h"

// MCX.EXE 2.99.7.2601 @ 0x0068e3e0 ??2ObjectEvent@@SAPAXI@Z (ObjectEvent::operator new)
// FIX (A): systemHeap's block of the original's size, the event beside it (heapObjectNew).
void* ObjectEvent::operator new(size_t size) noexcept { return heapObjectNew(systemHeap, size, 0x58); }

// MCX.EXE 2.99.7.2601 @ 0x0068e400 ??3ObjectEvent@@SAXPAX@Z (ObjectEvent::operator delete)
void ObjectEvent::operator delete(void* p) noexcept { heapObjectDelete(systemHeap, p); }

// MCX.EXE 2.99.7.2601 @ 0x0068e420 ?init@ObjectEvent@@QAEXJPAVaEvent@@@Z (ObjectEvent::init)
// The ids at +0x04 and +0x08 are left as they were.
void ObjectEvent::init(int32_t newValue, aEvent* from) {
  type = 0;
  value = newValue;
  if (from == nullptr) {
    event.type = 0x2401;
    eventObject = nullptr;
  } else {
    event = *from;
    eventObject = from->object;
  }
  field3c = field40 = field44 = field48 = field4c = field50 = 0;
  field54 = -1;
}

// MCX.EXE 2.99.7.2601 @ 0x0068e480 ?initCombat@ObjectEvent@@QAEXJPAVGameObject@@0@Z (ObjectEvent::initCombat)
// Only what it's given is set; the rest of the event stays as it was.
void ObjectEvent::initCombat(int32_t newValue, GameObject* attacker, GameObject* target) {
  type = 2;
  if (attacker != nullptr) attackerId = attacker->partId;
  if (target != nullptr) {
    targetId = target->partId;
    value = newValue;
  }
  value = newValue;
}
