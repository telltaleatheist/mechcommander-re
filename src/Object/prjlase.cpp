// The original's L:\mcx\Object\prjlase.cpp (the type). docs/objects.md.
#include "Object/prjlase.h"

#include "Lib/Inifile.h"

// MCX.EXE 2.99.7.2601 @ 0x00691490 ?createInstance@ProjectileLaserType@@UAEPAVBaseObject@@XZ (ProjectileLaserType::createInstance)
GameObject* ProjectileLaserType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x00691700 ?init@ProjectileLaserType@@UAEJPAVFile@@K@Z (ProjectileLaserType::init)
// Its hit and miss types are read and kept with it (even when it has no ProjectileLaserData block).
int32_t ProjectileLaserType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if (fit.seekBlock("ProjectileLaserData") == 0) {
    if ((result = fit.readIdULong("SoundEffectId", soundEffectId)) != 0) return result;
    if ((result = fit.readIdULong("ProjectileHitEffect", hitEffect)) != 0) return result;
    if ((result = fit.readIdULong("ProjectileMissEffect", missEffect)) != 0) return result;
    if ((result = fit.readIdFloat("Velocity", velocity)) != 0) return result;
    if ((result = fit.readIdFloat("CloseDistance", closeDistance)) != 0) return result;
    if ((result = fit.readIdFloat("ProjectileLength", projectileLength)) != 0) return result;
    if ((result = fit.readIdFloat("BulgeLength", bulgeLength)) != 0) return result;
    if ((result = fit.readIdFloat("BulgeWidth", bulgeWidth)) != 0) return result;
    static const char* const eKeys[4] = {"e0Color", "e1Color", "e2Color", "e3Color"};
    static const char* const fKeys[4] = {"f0Color", "f1Color", "f2Color", "f3Color"};
    for (int i = 0; i < 4; i++) {
      if ((result = fit.readIdUChar(eKeys[i], eColor[i])) != 0) return result;
    }
    for (int i = 0; i < 4; i++) {
      if ((result = fit.readIdUChar(fKeys[i], fColor[i])) != 0) return result;
    }
    if (fit.readIdULong("SmokeObjectId", smokeObjectId) != 0) smokeObjectId = uint32_t(-1);
    if (fit.readIdULong("LightObjectId", lightObjectId) != 0) lightObjectId = uint32_t(-1);
  }
  result = ObjectType::init(&fit);
  objectTypeManager->load(int32_t(hitEffect), 1);
  objectTypeManager->load(int32_t(missEffect), 1);
  return result;
}
