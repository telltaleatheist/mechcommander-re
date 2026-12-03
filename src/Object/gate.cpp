// The original's L:\mcx\Object\gate.cpp (the type). docs/objects.md.
#include "Object/gate.h"

#include "Lib/Inifile.h"

// MCX.EXE 2.99.7.2601 @ 0x006657f0 ?createInstance@GateType@@UAEPAVBaseObject@@XZ (GateType::createInstance)
GameObject* GateType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x00665be0 ?handleCollision@GateType@@UAEHPAVGameObject@@0@Z (GateType::handleCollision)
int32_t GateType::handleCollision(GameObject* collidee, GameObject* collider) {
  return hookCollision(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x00665a10 ?init@GateType@@UAEJPAVFile@@K@Z (GateType::init)
int32_t GateType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("GateData")) != 0) return result;
  if ((result = fit.readIdULong("DmgLevel", dmgLevel)) != 0) return result;
  fit.readIdULong("BlownEffectId", blownEffectId);
  fit.readIdULong("NormalEffectId", normalEffectId);
  fit.readIdULong("DamageEffectId", damageEffectId);
  if (fit.readIdLong("BasePixelOffsetX", basePixelOffsetX) != 0) basePixelOffsetX = 0;
  if (fit.readIdLong("BasePixelOffsetY", basePixelOffsetY) != 0) basePixelOffsetY = 0;
  if (fit.readIdFloat("ExplosionRadius", explosionRadius) != 0) explosionRadius = 0.0f;
  if (fit.readIdFloat("ExplosionDamage", explosionDamage) != 0) explosionDamage = 0.0f;
  if ((result = fit.readIdFloat("OpenRadius", openRadius)) != 0) return result;
  if (fit.readIdFloat("LittleExtent", littleExtent) != 0) littleExtent = 20.0f;
  if (fit.readIdLong("BuildingName", buildingName) != 0) buildingName = 165;
  if (fit.readIdBoolean("BlocksLineOfFire", blocksLineOfFire) != 0) blocksLineOfFire = 0;
  return ObjectType::init(&fit);
}
