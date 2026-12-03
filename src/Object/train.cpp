// The original's L:\mcx\Object\train.cpp (the type). docs/objects.md.
#include "Object/train.h"

#include "Lib/Inifile.h"

// MCX.EXE 2.99.7.2601 @ 0x0069a0e0 ?createInstance@TrainCarType@@UAEPAVBaseObject@@XZ (TrainCarType::createInstance)
GameObject* TrainCarType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x0069a580 ?handleCollision@TrainCarType@@UAEHPAVGameObject@@0@Z (TrainCarType::handleCollision)
int32_t TrainCarType::handleCollision(GameObject* collidee, GameObject* collider) {
  return hookCollision(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x0069a7f0 ?handleDestruction@TrainCarType@@UAEHPAVGameObject@@0@Z (TrainCarType::handleDestruction)
int32_t TrainCarType::handleDestruction(GameObject* collidee, GameObject* collider) {
  return hookDestruction(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x0069a370 ?init@TrainCarType@@UAEJPAVFile@@K@Z (TrainCarType::init)
int32_t TrainCarType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("Train")) != 0) return result;
  if ((result = fit.readIdLong("Name", name)) != 0) return result;
  if ((result = fit.readIdUChar("Explosion Chance", explosionChance)) != 0) return result;
  if ((result = fit.readIdUChar("Explosion Damage", explosionDamage)) != 0) return result;
  if ((result = fit.readIdUChar("Velocity Multiplier", velocityMultiplier)) != 0) return result;
  if ((result = fit.readIdFloat("Acceleration", acceleration)) != 0) return result;
  if ((result = fit.readIdFloat("Deceleration", deceleration)) != 0) return result;
  if ((result = fit.readIdFloat("TopSpeed", topSpeed)) != 0) return result;
  if ((result = fit.readIdLong("Damage", damage)) != 0) return result;
  if ((result = fit.readIdFloat("TonnageClass", tonnageClass)) != 0) return result;
  if ((result = ObjectType::init(&fit)) != 0) return result;
  return 0;
}
