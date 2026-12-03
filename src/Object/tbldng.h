#pragma once
// object\tbldng: the type of a building drawn as a tree (the original's L:\mcx\Object\tbldng.cpp, the type).
// docs/objects.md.
#include "Object/objtype.h"

class TreeBuildingType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00690550 ?init@TreeBuildingType@@QAEXXZ (TreeBuildingType::init)
  // The constructor's values: the members' initial values below.
  uint32_t dmgLevel = 0;               // +0x30
  uint32_t blownEffectId = -1;         // +0x34
  uint32_t normalEffectId = -1;        // +0x38
  uint32_t damageEffectId = -1;        // +0x3c
  uint8_t* normalShadow = nullptr;     // +0x40 NormalShadow's shape file, in objectTypeCache
  uint8_t* destroyedShadow = nullptr;  // +0x44 DestroyedShadow's
  float sensorRange = -1.0f;           // +0x48
  int32_t teamId = -1;                 // +0x4c TeamID, read only with a SensorRange
  float tonnage = 0;                   // +0x50 20 when not given
  float explosionDamage = 0;           // +0x54
  float explosionRadius = 0;           // +0x58
  float timeToBurnDamage = 0;          // +0x5c 5 when not given
  float burnDamagePerTime = 0;         // +0x60 1 when not given
  float damageLvlForBurn = 0;          // +0x64 its DmgLevel when not given
  int32_t buildingName = 0;            // +0x68 a text id, 163 when not given
  int32_t battleRating = 0;            // +0x6c 20 when not given
  int32_t numMarines = 0;              // +0x70
  int32_t canRefit = 0;                // +0x74
  int32_t mechBay = 0;                 // +0x78 read only when it can refit

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x006905b0 ??_ETreeBuildingType@@UAEPAXI@Z (TreeBuildingType::`vector deleting destructor')
  ~TreeBuildingType() override { TreeBuildingType::destroy(); }
  void destroy() override;
  GameObject* createInstance() override;
  // MCX.EXE 2.99.7.2601 @ 0x00695700 ?handleCollision@TreeBuildingType@@UAEHPAVGameObject@@0@Z (TreeBuildingType::handleCollision)
  int32_t handleCollision(GameObject*, GameObject*) override { return 1; }
  // MCX.EXE 2.99.7.2601 @ 0x00695710 ?handleDestruction@TreeBuildingType@@UAEHPAVGameObject@@0@Z (TreeBuildingType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
