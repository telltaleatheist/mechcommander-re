// The original's L:\mcx\Object\tbldng.cpp (the type). docs/objects.md.
#include "Object/tbldng.h"

#include "Lib/Inifile.h"
#include "Object/tree.h"

// MCX.EXE 2.99.7.2601 @ 0x00694f50 ?createInstance@TreeBuildingType@@UAEPAVBaseObject@@XZ (TreeBuildingType::createInstance)
GameObject* TreeBuildingType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x00695320 ?destroy@TreeBuildingType@@UAEXXZ (TreeBuildingType::destroy)
void TreeBuildingType::destroy() {
  typeHeapFree(normalShadow);
  normalShadow = nullptr;
  typeHeapFree(destroyedShadow);
  destroyedShadow = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00695360 ?init@TreeBuildingType@@UAEJPAVFile@@K@Z (TreeBuildingType::init)
// The TreeData block; its effect ids are read without checking.
int32_t TreeBuildingType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("TreeData")) != 0) return result;
  if ((result = fit.readIdULong("DmgLevel", dmgLevel)) != 0) return result;
  fit.readIdULong("NormalEffectId", normalEffectId);
  fit.readIdULong("BlownEffectId", blownEffectId);
  fit.readIdULong("DamageEffectId", damageEffectId);
  if (fit.readIdBoolean("CanRefit", canRefit) != 0) canRefit = 0;
  if (canRefit != 0) {
    if (fit.readIdBoolean("MechBay", mechBay) != 0) mechBay = 0;
  }
  char shadow[80];
  if (fit.readIdString("NormalShadow", shadow, 79) == 0) {
    if ((result = readTypeShape(shadow, normalShadow)) != 0) return result;
  }
  char destroyed[80];
  if (fit.readIdString("DestroyedShadow", destroyed, 79) == 0) {
    if ((result = readTypeShape(destroyed, destroyedShadow)) != 0) return result;
  }
  if (fit.readIdFloat("ExplosionRadius", explosionRadius) != 0) explosionRadius = 0.0f;
  if (fit.readIdFloat("ExplosionDamage", explosionDamage) != 0) explosionDamage = 0.0f;
  if (fit.readIdFloat("TimeToBurnDamage", timeToBurnDamage) != 0) timeToBurnDamage = 5.0f;
  if (fit.readIdFloat("BurnDamagePerTime", burnDamagePerTime) != 0) burnDamagePerTime = 1.0f;
  if (fit.readIdFloat("DamageLvlForBurn", damageLvlForBurn) != 0) damageLvlForBurn = float(dmgLevel);
  if (fit.readIdFloat("SensorRange", sensorRange) == 0) {
    if (fit.readIdLong("TeamID", teamId) != 0) teamId = -1;
  } else {
    sensorRange = -1.0f;
  }
  if (fit.readIdFloat("Tonnage", tonnage) != 0) tonnage = 20.0f;
  if (fit.readIdLong("BattleRating", battleRating) != 0) battleRating = 20;
  if (fit.readIdLong("NumMarines", numMarines) != 0) numMarines = 0;
  if (fit.readIdLong("BuildingName", buildingName) != 0) buildingName = 163;
  return ObjectType::init(&fit);
}
