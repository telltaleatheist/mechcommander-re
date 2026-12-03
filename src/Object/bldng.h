#pragma once
// object\bldng: a building's type (the original's L:\mcx\Object\bldng.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

class BuildingType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006904c0 ?init@BuildingType@@QAEXXZ (BuildingType::init)
  // The constructor's values: the members' initial values below.
  uint32_t dmgLevel = 0;              // +0x30
  uint32_t blownEffectId = -1;        // +0x34
  uint32_t normalEffectId = -1;       // +0x38
  uint32_t damageEffectId = -1;       // +0x3c
  int32_t basePixelOffsetX = 0;       // +0x40 (unset by the constructor)
  int32_t basePixelOffsetY = 0;       // +0x44 (unset by the constructor)
  int32_t collisionOffsetX = 0;       // +0x48 (unset by the constructor)
  int32_t collisionOffsetY = 0;       // +0x4c (unset by the constructor)
  float sensorRange = -1.0f;          // +0x50
  int32_t teamId = -1;                // +0x54 TeamID
  float tonnage = 0;                  // +0x58 20 when not given
  float explosionDamage = 0;          // +0x5c
  float explosionRadius = 0;          // +0x60
  float timeToBurnDamage = 0;         // +0x64 5 when not given
  float burnDamagePerTime = 0;        // +0x68 1 when not given
  float damageLvlForBurn = 0;         // +0x6c its DmgLevel when not given
  int32_t buildingName = 0;           // +0x70 a text id, 163 when not given
  int32_t battleRating = 0;           // +0x74 20 when not given
  int32_t numMarines = 0;             // +0x78

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690510 ??_EBuildingType@@UAEPAXI@Z (BuildingType::`vector deleting destructor')
  ~BuildingType() override { BuildingType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x00651cc0 ?destroy@BuildingType@@UAEXXZ (BuildingType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x00652010 ?handleDestruction@BuildingType@@UAEHPAVGameObject@@0@Z (BuildingType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
