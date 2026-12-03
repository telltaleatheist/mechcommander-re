// The original's L:\mcx\Object\jet.cpp (the type). docs/objects.md.
#include "Object/jet.h"

#include "Lib/Inifile.h"

// MCX.EXE 2.99.7.2601 @ 0x00672860 ?createInstance@JetType@@UAEPAVBaseObject@@XZ (JetType::createInstance)
GameObject* JetType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x00672990 ?init@JetType@@UAEJPAVFile@@K@Z (JetType::init)
// Without a JetData block the type still reads (its sound and smoke left -1).
int32_t JetType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if (fit.seekBlock("JetData") == 0) {
    if ((result = fit.readIdULong("SoundEffectId", soundEffectId)) != 0) return result;
    if ((result = fit.readIdULong("SmokeObjectId", smokeObjectId)) != 0) return result;
  }
  return ObjectType::init(&fit);
}
