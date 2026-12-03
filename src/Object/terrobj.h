#pragma once
// object\terrobj: a terrain object's type (rocks, crates and the like; the original's L:\mcx\Object\terrobj.cpp, the
// type). docs/objects.md.
#include "Object/objtype.h"

class TerrainObjectType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006908e0 ?init@TerrainObjectType@@QAEXXZ (TerrainObjectType::init)
  // The constructor's values: the members' initial values below.
  uint32_t dmgLevel = 0;         // +0x30
  int32_t basePixelOffsetX = 0;  // +0x34
  int32_t basePixelOffsetY = 0;  // +0x38
  int32_t collisionOffsetX = 0;  // +0x3c
  int32_t collisionOffsetY = 0;  // +0x40
  int32_t setImpassable = 0;     // +0x44
  int32_t xImpasse = 0;          // +0x48
  int32_t yImpasse = 0;          // +0x4c
  float explosionDamage = 0;     // +0x50
  float explosionRadius = 0;     // +0x54

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690920 ??_ETerrainObjectType@@UAEPAXI@Z (TerrainObjectType::`vector deleting destructor')
  ~TerrainObjectType() override { TerrainObjectType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x006985c0 ?destroy@TerrainObjectType@@UAEXXZ (TerrainObjectType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x006987e0 ?handleDestruction@TerrainObjectType@@UAEHPAVGameObject@@0@Z (TerrainObjectType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
