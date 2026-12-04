// The original's L:\mcx\Object\Control.cpp. docs/objects.md, "Control".
#include "Object/control.h"

#include "Lib/Heap.h"
#include "Object/dyn.h"
#include "Object/gameobj.h"

void* ControlData::operator new(size_t size, uint32_t originalSize) noexcept {
  return objectHeapRunning() ? heapObjectNew(objectCache, size, originalSize) : nullptr;
}

void ControlData::operator delete(void* p) noexcept {
  if (objectHeapRunning()) {
    heapObjectDelete(objectCache, p);
  } else {
    heapObjectAbandon(p);
  }
}

void ControlData::operator delete(void* p, uint32_t) noexcept { ControlData::operator delete(p); }

uint32_t ControlData::blockOf(const void* p) { return heapObjectAddress(objectCache, p); }

// MCX.EXE 2.99.7.2601 @ 0x00659a40 ?init@ControlData@@UAEJJ@Z (ControlData::init)
int32_t ControlData::init(int32_t) { return 0; }

// MCX.EXE 2.99.7.2601 @ 0x00659a30 ?destroy@ControlData@@UAEXXZ (ControlData::destroy)
void ControlData::destroy() {}

// MCX.EXE 2.99.7.2601 @ 0x00659a50 ?reset@ControlData@@UAEXXZ (ControlData::reset)
void ControlData::reset() {}

// MCX.EXE 2.99.7.2601 @ 0x0065c060 ?brake@ControlData@@UAEJXZ (ControlData::brake)
int32_t ControlData::brake() { return 0; }

void* Control::operator new(size_t size, uint32_t originalSize) noexcept {
  return objectHeapRunning() ? heapObjectNew(objectCache, size, originalSize) : nullptr;
}

void Control::operator delete(void* p) noexcept {
  if (objectHeapRunning()) {
    heapObjectDelete(objectCache, p);
  } else {
    heapObjectAbandon(p);
  }
}

void Control::operator delete(void* p, uint32_t) noexcept { Control::operator delete(p); }

uint32_t Control::blockOf(const void* p) { return heapObjectAddress(objectCache, p); }

// MCX.EXE 2.99.7.2601 @ 0x00659ac0 ?init@Control@@UAEJPAVGameObject@@J@Z (Control::init)
int32_t Control::init(GameObject* owner, int32_t) {
  object = owner;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00659ab0 ?destroy@Control@@UAEXXZ (Control::destroy)
void Control::destroy() {}

// MCX.EXE 2.99.7.2601 @ 0x00659ad0 ?update@Control@@UAEJXZ (Control::update)
int32_t Control::update() { return 0; }

MoverHooks moverHooks;

int32_t pilotThink(GameObject* mover, MechWarrior* pilot, bool checkState, bool network, int32_t actSlot) {
  if (network) {
    moverHooks.call(mover, 0x244, 1);
    moverHooks.call(mover, 0x248, 1);
    moverHooks.call(mover, 0x24c, 1);
  } else {
    moverHooks.call(mover, 0x1f8, 0);
  }
  // Not under 6 is not fit: a NaN counts as fit (the x87 compare's unordered flag, as the original).
  bool fit = mover->isDisabled() == 0 && !(moverHooks.pilotFloat(pilot, 0x2c) >= 6.0f);
  if (fit && checkState) {
    int32_t state = moverHooks.pilotField(pilot, 0x34);
    fit = state != 3 && state != 5 && state != 6;
  }
  if (fit) {
    moverHooks.pilotCall(pilot, network ? 1 : 0);
    moverHooks.call(mover, actSlot, 0);
    return 1;
  }
  if (moverHooks.field(mover, 0x17c) != 0 || moverHooks.field(mover, 0x184) != 0) moverHooks.call(mover, actSlot, 0);
  return 1;
}
