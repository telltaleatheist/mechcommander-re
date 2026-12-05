#pragma once
// object\bridge: walls, bridges and forests drawn on the terrain, and their type (the original's
// L:\mcx\Object\bridge.cpp). docs/bridges.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"

class GlobalMap;

// What a bridge's fall reaches that is still to come: a hook until then. Unset, nothing happens.
struct MiscTerrainHooks {
  // GlobalMap::closeArea (0x006c08c0, Move.cpp): the long-range map's area under a fallen bridge closed, its doors
  // with it (the movers' story).
  void (*closeArea)(GlobalMap* map, int32_t area) = nullptr;
};
extern MiscTerrainHooks miscTerrainHooks;

// clearLineOfFire's saved bits (bridge.cpp's own, beside GameObject's objCellArray).
extern int32_t cellArray[9];  // 0x007dd024

// ---- MiscTerrainObject: 0x58 bytes, class 0x18, vtable 0x0077cdc8. A wall, bridge or forest that is part of the
// terrain: no picture of its own (the terrain's overlay tile is it), made by the object block manager from the
// map's .bdg records. Shots and fires damage it to its kind's DmgLevel, where its overlay changes and the movement
// cells of its map tile open (a wall or forest) or close (a bridge).
class MiscTerrainObject : public GameObject {
 public:
  int32_t justCreated = 1;       // +0x38 its first update (where it stands) still to run
  int32_t vertexNumber = 0;      // +0x3c its vertex in its block
  int32_t blockNumber = 0;       // +0x40
  int32_t overlaySet = 0;        // +0x44 its overlay changed for its destruction (unset by createInstance)
  float damage = 0;              // +0x48 (unset by createInstance)
  int32_t kind = -1;             // +0x4c 5 a bridge, 6 a forest, 7 a wall, 8 a medium wall, 9 a light wall
  GameObject* fire = nullptr;    // +0x50 its fire (a forest's), or none
  int32_t destroyed = 0;         // +0x54 destroyed: each render sets its tile's cells while it has no fire

  MiscTerrainObject() { objectClass = 0x18; }
  // MCX.EXE 2.99.7.2601 @ 0x00653850 ??_EMiscTerrainObject@@UAEPAXI@Z (MiscTerrainObject's vector deleting destructor)
  ~MiscTerrainObject() override { MiscTerrainObject::destroy(); }

  int32_t init(ObjectType* type) override;
  // MCX.EXE 2.99.7.2601 @ 0x006537d0 ?init@MiscTerrainObject@@UAEXXZ (MiscTerrainObject::init)
  void init() override {}
  // MCX.EXE 2.99.7.2601 @ 0x00654650 ?destroy@MiscTerrainObject@@UAEXXZ (MiscTerrainObject::destroy)
  void destroy() override {}
  // MCX.EXE 2.99.7.2601 @ 0x00653810 ?kill@MiscTerrainObject@@UAEJXZ (MiscTerrainObject::kill)
  int32_t kill() override { return 0; }
  int32_t update() override;
  void render() override;
  // MCX.EXE 2.99.7.2601 @ 0x00653800 ?getAppearance@MiscTerrainObject@@UAEPAVAppearance@@XZ (MiscTerrainObject::getAppearance)
  void* getAppearance() override { return nullptr; }
  int32_t handleEvent(ObjectEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x00653830 ?getBlockAndVertexNumber@MiscTerrainObject@@UAEXAAJ0@Z (MiscTerrainObject::getBlockAndVertexNumber)
  void getBlockAndVertexNumber(int32_t& block, int32_t& vertex) override {
    block = blockNumber;
    vertex = vertexNumber;
  }
  int32_t handleWeaponHit(_WeaponShotInfo* shot, int32_t addMultiplayChunk) override;
  // MCX.EXE 2.99.7.2601 @ 0x006537e0 ?killFireObject@MiscTerrainObject@@UAEXXZ (MiscTerrainObject::killFireObject)
  void killFireObject() override { fire = nullptr; }
  // MCX.EXE 2.99.7.2601 @ 0x006537f0 ?getDamage@MiscTerrainObject@@UAEMXZ (MiscTerrainObject::getDamage)
  float getDamage() override { return damage; }
  void setDamage(float newDamage) override;
  // MCX.EXE 2.99.7.2601 @ 0x00653820 ?isBuilding@MiscTerrainObject@@UAEHXZ (MiscTerrainObject::isBuilding)
  int32_t isBuilding() override { return 1; }
  int32_t isRevealed() override;
  void clearLineOfFire() override;
  void restoreLineOfFire() override;

  using GameObject::getScreenPos;
  vector_2d getScreenPos();  // (not virtual: GameObject's slot +0xa4 stays the camera's)
  void drawBars(vector_2d screen);
  void lightOnFire(float time);
};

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
