// The original's L:\mcx\Object\Mechdyn.cpp (the type). docs/objects.md, "Dynamics".
#include "Object/mechdyn.h"

#include "Lib/Inifile.h"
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
