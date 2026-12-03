// The original's L:\mcx\Object\light.cpp (the type). docs/objects.md.
#include "Object/light.h"

#include "Lib/Inifile.h"

// MCX.EXE 2.99.7.2601 @ 0x00674600 ?createInstance@LightType@@UAEPAVBaseObject@@XZ (LightType::createInstance)
GameObject* LightType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x00674730 ?init@LightType@@UAEJPAVFile@@K@Z (LightType::init)
int32_t LightType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("LightData")) != 0) return result;
  if ((result = fit.readIdBoolean("OneShotFlag", oneShotFlag)) != 0) return result;
  if ((result = fit.readIdFloat("AltitudeOffset", altitudeOffset)) != 0) return result;
  return ObjectType::init(&fit);
}
