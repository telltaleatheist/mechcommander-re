// The original's L:\mcx\Object\Gvehdyn.cpp (the type). docs/objects.md, "Dynamics".
#include "Object/gvehdyn.h"

#include "Lib/Inifile.h"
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
