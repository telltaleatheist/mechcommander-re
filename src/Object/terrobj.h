#pragma once
// object\terrobj: a terrain object and its type (rocks, crates, fences and the like; the original's
// L:\mcx\Object\terrobj.cpp). docs/fire.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"

class Camera;
class VFXAppearance;

// ---- TerrainObject: 0xd0 bytes, class 0x16, vtable 0x0077fa70. Placed on a terrain vertex by its block's object
// list (setTerrainPosition); shots and fires damage it up to its type's DmgLevel and set it burning.
class TerrainObject : public BigGameObject {
 public:
  int32_t justCreated = 1;              // +0x84 its first update (where it stands) still to run
  VFXAppearance* appearance = nullptr;  // +0x88
  int32_t pixelOffsetX = 0;             // +0x8c drawn this far from its vertex: the block list's, or the type's
  int32_t pixelOffsetY = 0;             // +0x90   BasePixelOffset when given
  int32_t vertexNumber = 0;             // +0x94 its vertex in its block
  int32_t blockNumber = 0;              // +0x98
  int32_t field9c = 0;                  // +0x9c (not read)
  int32_t fieldA0 = 500000;             // +0xa0 (not read)
  int32_t fieldA4 = 0;                  // +0xa4 (unset by createInstance, not read)
  int32_t fieldA8 = 0;                  // +0xa8
  int32_t fieldAc = 0;                  // +0xac
  int32_t fieldB0 = 0;                  // +0xb0
  int32_t tileCol = 0;                  // +0xb4 its vertex on the whole map (update)
  int32_t tileRow = 0;                  // +0xb8
  float tileX = 0;                      // +0xbc the vertex's world position (update; not read)
  float tileY = 0;                      // +0xc0
  float tileElevation = 0;              // +0xc4 the map cell's elevation (update; not read)
  int32_t onFire = 0;                   // +0xc8 1 once set burning
  GameObject* fire = nullptr;           // +0xcc its fire, or none

  TerrainObject() { objectClass = 0x16; }
  // MCX.EXE 2.99.7.2601 @ 0x00698570 ??_ETerrainObject@@UAEPAXI@Z (TerrainObject's vector deleting destructor)
  ~TerrainObject() override { TerrainObject::destroy(); }

  int32_t init(ObjectType* type) override;
  // MCX.EXE 2.99.7.2601 @ 0x006984a0 ?init@TerrainObject@@UAEXXZ (TerrainObject::init)
  void init() override {}
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00698540 ?kill@TerrainObject@@UAEJXZ (TerrainObject::kill)
  int32_t kill() override { return 0; }
  int32_t update() override;
  void render() override;
  // MCX.EXE 2.99.7.2601 @ 0x00698530 ?getAppearance@TerrainObject@@UAEPAVAppearance@@XZ (TerrainObject::getAppearance)
  void* getAppearance() override { return appearance; }
  int32_t handleEvent(ObjectEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x00698550 ?getBlockAndVertexNumber@TerrainObject@@UAEXAAJ0@Z (TerrainObject::getBlockAndVertexNumber)
  void getBlockAndVertexNumber(int32_t& block, int32_t& vertex) override {
    block = blockNumber;
    vertex = vertexNumber;
  }
  int32_t handleWeaponHit(_WeaponShotInfo* shot, int32_t addMultiplayChunk) override;
  // MCX.EXE 2.99.7.2601 @ 0x006984b0 ?killFireObject@TerrainObject@@UAEXXZ (TerrainObject::killFireObject)
  void killFireObject() override { fire = nullptr; }
  void setTerrainPosition(const vector_2d& offset, const vector_2d& place) override;
  using BigGameObject::setDamage;
  // MCX.EXE 2.99.7.2601 @ 0x00698f50 ?setDamage@TerrainObject@@UAEXJ@Z (TerrainObject::setDamage)
  virtual void setDamage(int32_t newDamage) { damage = float(newDamage); }  // +0x1d0

  int32_t isVisible(Camera* camera);
  void lightOnFire(float time);
};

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

// ---- What TerrainObject's and Tree's functions do inline, written once (terrobj.cpp).

// update's placing: the vertex's world position, moved by the pixel offset (px, py) turned onto the map's 60-degree
// screen axes, set on the ground there (getTerrainElevation of where the vertex is).
void placeOnVertex(vector_3d& position, int32_t block, int32_t vertex, float px, double py);
// update's map vertex: the column and row on the whole map, their world position and the map cell's elevation
// (two Asserts, the first's text the caller's, when the vertex is off the map).
void mapVertex(int32_t block, int32_t vertex, int32_t& col, int32_t& row, float& x, float& y, float& elevation,
               const char* assertText);
// render's: how many of the four vertices from (row, col) to the next row and column the home side sees.
int32_t seenCorners(int32_t row, int32_t col);
// render's haze for that many seen corners: none for 0 or 4 or with the eye's haze off.
uint8_t* cornerHaze(int32_t corners);
// render's extent circle (drawExtents): an ellipse of axes round where the eye sees position.
void drawExtentEllipse(const vector_3d& position, const vector_2d& axes);
