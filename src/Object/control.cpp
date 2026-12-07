// The original's L:\mcx\Object\Control.cpp. docs/objects.md, "Control".
#include "Object/control.h"

#include "Lib/Heap.h"
#include "Object/dyn.h"
#include "Object/gameobj.h"
#include "Object/gvehicl.h"
#include "Object/mech.h"
#include "Object/mover.h"
#include "Object/warrior.h"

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

namespace {
int32_t* mechInt(BattleMech* m, int32_t offset) { return offset == 0x8d0 ? &m->field8d0 : &m->field8d4; }
float* mechFloat(BattleMech* m, int32_t offset) {
  return offset == 0x8e0 ? &m->torsoRotation : offset == 0x8e4 ? &m->rightArmRotation : &m->leftArmRotation;
}
}  // namespace

// FIX (A): docs/fixes.md (the mover field hooks). Only a BattleMech reaches them (MechAIControl::update 0x0064db20,
// MechNetControl::update 0x0068cf30, MechDynamics::update 0x00683980); the hook sees any other mover.
int32_t mechField(GameObject*, int32_t) { return 0; }
void setMechField(GameObject*, int32_t, int32_t) {}
float mechFieldFloat(GameObject*, int32_t) { return 0.0f; }
void setMechFieldFloat(GameObject*, int32_t, float) {}
void mechCall(GameObject*, int32_t, int32_t) {}

int32_t moverField(GameObject* mover, int32_t offset) {
  if (auto* m = dynamic_cast<BattleMech*>(mover)) return *mechInt(m, offset);
  return moverHooks.field(mover, offset);
}
void setMoverField(GameObject* mover, int32_t offset, int32_t value) {
  if (auto* m = dynamic_cast<BattleMech*>(mover))
    *mechInt(m, offset) = value;
  else
    moverHooks.setField(mover, offset, value);
}
float moverFieldFloat(GameObject* mover, int32_t offset) {
  if (auto* m = dynamic_cast<BattleMech*>(mover)) return *mechFloat(m, offset);
  return moverHooks.fieldFloat(mover, offset);
}
void setMoverFieldFloat(GameObject* mover, int32_t offset, float value) {
  if (auto* m = dynamic_cast<BattleMech*>(mover))
    *mechFloat(m, offset) = value;
  else
    moverHooks.setFieldFloat(mover, offset, value);
}

namespace {
void act(GameObject* mover, int32_t slot) {
  if (slot == 0x234)
    static_cast<Mover*>(mover)->updateMovement();
  else if (slot == 0x370)
    static_cast<GroundVehicle*>(mover)->netUpdateMovement();
  else if (auto* mech = slot == 0x374 ? dynamic_cast<BattleMech*>(mover) : nullptr)
    mech->netUpdateMovement();
  else
    moverHooks.call(mover, slot, 0);
}
}  // namespace

int32_t pilotThink(GameObject* mover, MechWarrior* pilot, bool checkState, bool network, int32_t actSlot) {
  auto* unit = static_cast<Mover*>(mover);
  if (network) {
    unit->updateWeaponFireChunks(1);
    unit->updateCriticalHitChunks(1);
    unit->updateRadioChunks(1);
  } else {
    unit->updateDamageTakenRate();
  }
  bool fit = mover->isDisabled() == 0 && !(pilot->wounds >= 6.0f);
  if (fit && checkState) {
    int32_t state = pilot->field34;
    fit = state != 3 && state != 5 && state != 6;
  }
  if (fit) {
    if (network)
      pilot->checkAlarms();
    else
      moverHooks.mainDecisionTree(pilot);
    act(mover, actSlot);
    return 1;
  }
  if (unit->shutDownThisFrame != 0 || unit->disableThisFrame != 0) act(mover, actSlot);
  return 1;
}
