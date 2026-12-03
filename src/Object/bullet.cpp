// The original's L:\mcx\Object\bullet.cpp (the type). docs/objects.md.
#include "Object/bullet.h"

#include "Lib/Inifile.h"

// MCX.EXE 2.99.7.2601 @ 0x006551a0 ?createInstance@BulletType@@UAEPAVBaseObject@@XZ (BulletType::createInstance)
GameObject* BulletType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x006552f0 ?init@BulletType@@UAEJPAVFile@@K@Z (BulletType::init)
// Its hit, miss and smoke types are read and kept with it (even when it has no BulletData block).
int32_t BulletType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if (fit.seekBlock("BulletData") == 0) {
    if ((result = fit.readIdULong("SoundEffectId", soundEffectId)) != 0) return result;
    if ((result = fit.readIdULong("BulletHitEffect", hitEffect)) != 0) return result;
    if ((result = fit.readIdULong("BulletMissEffect", missEffect)) != 0) return result;
    if ((result = fit.readIdFloat("Velocity", velocity)) != 0) return result;
    if ((result = fit.readIdFloat("CloseDistance", closeDistance)) != 0) return result;
    if ((result = fit.readIdULong("SmokeObjectId", smokeObjectId)) != 0) return result;
    if (fit.readIdULong("LightObjectId", lightObjectId) != 0) lightObjectId = uint32_t(-1);
  }
  result = ObjectType::init(&fit);
  objectTypeManager->load(int32_t(hitEffect), 1);
  objectTypeManager->load(int32_t(missEffect), 1);
  objectTypeManager->load(int32_t(smokeObjectId), 1);
  return result;
}
