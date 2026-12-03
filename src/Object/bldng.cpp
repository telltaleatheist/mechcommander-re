// The original's L:\mcx\Object\bldng.cpp (the type). docs/objects.md.
#include "Object/bldng.h"

#include "Lib/Inifile.h"

// MCX.EXE 2.99.7.2601 @ 0x00651a20 ?createInstance@BuildingType@@UAEPAVBaseObject@@XZ (BuildingType::createInstance)
GameObject* BuildingType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x00651f90 ?handleCollision@BuildingType@@UAEHPAVGameObject@@0@Z (BuildingType::handleCollision)
int32_t BuildingType::handleCollision(GameObject* collidee, GameObject* collider) {
  return hookCollision(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x00651cd0 ?init@BuildingType@@UAEJPAVFile@@K@Z (BuildingType::init)
// The BuildingData block. Its ExtentRadius (-1 when not given) replaces the ObjectType block's.
int32_t BuildingType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("BuildingData")) != 0) return result;
  if ((result = fit.readIdULong("DmgLevel", dmgLevel)) != 0) return result;
  if ((result = fit.readIdULong("BlownEffectId", blownEffectId)) != 0) return result;
  if (fit.readIdULong("NormalEffectId", normalEffectId) != 0) normalEffectId = uint32_t(-1);
  if ((result = fit.readIdULong("DamageEffectId", damageEffectId)) != 0) return result;
  if (fit.readIdLong("BasePixelOffsetX", basePixelOffsetX) != 0) basePixelOffsetX = 0;
  if (fit.readIdLong("BasePixelOffsetY", basePixelOffsetY) != 0) basePixelOffsetY = 0;
  if (fit.readIdLong("CollisionOffsetX", collisionOffsetX) != 0) collisionOffsetX = 0;
  if (fit.readIdLong("CollisionOffsetY", collisionOffsetY) != 0) collisionOffsetY = 0;
  float extent = 0.0f;
  if (fit.readIdFloat("ExtentRadius", extent) != 0) extent = -1.0f;
  if (fit.readIdFloat("Tonnage", tonnage) != 0) tonnage = 20.0f;
  if (fit.readIdLong("BattleRating", battleRating) != 0) battleRating = 20;
  if (fit.readIdLong("NumMarines", numMarines) != 0) numMarines = 0;
  if (fit.readIdFloat("ExplosionRadius", explosionRadius) != 0) explosionRadius = 0.0f;
  if (fit.readIdFloat("ExplosionDamage", explosionDamage) != 0) explosionDamage = 0.0f;
  if (fit.readIdFloat("TimeToBurnDamage", timeToBurnDamage) != 0) timeToBurnDamage = 5.0f;
  if (fit.readIdFloat("BurnDamagePerTime", burnDamagePerTime) != 0) burnDamagePerTime = 1.0f;
  if (fit.readIdFloat("DamageLvlForBurn", damageLvlForBurn) != 0) damageLvlForBurn = float(dmgLevel);
  int32_t contact = 0;
  fit.readIdLong("PotentialContact", contact);
  potentialContact = contact == 1;
  if (fit.readIdLong("TeamID", teamId) != 0) teamId = -1;
  if (fit.readIdFloat("SensorRange", sensorRange) != 0) sensorRange = -1.0f;
  if (fit.readIdLong("BuildingName", buildingName) != 0) buildingName = 163;
  result = ObjectType::init(&fit);
  extentRadius = extent;
  return result;
}
