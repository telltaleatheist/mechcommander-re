// The original's L:\mcx\Object\netctrl.cpp. docs/objects.md, "Control".
#include "Object/netctrl.h"

#include "Object/gameobj.h"
#include "Object/gvehicl.h"
#include "Object/mech.h"
#include "Object/mechctrl.h"

// MCX.EXE 2.99.7.2601 @ 0x0068cef0 ?init@MechNetControl@@UAEJPAVGameObject@@@Z (MechNetControl::init)
int32_t MechNetControl::init(GameObject* owner) {
  Control::init(owner, 0);
  pilot = owner->getPilot();
  dynamicsType = static_cast<BattleMechType*>(owner->getObjectType())->dynamics;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0068cf30 ?update@MechNetControl@@UAEJXZ (MechNetControl::update)
// As MechAIControl::update, with the network's readying, checkAlarms and +0x374.
int32_t MechNetControl::update() {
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
  return pilotThink(mover, pilot, true, true, 0x374);
}

// MCX.EXE 2.99.7.2601 @ 0x0068d020 ?init@GroundVehicleNetControl@@UAEJPAVGameObject@@@Z (GroundVehicleNetControl::init)
int32_t GroundVehicleNetControl::init(GameObject* owner) {
  Control::init(owner, 0);
  pilot = owner->getPilot();
  dynamicsType = static_cast<GroundVehicleType*>(owner->getObjectType())->dynamics;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0068d060 ?update@GroundVehicleNetControl@@UAEJXZ (GroundVehicleNetControl::update)
int32_t GroundVehicleNetControl::update() {
  data->reset();
  GameObject* mover = object;
  if (mover->getAwake() == 0) return 1;
  if (static_cast<GroundVehicle*>(mover)->field8b0 != 0) static_cast<GroundVehicle*>(mover)->field8b0 = 0;
  return pilotThink(mover, pilot, false, true, 0x370);
}
