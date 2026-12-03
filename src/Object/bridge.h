#pragma once
// object\bridge: the type of walls, bridges and forest edges (the original's L:\mcx\Object\bridge.cpp, the type).
// docs/objects.md.
#include "Object/objtype.h"

class MiscTerrainObjectType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00690630 ?init@MiscTerrainObjectType@@QAEXXZ (MiscTerrainObjectType::init)
  // The constructor's values: the members' initial values below.
  uint32_t wallDmgLevel = 0;         // +0x30
  uint32_t mediumWallDmgLevel = 0;   // +0x34 half the wall's when not given
  uint32_t lightWallDmgLevel = 0;    // +0x38 half itself (0) when not given (docs/discoveries.md)
  uint32_t bridgeDmgLevel = 0;       // +0x3c
  uint32_t forestDmgLevel = 0;       // +0x40
  uint32_t blownEffectId = -1;       // +0x44
  uint32_t normalEffectId = -1;      // +0x48
  uint32_t damageEffectId = -1;      // +0x4c
  uint32_t wallFireFX = -1;          // +0x50
  uint32_t bridgeFireFX = -1;        // +0x54
  uint32_t forestFireFX = -1;        // +0x58
  uint8_t* forestEdges = nullptr;    // +0x5c ForestEdges' shape file, in objectTypeCache

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690680 ??_EMiscTerrainObjectType@@UAEPAXI@Z (MiscTerrainObjectType::`vector deleting destructor')
  ~MiscTerrainObjectType() override { MiscTerrainObjectType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x006538a0 ?destroy@MiscTerrainObjectType@@UAEXXZ (MiscTerrainObjectType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x00653be0 ?handleDestruction@MiscTerrainObjectType@@UAEHPAVGameObject@@0@Z (MiscTerrainObjectType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
