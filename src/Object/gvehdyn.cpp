// The original's L:\mcx\Object\Gvehdyn.cpp (the type). docs/objects.md, "Dynamics".
#include "Object/gvehdyn.h"

#include "Lib/Inifile.h"
#include "Object/control.h"
#include "Object/gameobj.h"
#include "Object/gvehctrl.h"
#include "Object/gvehicl.h"
#include "gui/asystem.h"
#include "sprite/gvactor.h"
#include "crt/ftol.h"

// MCX.EXE 2.99.7.2601 @ 0x00668c80 ?init@GroundVehicleDynamicsType@@UAEJPAVFitIniFile@@@Z (GroundVehicleDynamicsType::init)
// The VehicleDynamics block. The acceleration read is replaced by five times the top speed (docs/discoveries.md).
int32_t GroundVehicleDynamicsType::init(FitIniFile* dynamicsFile) {
  int32_t result = dynamicsFile->seekBlock("VehicleDynamics");
  if (result != 0) return result;
  if ((result = dynamicsFile->readIdLong("maxTurretYawRate", maxTurretYawRate)) != 0) return result;
  if ((result = dynamicsFile->readIdLong("maxTurretYaw", maxTurretYaw)) != 0) return result;
  if ((result = dynamicsFile->readIdLong("maxVehicleYawRate", maxVehicleYawRate)) != 0) return result;
  if (maxVehicleYawRate < 720) maxVehicleYawRate = 720;
  if (dynamicsFile->readIdLong("maxVehiclePivotRate", maxVehiclePivotRate) != 0) {
    maxVehiclePivotRate = crt_ftol(float(maxVehicleYawRate) * 0.25f);
  }
  if ((result = dynamicsFile->readIdFloat("maxAccel", maxAccel)) != 0) return result;
  if ((result = dynamicsFile->readIdFloat("maxVelocity", maxVelocity)) != 0) return result;
  maxAccel = float(double(maxVelocity) * 5.0);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00668d50 ?createInstance@GroundVehicleDynamicsType@@UAEPAVDynamics@@XZ (GroundVehicleDynamicsType::createInstance)
Dynamics* GroundVehicleDynamicsType::createInstance() { return new (0x1c) GroundVehicleDynamics; }

// MCX.EXE 2.99.7.2601 @ 0x00668db0 ?init@GroundVehicleDynamics@@UAEJPAVDynamicsType@@PAVGameObject@@@Z (GroundVehicleDynamics::init)
int32_t GroundVehicleDynamics::init(DynamicsType* dynamicsType, GameObject* owner) {
  int32_t result = Dynamics::init(dynamicsType, owner);
  maxAccel = static_cast<GroundVehicleDynamicsType*>(type)->maxAccel;
  return result;
}

// MCX.EXE 2.99.7.2601 @ 0x00669100 ?brake@GroundVehicleDynamics@@UAEJXZ (GroundVehicleDynamics::brake)
int32_t GroundVehicleDynamics::brake() {
  velocity = 0;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00668de0 ?update@GroundVehicleDynamics@@UAEJXZ (GroundVehicleDynamics::update)
// The vehicle's orders turn its turret (kept within its type's yaw) and its body, and bring its speed toward the
// throttle's share of its top speed (or the walk speed), a frame of acceleration at a time. docs/objects.md,
// "Dynamics". Intermediates at the FPU's precision (53 bits in play): double here.
int32_t GroundVehicleDynamics::update() {
  GameObject* vehicle = object;
  auto* vehicleType = static_cast<GroundVehicleDynamicsType*>(type);
  auto* orders = static_cast<GroundVehicleControlData*>(static_cast<Mover*>(vehicle)->control->data);
  const int32_t yawRate = orders->field10 != 0 ? vehicleType->maxVehiclePivotRate : vehicleType->maxVehicleYawRate;
  const float yaw = float(double(shell.frameLength) * (double(orders->field0a) * 0.015625 * double(yawRate)));
  double turret = double(orders->field08) * 0.015625 * double(vehicleType->maxTurretYawRate) *
                  double(shell.frameLength);
  if (turret < 0.0 || turret > 0.0) {
    const float maxYaw = float(vehicleType->maxTurretYaw);
    const float minYaw = float(-vehicleType->maxTurretYaw);
    float now = static_cast<GroundVehicle*>(vehicle)->turretRotation;
    if (double(now) > double(maxYaw)) {
      now = maxYaw;
      turret = 0.0;
    }
    if (!(double(now) >= double(minYaw))) {
      now = minYaw;
      turret = 0.0;
    }
    if (double(now) + turret > double(maxYaw)) turret = double(maxYaw) - double(now);
    if (!(double(now) + turret >= double(minYaw))) turret = double(minYaw) - double(now);
    static_cast<GroundVehicle*>(vehicle)->turretRotation = float(double(now) + turret);
  }

  turnMoverFrame(vehicle, yaw);

  auto* appearance = static_cast<GVAppearance*>(vehicle->getAppearance());
  const float share = float(double(orders->throttle) * 0.01);
  if (appearance != nullptr && (share < 0.0f || share > 0.0f) &&
      (vehicleType->maxVelocity < 0.0f || vehicleType->maxVelocity > 0.0f)) {
    appearance->setTypeId(1);
    appearance->update();
  }
  const float top = orders->field14 != 0 ? gvWalkSpeed : vehicleType->maxVelocity;
  stepVelocity(velocity, maxAccel, double(top) * double(share));
  return 1;
}
