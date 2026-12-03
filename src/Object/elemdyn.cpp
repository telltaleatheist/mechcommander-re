// The original's L:\mcx\Object\Elemdyn.cpp (the type). docs/objects.md, "Dynamics".
#include "Object/elemdyn.h"

#include "Lib/Inifile.h"

// MCX.EXE 2.99.7.2601 @ 0x0065a520 ?init@ElementalDynamicsType@@UAEJPAVFitIniFile@@@Z (ElementalDynamicsType::init)
int32_t ElementalDynamicsType::init(FitIniFile* dynamicsFile) {
  int32_t result = dynamicsFile->seekBlock("ElementalDynamics");
  if (result != 0) return result;
  if ((result = dynamicsFile->readIdLong("maxElementalYawRate", maxElementalYawRate)) != 0) return result;
  if ((result = dynamicsFile->readIdFloat("maxAccel", maxAccel)) != 0) return result;
  return dynamicsFile->readIdFloat("maxVelocity", maxVelocity);
}
