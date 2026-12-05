#pragma once
// object\gate: a gate and its type (the original's L:\mcx\Object\gate.cpp). docs/gates.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"

class Camera;
class PUAppearance;

// What a gate reaches that is still to come: a hook until then.
struct GateHooks {
  // Mover::isJumping (0x0065baa0, the movers' vtable +0x344; Elemental's 0x0065caf0), asked of a unit in the gate
  // with no vector (GateType::handleCollision). Unset: 0, Mover's own answer. The mech and elemental ports replace it
  // with the virtual call (the collider's isJumping(nullptr)).
  int32_t (*isJumping)(GameObject* mover) = nullptr;
};
extern GateHooks gateHooks;

// ---- Gate: 0x100 bytes, class 0x1f, vtable 0x0077dfcc. A gate on a terrain vertex, drawn by a pop-up appearance
// (shut 0, opening 1, open 2, closing 3, destroyed 4 or 5). It opens for its side's units near it (anyone's when it
// has no side), shuts on the rest, sets its map tile's overlay and cells as it goes, and blows up a unit standing in
// it as it shuts, and itself with it.
class Gate : public BigGameObject {
 public:
  int32_t justCreated = 1;             // +0x84 its first update (where it stands) still to run
  PUAppearance* appearance = nullptr;  // +0x88
  int32_t pixelOffsetX = 0;            // +0x8c drawn this far from its vertex (unset by createInstance)
  int32_t pixelOffsetY = 0;            // +0x90 (unset by createInstance)
  int32_t vertexNumber = 0;            // +0x94 its vertex in its block
  int32_t blockNumber = 0;             // +0x98
  int32_t field9c = 0;                 // +0x9c (not read)
  int32_t fieldA0 = 500000;            // +0xa0 (not read)
  int32_t fieldA4 = 0;                 // +0xa4 (unset by createInstance, not read)
  int32_t fieldA8 = 0;                 // +0xa8
  int32_t fieldAc = 0;                 // +0xac
  int32_t fieldB0 = 0;                 // +0xb0
  int32_t tileCol = 0;                 // +0xb4 its vertex on the whole map (update)
  int32_t tileRow = 0;                 // +0xb8
  float tileX = 0;                     // +0xbc the vertex's world position (update; not read)
  float tileY = 0;                     // +0xc0
  float tileElevation = 0;             // +0xc4 the map cell's elevation (update; not read)
  int32_t onFire = 0;                  // +0xc8 1 once set burning
  GameObject* fire = nullptr;          // +0xcc its fire, or none
  int32_t fieldD0 = 0;                 // +0xd0 (not read)
  int32_t destroyed = 0;               // +0xd4 destroyGate's: it no longer opens or shuts
  int32_t lockedOpen = 0;              // +0xd8 a script's lockgateopen (and a destroyed gate's)
  int32_t lockedClosed = 0;            // +0xdc a script's lockgateclosed
  int32_t wantOpen = 1;                // +0xe0 one of its side's units near it this frame (handleCollision)
  int32_t open = 0;                    // +0xe4 open (a script's isgateopen)
  int32_t opening = 0;                 // +0xe8
  int32_t closed = 1;                  // +0xec shut
  int32_t closing = 0;                 // +0xf0
  int32_t dying = 0;                   // +0xf4 1 while destroyGate runs (not read)
  char* name = nullptr;                // +0xf8 its BuildingName's text, in systemHeap
  GameObject* offender = nullptr;      // +0xfc a unit standing in it this frame (handleCollision)

  Gate() { objectClass = 0x1f; }
  // MCX.EXE 2.99.7.2601 @ 0x006659b0 ??_EGate@@UAEPAXI@Z (Gate's vector deleting destructor)
  ~Gate() override { Gate::destroy(); }

  int32_t init(ObjectType* type) override;
  // MCX.EXE 2.99.7.2601 @ 0x006658d0 ?init@Gate@@UAEXXZ (Gate::init)
  void init() override {}
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00665970 ?kill@Gate@@UAEJXZ (Gate::kill)
  int32_t kill() override { return 0; }
  int32_t update() override;
  void render() override;
  // MCX.EXE 2.99.7.2601 @ 0x00665960 ?getAppearance@Gate@@UAEPAVAppearance@@XZ (Gate::getAppearance)
  void* getAppearance() override { return appearance; }
  int32_t handleEvent(ObjectEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x00665990 ?getBlockAndVertexNumber@Gate@@UAEXAAJ0@Z (Gate::getBlockAndVertexNumber)
  void getBlockAndVertexNumber(int32_t& block, int32_t& vertex) override {
    block = blockNumber;
    vertex = vertexNumber;
  }
  int32_t handleWeaponHit(_WeaponShotInfo* shot, int32_t addMultiplayChunk) override;
  // MCX.EXE 2.99.7.2601 @ 0x006658e0 ?killFireObject@Gate@@UAEXXZ (Gate::killFireObject)
  void killFireObject() override { fire = nullptr; }
  void setTerrainPosition(const vector_2d& offset, const vector_2d& place) override;
  // MCX.EXE 2.99.7.2601 @ 0x00666ab0 ?setAlignment@Gate@@UAEXJ@Z (Gate::setAlignment)
  void setAlignment(int32_t newAlignment) override { BigGameObject::setAlignment(newAlignment); }
  // MCX.EXE 2.99.7.2601 @ 0x00665980 ?isBuilding@Gate@@UAEHXZ (Gate::isBuilding)
  int32_t isBuilding() override { return 1; }
  int32_t isRevealed() override;

  int32_t isVisible(Camera* camera);
  void blowAnyOffendingObject();
  void openGate();
  void lightOnFire(float time);
  void destroyGate(int32_t quiet);
};

class GateType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00690b10 ?init@GateType@@QAEXXZ (GateType::init)
  // The constructor's values: the members' initial values below.
  uint32_t dmgLevel = 0;          // +0x30
  uint32_t blownEffectId = -1;    // +0x34 made when it is destroyed or set burning (a fire, or any object)
  uint32_t normalEffectId = -1;   // +0x38 (not read)
  uint32_t damageEffectId = -1;   // +0x3c (not read)
  int32_t field40 = 0;            // +0x40 (set by the constructor only)
  int32_t basePixelOffsetX = 0;   // +0x44 (unset by the constructor)
  int32_t basePixelOffsetY = 0;   // +0x48 (unset by the constructor)
  float explosionDamage = 0;      // +0x4c
  float explosionRadius = 0;      // +0x50
  float openRadius = 0;           // +0x54 its side's units nearer open it; its extent too, when given (unset by the constructor)
  float littleExtent = 0;         // +0x58 20 when not given: how near a unit (with its extent) is blown up (unset by the constructor)
  int32_t buildingName = 0;       // +0x5c a text id, 165 when not given
  int32_t blocksLineOfFire = 0;   // +0x60 its shut tile's cells can't be seen across (unset by the constructor)

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690b50 ??_EGateType@@UAEPAXI@Z (GateType::`vector deleting destructor')
  ~GateType() override { GateType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x00665a00 ?destroy@GateType@@UAEXXZ (GateType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x00665cf0 ?handleDestruction@GateType@@UAEHPAVGameObject@@0@Z (GateType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
