#pragma once
// object\turret (L:\mcx\Object\turret.cpp): Turret vtable 0x0077ffe8, 0x168 bytes; docs/turrets.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"

class Appearance;
class Camera;
class Smoke;

class TurretType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00690a80 ?init@TurretType@@QAEXXZ (TurretType::init)
  uint32_t dmgLevel = 0;          // +0x30
  uint32_t dmgLevelClosed = 0;    // +0x34 its DmgLevel when not given
  uint32_t blownEffectId = -1;    // +0x38
  uint32_t normalEffectId = -1;   // +0x3c
  uint32_t damageEffectId = -1;   // +0x40
  float tonnage = 0;              // +0x44 20 when not given
  int32_t basePixelOffsetX = 0;   // +0x48 (unset by the constructor)
  int32_t basePixelOffsetY = 0;   // +0x4c (unset by the constructor)
  float explosionDamage = 0;      // +0x50
  float explosionRadius = 0;      // +0x54
  float littleExtent = 0;         // +0x58 20 when not given (unset by the constructor)
  float attackRadius = 0;         // +0x5c (unset by the constructor)
  float maxTurretYawRate = 0;     // +0x60
  int32_t weaponType = -1;        // +0x64
  int32_t pilotSkill = 0;         // +0x68
  int32_t buildingName = 0;       // +0x6c a text id, 164 when not given
  int32_t fireOffsetX = 0;        // +0x70
  int32_t fireOffsetY = 0;        // +0x74
  int32_t centerOffsetX = 0;      // +0x78
  int32_t centerOffsetY = 0;      // +0x7c

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690ad0 ??_ETurretType@@UAEPAXI@Z (TurretType::`vector deleting destructor')
  ~TurretType() override { TurretType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x0069db70 ?destroy@TurretType@@UAEXXZ (TurretType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x0069e000 ?handleDestruction@TurretType@@UAEHPAVGameObject@@0@Z (TurretType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};

// What a turret reaches that is not ported: Turret::isWeaponReady (0x0069e680), fireWeapon (0x0069ee80) and the
// virtual at vtable +0x1d0, updateWeaponFireChunks (0x0069eb50). Unset: answers 0, no shot, no chunks.
class Turret;
struct TurretHooks {
  int32_t (*isWeaponReady)(Turret* turret) = nullptr;  // stands for Turret::isWeaponReady 0x0069e680
  void (*fireWeapon)(Turret* turret, GameObject* target) = nullptr;  // stands for Turret::fireWeapon 0x0069ee80
  int32_t (*updateWeaponFireChunks)(Turret* turret, int32_t arg) = nullptr;  // stands for Turret::updateWeaponFireChunks 0x0069eb50
};
extern TurretHooks turretHooks;

// ---- Turret: 0x168 bytes, vtable 0x0077ffe8. Class 0x1e.
class Turret : public BigGameObject {
 public:
  int32_t justCreated = 1;                // +0x84 its first update (where it stands) still to run
  Appearance* appearance = nullptr;       // +0x88 a GVAppearance or PUAppearance
  int32_t pixelOffsetX = 0;               // +0x8c
  int32_t pixelOffsetY = 0;               // +0x90
  int32_t vertexNumber = 0;               // +0x94 its vertex in its block
  int32_t blockNumber = 0;                // +0x98
  int32_t field9c = 0;                    // +0x9c (not read)
  int32_t fieldA0 = 500000;               // +0xa0 (not read)
  int32_t fieldA4 = 0;                    // +0xa4
  int32_t fieldA8 = 0;                    // +0xa8
  int32_t fieldAc = 0;                    // +0xac
  int32_t fieldB0 = 0;                    // +0xb0
  int32_t tileCol = 0;                    // +0xb4 its vertex on the whole map (update)
  int32_t tileRow = 0;                    // +0xb8
  float tileX = 0;                        // +0xbc the vertex's world position (update; not read)
  float tileY = 0;                        // +0xc0
  float tileElevation = 0;                // +0xc4 the map cell's elevation (update; not read)
  int32_t onFire = 0;                     // +0xc8 1 once set burning
  GameObject* fire = nullptr;             // +0xcc its fire, or none
  int32_t fieldD0 = 0;                    // +0xd0
  int32_t destroyed = 0;                  // +0xd4 1 once handleWeaponHit has destroyed it
  float facing = 0;                       // +0xd8 the turret's turn
  int32_t fieldDc = 0;                    // +0xdc
  int32_t awake = 1;                      // +0xe0 getAwake, as update last saw it
  int32_t fieldE4 = 1;                    // +0xe4 set from the appearance's combat mode
  int32_t groundAppearance = 0;           // +0xe8 1 a GVAppearance (type 5), 0 a PUAppearance (type 9)
  int32_t fieldEc = 1;                    // +0xec
  int32_t fieldF0 = 0;                    // +0xf0 (not set by createInstance)
  char* name = nullptr;                   // +0xf4 its BuildingName's text, in systemHeap
  int32_t sawIS = 0;                      // +0xf8 1 once update has marked what it sees for the Inner Sphere
  int32_t sawClan = 0;                    // +0xfc the same for the Clans
  int32_t field100 = 0;                   // +0x100
  GameObject* target = nullptr;           // +0x104
  int32_t field108 = 0;                   // +0x108
  float smokeTime = 0;                    // +0x10c the smoke's time left
  int32_t field110 = 0;                   // +0x110 (not set by createInstance)
  Smoke* smoke = nullptr;                 // +0x114
  int32_t field118 = 0;                   // +0x118
  int32_t rosterIndex = -1;                  // +0x11c
  int32_t field120 = 0;                   // +0x120
  int32_t numFireChunks = 0;              // +0x124
  int32_t field128 = 0;                   // +0x128
  int32_t field12c[15] = {};              // +0x12c to +0x167

  Turret() { objectClass = 0x1e; }
  // MCX.EXE 2.99.7.2601 @ 0x0069db20 ??_ETurret@@UAEPAXI@Z (Turret's vector deleting destructor)
  ~Turret() override { Turret::destroy(); }

  int32_t init(ObjectType* type) override;
  // MCX.EXE 2.99.7.2601 @ 0x0069da60 ?init@Turret@@UAEXXZ (Turret::init)
  void init() override {}
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0069dae0 ?kill@Turret@@UAEJXZ (Turret::kill)
  int32_t kill() override { return 0; }
  int32_t update() override;
  void render() override;
  // MCX.EXE 2.99.7.2601 @ 0x0069dad0 ?getAppearance@Turret@@UAEPAVAppearance@@XZ (Turret::getAppearance)
  void* getAppearance() override { return appearance; }
  int32_t handleEvent(ObjectEvent* event) override;
  vector_3d getPositionFromHS(uint32_t hotSpot) override;
  // MCX.EXE 2.99.7.2601 @ 0x0069db00 ?getBlockAndVertexNumber@Turret@@UAEXAAJ0@Z (Turret::getBlockAndVertexNumber)
  void getBlockAndVertexNumber(int32_t& block, int32_t& vertex) override {
    block = blockNumber;
    vertex = vertexNumber;
  }
  int32_t handleWeaponHit(_WeaponShotInfo* shot, int32_t addMultiplayChunk) override;
  // MCX.EXE 2.99.7.2601 @ 0x0069da70 ?killFireObject@Turret@@UAEXXZ (Turret::killFireObject)
  void killFireObject() override { fire = nullptr; }
  void setTerrainPosition(const vector_2d& offset, const vector_2d& place) override;
  void setAlignment(int32_t newAlignment) override;
  // MCX.EXE 2.99.7.2601 @ 0x0069daf0 ?isBuilding@Turret@@UAEHXZ (Turret::isBuilding)
  int32_t isBuilding() override { return 1; }
  int32_t isRevealed() override;
  int32_t enemyRevealed();
  int32_t isVisible(Camera* camera);
  void lightOnFire(float time);
  // MC1-185's: isWeaponReady 0x0069e680, fireWeapon 0x0069ee80, updateWeaponFireChunks 0x0069eb50 (vtable +0x1d0).
  int32_t isWeaponReady() { return turretHooks.isWeaponReady != nullptr ? turretHooks.isWeaponReady(this) : 0; }
  void fireWeapon(GameObject* at) {
    if (turretHooks.fireWeapon != nullptr) turretHooks.fireWeapon(this, at);
  }
  virtual int32_t updateWeaponFireChunks(int32_t arg) {
    return turretHooks.updateWeaponFireChunks != nullptr ? turretHooks.updateWeaponFireChunks(this, arg) : 0;
  }
};
