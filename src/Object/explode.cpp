// The original's L:\mcx\Object\explode.cpp (the type). docs/objects.md.
#include "Object/explode.h"

#include "Lib/Inifile.h"

// MCX.EXE 2.99.7.2601 @ 0x0065f780 ?createInstance@ExplosionType@@UAEPAVBaseObject@@XZ (ExplosionType::createInstance)
GameObject* ExplosionType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x0065fa20 ?handleCollision@ExplosionType@@UAEHPAVGameObject@@0@Z (ExplosionType::handleCollision)
int32_t ExplosionType::handleCollision(GameObject* collidee, GameObject* collider) {
  return hookCollision(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x0065f8f0 ?init@ExplosionType@@UAEJPAVFile@@K@Z (ExplosionType::init)
int32_t ExplosionType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("ExplosionData")) != 0) return result;
  if ((result = fit.readIdULong("DmgLevel", dmgLevel)) != 0) return result;
  if ((result = fit.readIdULong("SoundEffectId", soundEffectId)) != 0) return result;
  if (fit.readIdLong("ExplosionRadius", explosionRadius) != 0) explosionRadius = 0;
  if (fit.readIdULong("LightObjectId", lightObjectId) != 0) lightObjectId = uint32_t(-1);
  if (fit.readIdFloat("DamageChunkSize", damageChunkSize) != 0) damageChunkSize = 5.0f;
  return ObjectType::init(&fit);
}
