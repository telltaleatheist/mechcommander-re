// The original's L:\mcx\Object\turret.cpp (the type). docs/objects.md.
#include "Object/turret.h"

#include "Lib/Inifile.h"

// MCX.EXE 2.99.7.2601 @ 0x0069d960 ?createInstance@TurretType@@UAEPAVBaseObject@@XZ (TurretType::createInstance)
GameObject* TurretType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x0069de70 ?handleCollision@TurretType@@UAEHPAVGameObject@@0@Z (TurretType::handleCollision)
int32_t TurretType::handleCollision(GameObject* collidee, GameObject* collider) {
  return hookCollision(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x0069db80 ?init@TurretType@@UAEJPAVFile@@K@Z (TurretType::init)
// The three effect ids are set to -1 when DmgLevelClosed is missing, not when they are (the original tests the wrong
// result; docs/discoveries.md). Kept: none of the disc's 16 turrets gives DmgLevelClosed, and all give -1 anyway.
int32_t TurretType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("TurretData")) != 0) return result;
  if ((result = fit.readIdULong("DmgLevel", dmgLevel)) != 0) return result;
  const int32_t closed = fit.readIdULong("DmgLevelClosed", dmgLevelClosed);
  if (closed != 0) dmgLevelClosed = dmgLevel;
  fit.readIdULong("BlownEffectId", blownEffectId);
  if (closed != 0) blownEffectId = uint32_t(-1);
  fit.readIdULong("NormalEffectId", normalEffectId);
  if (closed != 0) normalEffectId = uint32_t(-1);
  fit.readIdULong("DamageEffectId", damageEffectId);
  if (closed != 0) damageEffectId = uint32_t(-1);
  if (fit.readIdLong("BasePixelOffsetX", basePixelOffsetX) != 0) basePixelOffsetX = 0;
  if (fit.readIdLong("BasePixelOffsetY", basePixelOffsetY) != 0) basePixelOffsetY = 0;
  if (fit.readIdFloat("ExplosionRadius", explosionRadius) != 0) explosionRadius = 0.0f;
  if (fit.readIdFloat("ExplosionDamage", explosionDamage) != 0) explosionDamage = 0.0f;
  if (fit.readIdFloat("Tonnage", tonnage) != 0) tonnage = 20.0f;
  if ((result = fit.readIdFloat("AttackRadius", attackRadius)) != 0) return result;
  if ((result = fit.readIdFloat("MaxTurretYawRate", maxTurretYawRate)) != 0) return result;
  if ((result = fit.readIdLong("WeaponType", weaponType)) != 0) return result;
  if ((result = fit.readIdLong("PilotSkill", pilotSkill)) != 0) return result;
  if (fit.readIdFloat("LittleExtent", littleExtent) != 0) littleExtent = 20.0f;
  if (fit.readIdLong("BuildingName", buildingName) != 0) buildingName = 164;
  if (fit.readIdLong("FireOffsetX", fireOffsetX) != 0) fireOffsetX = 0;
  if (fit.readIdLong("FireOffsetY", fireOffsetY) != 0) fireOffsetY = 0;
  if (fit.readIdLong("CenterOffsetX", centerOffsetX) != 0) centerOffsetX = 0;
  if (fit.readIdLong("CenterOffsetY", centerOffsetY) != 0) centerOffsetY = 0;
  return ObjectType::init(&fit);
}
