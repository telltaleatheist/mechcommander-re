// The original's L:\mcx\Object\Aictrl.cpp. docs/objects.md, "Control".
#include "Object/aictrl.h"

#include "Object/elemntl.h"
#include "Object/gameobj.h"
#include "Object/gvehicl.h"
#include "Object/mech.h"
#include "Object/mechctrl.h"

// MCX.EXE 2.99.7.2601 @ 0x0064dae0 ?init@MechAIControl@@UAEJPAVGameObject@@@Z (MechAIControl::init)
int32_t MechAIControl::init(GameObject* owner) {
  Control::init(owner, 0);
  pilot = owner->getPilot();
  dynamicsType = static_cast<BattleMechType*>(owner->getObjectType())->dynamics;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0064db20 ?update@MechAIControl@@UAEJXZ (MechAIControl::update)
// The orders cleared; a pending +0x8d0 or +0x8d4 on the mech becomes its order +0x14 or +0x18.
int32_t MechAIControl::update() {
  auto* orders = static_cast<MechControlData*>(data);
  orders->reset();
  GameObject* mover = object;
  if (mover->getAwake() == 0) return 1;
  if (moverHooks.field(mover, 0x8d0) != 0) {
    moverHooks.setField(mover, 0x8d0, 0);
    orders->field14 = 1;
  }
  if (moverHooks.field(mover, 0x8d4) != 0) {
    moverHooks.setField(mover, 0x8d4, 0);
    orders->field18 = 1;
  }
  return pilotThink(mover, pilot, true, false, 0x234);
}

// MCX.EXE 2.99.7.2601 @ 0x0064dbf0 ?init@GroundVehicleAIControl@@UAEJPAVGameObject@@@Z (GroundVehicleAIControl::init)
int32_t GroundVehicleAIControl::init(GameObject* owner) {
  Control::init(owner, 0);
  pilot = owner->getPilot();
  dynamicsType = static_cast<GroundVehicleType*>(owner->getObjectType())->dynamics;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0064dc30 ?update@GroundVehicleAIControl@@UAEJXZ (GroundVehicleAIControl::update)
int32_t GroundVehicleAIControl::update() {
  data->reset();
  GameObject* mover = object;
  if (mover->getAwake() == 0) return 1;
  if (static_cast<GroundVehicle*>(mover)->field8b0 != 0) static_cast<GroundVehicle*>(mover)->field8b0 = 0;
  return pilotThink(mover, pilot, false, false, 0x234);
}

// MCX.EXE 2.99.7.2601 @ 0x0064dcd0 ?init@ElementalAIControl@@UAEJPAVGameObject@@@Z (ElementalAIControl::init)
int32_t ElementalAIControl::init(GameObject* owner) {
  Control::init(owner, 0);
  pilot = owner->getPilot();
  dynamicsType = static_cast<ElementalType*>(owner->getObjectType())->dynamics;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0064dd10 ?update@ElementalAIControl@@UAEJXZ (ElementalAIControl::update)
int32_t ElementalAIControl::update() {
  data->reset();
  GameObject* mover = object;
  if (mover->getAwake() == 0) return 1;
  return pilotThink(mover, pilot, false, false, 0x234);
}
