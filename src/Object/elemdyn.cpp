// The original's L:\mcx\Object\Elemdyn.cpp (the type). docs/objects.md, "Dynamics".
#include "Object/elemdyn.h"

#include "Lib/Inifile.h"
#include "Object/control.h"
#include "Object/elemctrl.h"
#include "Object/gameobj.h"
#include "Object/mover.h"
#include "gui/asystem.h"
#include "sprite/lactor.h"

// MCX.EXE 2.99.7.2601 @ 0x0065a520 ?init@ElementalDynamicsType@@UAEJPAVFitIniFile@@@Z (ElementalDynamicsType::init)
int32_t ElementalDynamicsType::init(FitIniFile* dynamicsFile) {
  int32_t result = dynamicsFile->seekBlock("ElementalDynamics");
  if (result != 0) return result;
  if ((result = dynamicsFile->readIdLong("maxElementalYawRate", maxElementalYawRate)) != 0) return result;
  if ((result = dynamicsFile->readIdFloat("maxAccel", maxAccel)) != 0) return result;
  return dynamicsFile->readIdFloat("maxVelocity", maxVelocity);
}

// MCX.EXE 2.99.7.2601 @ 0x0065a580 ?createInstance@ElementalDynamicsType@@UAEPAVDynamics@@XZ (ElementalDynamicsType::createInstance)
Dynamics* ElementalDynamicsType::createInstance() { return new (0x18) ElementalDynamics; }

// MCX.EXE 2.99.7.2601 @ 0x0065a5e0 ?init@ElementalDynamics@@UAEJPAVDynamicsType@@PAVGameObject@@@Z (ElementalDynamics::init)
int32_t ElementalDynamics::init(DynamicsType* dynamicsType, GameObject* owner) {
  int32_t result = Dynamics::init(dynamicsType, owner);
  maxAccel = static_cast<ElementalDynamicsType*>(type)->maxAccel;
  return result;
}

// MCX.EXE 2.99.7.2601 @ 0x0065a610 ?update@ElementalDynamics@@UAEJXZ (ElementalDynamics::update)
// The elemental's orders turn it and set it running or standing: its throttle is only ever 0 or 100 (anything else
// is put back to 0), and its speed moves toward that share of its top speed. docs/objects.md, "Dynamics".
int32_t ElementalDynamics::update() {
  GameObject* elemental = object;
  auto* elementalType = static_cast<ElementalDynamicsType*>(type);
  auto* orders = static_cast<ElementalControlData*>(static_cast<Mover*>(elemental)->control->data);
  const float yaw = float(double(orders->field11) * 0.015625 * double(elementalType->maxElementalYawRate) *
                          double(shell.frameLength));
  turnMoverFrameFloat(elemental, yaw);

  auto* actor = static_cast<ElementalActor*>(elemental->getAppearance());
  double throttle = double(orders->throttle);
  if (throttle != 0.0 && throttle != 100.0) {
    throttle = 0.0;
    orders->throttle = 0;
  }
  const float share = float(throttle * 0.01);
  // FIX (A): the original reads the actor's gesture before it tests the actor for null (a crash at 0x58 with none).
  if (actor != nullptr && actor->gesture != 2) actor->setGestureGoal(share == 0.0f ? 0 : 1);
  stepVelocity(velocity, maxAccel, double(share) * double(elementalType->maxVelocity));
  return 1;
}
