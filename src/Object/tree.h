#pragma once
// object\tree: a tree and its type (the original's L:\mcx\Object\tree.cpp): knocked down by what walks into it,
// shot down and set burning by weapons. docs/fire.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"

class Camera;
class VFXAppearance;

// ---- Tree: 0x100 bytes, class 0x15, vtable 0x0077fe18. TerrainObject's first 0xd0 bytes (its own class, not a
// subclass), then how it falls.
class Tree : public BigGameObject {
 public:
  int32_t justCreated = 1;              // +0x84 its first update (where it stands) still to run
  VFXAppearance* appearance = nullptr;  // +0x88
  int32_t pixelOffsetX = 0;             // +0x8c drawn this far from its vertex (the block list's; unset by
  int32_t pixelOffsetY = 0;             // +0x90   createInstance)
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
  int32_t onFire = 0;                   // +0xc8 1 once set burning (render clears it once its fire is gone)
  GameObject* fire = nullptr;           // +0xcc its fire, or none
  int32_t falling = 0;                  // +0xd0 knocked over, its fall still playing
  int32_t fallen = 0;                   // +0xd4 down
  int32_t hit = 0;                      // +0xd8 shot at least once (it falls burnt)
  frame_of_ref frame{UnitX, UnitY, UnitZ};  // +0xdc turned to fall away from what hit it

  Tree() { objectClass = 0x15; }
  // MCX.EXE 2.99.7.2601 @ 0x0069c760 ??_ETree@@UAEPAXI@Z (Tree's vector deleting destructor)
  ~Tree() override { Tree::destroy(); }

  int32_t init(ObjectType* type) override;
  // MCX.EXE 2.99.7.2601 @ 0x0069c5f0 ?init@Tree@@UAEXXZ (Tree::init)
  void init() override {}
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0069c730 ?kill@Tree@@UAEJXZ (Tree::kill)
  int32_t kill() override { return 0; }
  int32_t update() override;
  void render() override;
  // MCX.EXE 2.99.7.2601 @ 0x0069c720 ?getAppearance@Tree@@UAEPAVAppearance@@XZ (Tree::getAppearance)
  void* getAppearance() override { return appearance; }
  int32_t handleEvent(ObjectEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x0069c740 ?getBlockAndVertexNumber@Tree@@UAEXAAJ0@Z (Tree::getBlockAndVertexNumber)
  void getBlockAndVertexNumber(int32_t& block, int32_t& vertex) override {
    block = blockNumber;
    vertex = vertexNumber;
  }
  int32_t handleWeaponHit(_WeaponShotInfo* shot, int32_t addMultiplayChunk) override;
  // MCX.EXE 2.99.7.2601 @ 0x0069c600 ?killFireObject@Tree@@UAEXXZ (Tree::killFireObject)
  void killFireObject() override { fire = nullptr; }
  void setTerrainPosition(const vector_2d& offset, const vector_2d& place) override;
  // MCX.EXE 2.99.7.2601 @ 0x0069c660 ?getFrame@Tree@@UAE?AVframe_of_ref@@XZ (Tree::getFrame)
  frame_of_ref getFrame() override { return frame; }
  // MCX.EXE 2.99.7.2601 @ 0x0069c6c0 ?setFrame@Tree@@UAEXAAVframe_of_ref@@@Z (Tree::setFrame)
  void setFrame(const frame_of_ref& newFrame) override { frame = newFrame; }
  int32_t isRevealed() override;

  int32_t isVisible(Camera* camera);
  void lightOnFire(float time);
};

class TreeType : public ObjectType {
 public:
  uint32_t dmgLevel = 0;               // +0x30
  uint8_t* normalShadow = nullptr;     // +0x34 NormalShadow's shape file, in objectTypeCache
  uint8_t* destroyedShadow = nullptr;  // +0x38 DestroyedShadow's
  float explosionDamage = 0;           // +0x3c (unset by the constructor)
  float explosionRadius = 0;           // +0x40 (unset by the constructor)

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690810 ??_ETreeType@@UAEPAXI@Z (TreeType::`vector deleting destructor')
  ~TreeType() override { TreeType::destroy(); }
  void destroy() override;
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x0069cc20 ?handleDestruction@TreeType@@UAEHPAVGameObject@@0@Z (TreeType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};

// A shape file read whole into objectTypeCache (trees' and tree buildings' shadows, registered for the VFX): 0, or
// the open's error.
int32_t readTypeShape(const char* shapeName, uint8_t*& data);
// Its registration dropped and its block freed (the original's typeHeapFree), data set to nullptr.
void freeTypeShape(uint8_t*& data);
