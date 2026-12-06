// The original's L:\mcx\Object\Mechdyn.cpp (the type). docs/objects.md, "Dynamics".
#include "Object/mechdyn.h"

#include "Lib/Inifile.h"
#include "Object/control.h"
#include "Object/gameobj.h"
#include "Object/mover.h"
#include "Object/mechctrl.h"
#include "gui/asystem.h"
#include "sprite/mactor.h"
#include "crt/ftol.h"

// MCX.EXE 2.99.7.2601 @ 0x00683810 ?init@MechDynamicsType@@UAEJPAVFitIniFile@@@Z (MechDynamicsType::init)
// The MechDynamics block. A yaw rate below 720 is raised to it; a missing pivot rate is a quarter of the yaw rate.
int32_t MechDynamicsType::init(FitIniFile* dynamicsFile) {
  int32_t result = dynamicsFile->seekBlock("MechDynamics");
  if (result != 0) return result;
  if ((result = dynamicsFile->readIdLong("maxTorsoYawRate", maxTorsoYawRate)) != 0) return result;
  if ((result = dynamicsFile->readIdLong("maxTorsoYaw", maxTorsoYaw)) != 0) return result;
  if ((result = dynamicsFile->readIdLong("maxArmYaw", maxArmYaw)) != 0) return result;
  if ((result = dynamicsFile->readIdLong("maxMechYawRate", maxMechYawRate)) != 0) return result;
  if (maxMechYawRate < 720) maxMechYawRate = 720;
  if (dynamicsFile->readIdLong("maxMechPivotRate", maxMechPivotRate) != 0) {
    maxMechPivotRate = crt_ftol(float(maxMechYawRate) * 0.25f);
  }
  if ((result = dynamicsFile->readIdLong("maxLeftArmYawRate", maxLeftArmYawRate)) != 0) return result;
  if ((result = dynamicsFile->readIdLong("maxRightArmYawRate", maxRightArmYawRate)) != 0) return result;
  if ((result = dynamicsFile->readIdFloat("maxAccel", maxAccel)) != 0) return result;
  return dynamicsFile->readIdFloat("maxVelocity", maxVelocity);
}

// MCX.EXE 2.99.7.2601 @ 0x00683910 ?createInstance@MechDynamicsType@@UAEPAVDynamics@@XZ (MechDynamicsType::createInstance)
Dynamics* MechDynamicsType::createInstance() { return new (0x18) MechDynamics; }

// MCX.EXE 2.99.7.2601 @ 0x00683960 ?init@MechDynamics@@UAEJPAVDynamicsType@@PAVGameObject@@@Z (MechDynamics::init)
int32_t MechDynamics::init(DynamicsType* dynamicsType, GameObject* owner) {
  return Dynamics::init(dynamicsType, owner);
}

namespace {

// The x87's compare flags: a rate tested against 0 counts only when it is ordered and not 0 (a NaN skips); a
// rotation is clamped down only when ordered and over (a NaN stays), clamped up when under or unordered.
bool moving(float rate) { return rate < 0.0f || rate > 0.0f; }
bool over(double value, float limit) { return value > double(limit); }
bool notAtLeast(double value, float limit) { return !(value >= double(limit)); }

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00683980 ?update@MechDynamics@@UAEJXZ (MechDynamics::update)
// The mech's orders (its Control's MechControlData) turn its torso, its arms and its body this frame, each by its
// order (a signed byte, 64 the full rate) times its type's rate. The torso and arms stay within their type's yaw;
// nothing turns while the actor's +0x178 is set, and the body not while its +0x174 is. docs/objects.md, "Dynamics".
// The x87 code keeps its intermediates at the FPU's precision (53 bits in play): double here.
int32_t MechDynamics::update() {
  GameObject* mech = object;
  auto* mechType = static_cast<MechDynamicsType*>(type);
  auto* orders = static_cast<MechControlData*>(static_cast<Mover*>(mech)->control->data);
  const double frame = double(shell.frameLength);
  const int32_t yawRate = orders->field24 != 0 ? mechType->maxMechPivotRate : mechType->maxMechYawRate;
  const float yaw = float(frame * (double(orders->field0a) * 0.015625 * double(yawRate)));
  float torso = float(double(orders->field08) * 0.015625 * double(mechType->maxTorsoYawRate) * frame);
  float rightArm = float(double(orders->field0b) * 0.015625 * double(mechType->maxRightArmYawRate) * frame);
  float leftArm = float(double(orders->field0c) * 0.015625 * double(mechType->maxLeftArmYawRate) * frame);

  auto* actor = static_cast<MechActor*>(mech->getAppearance());
  int32_t noTurn = 0;
  int32_t held = 0;
  if (actor != nullptr) {
    noTurn = actor->field174;
    held = actor->field178;
    if (orders->gestureGoal != -1) actor->setGestureGoal(orders->gestureGoal);
  }

  if (moving(torso) && held == 0) {
    const float maxYaw = float(mechType->maxTorsoYaw);
    const float minYaw = float(-mechType->maxTorsoYaw);
    double now = moverHooks.fieldFloat(mech, 0x8e0);
    double rate = torso;
    if (over(now, maxYaw)) {
      now = maxYaw;
      rate = 0.0;
    }
    if (notAtLeast(now, minYaw)) {
      now = minYaw;
      rate = 0.0;
    }
    if (over(now + rate, maxYaw)) rate = double(maxYaw) - now;
    if (notAtLeast(now + rate, minYaw)) rate = double(minYaw) - now;
    moverHooks.setFieldFloat(mech, 0x8e0, float(now + rate));
  }

  if (moving(rightArm) && held == 0) {
    const float maxYaw = float(mechType->maxArmYaw);
    const float minYaw = float(-mechType->maxArmYaw);
    double now = moverHooks.fieldFloat(mech, 0x8e4);
    if (over(now, maxYaw)) {
      now = maxYaw;
      rightArm = 0.0f;
    }
    if (notAtLeast(now, minYaw)) {
      now = minYaw;
      rightArm = 0.0f;
    }
    if (over(now + double(rightArm), maxYaw)) {
      now = maxYaw;
      rightArm = 0.0f;
    }
    if (notAtLeast(now + double(rightArm), minYaw)) {
      now = minYaw;
      rightArm = 0.0f;
    }
    moverHooks.setFieldFloat(mech, 0x8e4, float(now + double(rightArm)));
  }

  if (moving(leftArm) && held == 0) {
    const float maxYaw = float(mechType->maxArmYaw);
    const float minYaw = float(-mechType->maxArmYaw);
    double now = moverHooks.fieldFloat(mech, 0x8e8);
    if (notAtLeast(now, minYaw)) {
      now = minYaw;
      leftArm = 0.0f;
    }
    if (over(now, maxYaw)) {
      now = maxYaw;
      leftArm = 0.0f;
    }
    if (notAtLeast(now + double(leftArm), minYaw)) {
      now = minYaw;
      leftArm = 0.0f;
    }
    if (over(now + double(leftArm), maxYaw)) {
      now = maxYaw;
      leftArm = 0.0f;
    }
    moverHooks.setFieldFloat(mech, 0x8e8, float(now + double(leftArm)));
  }

  if (noTurn == 0) {
    turnMoverFrame(mech, yaw);
  }
  return 1;
}
