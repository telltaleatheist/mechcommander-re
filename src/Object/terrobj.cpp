// The original's L:\mcx\Object\terrobj.cpp (the type). docs/objects.md.
#include "Object/terrobj.h"

#include "Lib/Inifile.h"

// MCX.EXE 2.99.7.2601 @ 0x00698400 ?createInstance@TerrainObjectType@@UAEPAVBaseObject@@XZ (TerrainObjectType::createInstance)
GameObject* TerrainObjectType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x00698770 ?handleCollision@TerrainObjectType@@UAEHPAVGameObject@@0@Z (TerrainObjectType::handleCollision)
int32_t TerrainObjectType::handleCollision(GameObject* collidee, GameObject* collider) {
  return hookCollision(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x006985d0 ?init@TerrainObjectType@@UAEJPAVFile@@K@Z (TerrainObjectType::init)
// Its ExtentRadius (-1 when not given) replaces the ObjectType block's.
int32_t TerrainObjectType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("TerrainObjectData")) != 0) return result;
  if ((result = fit.readIdULong("DmgLevel", dmgLevel)) != 0) return result;
  if (fit.readIdLong("BasePixelOffsetX", basePixelOffsetX) != 0) basePixelOffsetX = 0;
  if (fit.readIdLong("BasePixelOffsetY", basePixelOffsetY) != 0) basePixelOffsetY = 0;
  if (fit.readIdLong("CollisionOffsetX", collisionOffsetX) != 0) collisionOffsetX = 0;
  if (fit.readIdLong("CollisionOffsetY", collisionOffsetY) != 0) collisionOffsetY = 0;
  if (fit.readIdLong("SetImpassable", setImpassable) != 0) setImpassable = 0;
  if (fit.readIdLong("XImpasse", xImpasse) != 0) xImpasse = 0;
  if (fit.readIdLong("YImpasse", yImpasse) != 0) yImpasse = 0;
  float extent = 0.0f;
  if (fit.readIdFloat("ExtentRadius", extent) != 0) extent = -1.0f;
  if (fit.readIdFloat("ExplosionRadius", explosionRadius) != 0) explosionRadius = 0.0f;
  if (fit.readIdFloat("ExplosionDamage", explosionDamage) != 0) explosionDamage = 0.0f;
  result = ObjectType::init(&fit);
  extentRadius = extent;
  return result;
}
