// The original's L:\mcx\Object\debris.cpp (the type). docs/objects.md.
#include "Object/debris.h"

#include "Lib/Inifile.h"

// MCX.EXE 2.99.7.2601 @ 0x00659ae0 ?createInstance@DebrisType@@UAEPAVBaseObject@@XZ (DebrisType::createInstance)
GameObject* DebrisType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x00659d80 ?init@DebrisType@@UAEJPAVFile@@K@Z (DebrisType::init)
int32_t DebrisType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("ArmFall")) != 0) return result;
  if ((result = fit.readIdFloat("ArmFallYaw", armFallYaw)) != 0) return result;
  if ((result = fit.readIdFloat("ArmFallYawRange", armFallYawRange)) != 0) return result;
  if ((result = fit.readIdFloat("ArmFallVelMag", armFallVelMag)) != 0) return result;
  if ((result = fit.readIdFloat("ArmFallVelRange", armFallVelRange)) != 0) return result;
  if ((result = fit.readIdFloat("ArmFallDecelRate", armFallDecelRate)) != 0) return result;
  return ObjectType::init(&fit);
}
