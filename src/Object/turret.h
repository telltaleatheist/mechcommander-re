#pragma once
// object\turret (L:\mcx\Object\turret.cpp): Turret vtable 0x0077ffe8, 0x168 bytes; docs/turrets.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"

class Appearance;
class Camera;
class WeaponFireChunk;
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
  float readyTime = 0;                    // +0x108 startWeaponRecycle: the weapon's recycle time past the scenario's
  float smokeTime = 0;                    // +0x10c the smoke's time left
  float fireTime = 0;                     // +0x110 recordWeaponFireTime: when it last fired (not set by createInstance)
  Smoke* smoke = nullptr;                 // +0x114
  int32_t field118 = 0;                   // +0x118
  int32_t rosterIndex = -1;                  // +0x11c
  int32_t numFireChunks[2] = {};          // +0x120, +0x124 the fire chunks queued (the second list is what update sends)
  uint32_t fireChunks[16] = {};           // +0x128 to +0x167 the lists' words: 8 a list, list 1 from +0x148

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
  // MCX.EXE 2.99.7.2601 @ 0x0069e680 ?isWeaponReady@Turret@@QAEHXZ (Turret::isWeaponReady)
  int32_t isWeaponReady();
  // MCX.EXE 2.99.7.2601 @ 0x0069e6b0 ?isWeaponMissile@Turret@@QAEHXZ (Turret::isWeaponMissile)
  int32_t isWeaponMissile();
  // MCX.EXE 2.99.7.2601 @ 0x0069e6e0 ?isWeaponStreak@Turret@@QAEHXZ (Turret::isWeaponStreak)
  int32_t isWeaponStreak();
  // MCX.EXE 2.99.7.2601 @ 0x0069e700 ?calcAttackChance@Turret@@QAEMPAVGameObject@@PAJ@Z (Turret::calcAttackChance)
  float calcAttackChance(GameObject* target, int32_t* rangeClass);
  // +0xe4 MCX.EXE 2.99.7.2601 @ 0x0069e850 ?lineOfFire@Turret@@UAEHPAVGameObject@@@Z (Turret::lineOfFire)
  int32_t lineOfFire(GameObject* target) override;
  // MCX.EXE 2.99.7.2601 @ 0x0069e990 ?recordWeaponFireTime@Turret@@QAEXXZ (Turret::recordWeaponFireTime)
  void recordWeaponFireTime();
  // MCX.EXE 2.99.7.2601 @ 0x0069e9a0 ?startWeaponRecycle@Turret@@QAEXXZ (Turret::startWeaponRecycle)
  void startWeaponRecycle();
  // MCX.EXE 2.99.7.2601 @ 0x0069e9d0 ?clearWeaponFireChunks@Turret@@QAEJJ@Z (Turret::clearWeaponFireChunks)
  int32_t clearWeaponFireChunks(int32_t which);
  // MCX.EXE 2.99.7.2601 @ 0x0069e9f0 ?addWeaponFireChunk@Turret@@QAEJJPAVWeaponFireChunk@@@Z (Turret::addWeaponFireChunk)
  int32_t addWeaponFireChunk(int32_t which, WeaponFireChunk* chunk);
  // MCX.EXE 2.99.7.2601 @ 0x0069ea50 ?addWeaponFireChunks@Turret@@QAEJJPAKJ@Z (Turret::addWeaponFireChunks)
  int32_t addWeaponFireChunks(int32_t which, uint32_t* words, int32_t count);
  // MCX.EXE 2.99.7.2601 @ 0x0069eb20 ?grabWeaponFireChunks@Turret@@QAEJJPAK@Z (Turret::grabWeaponFireChunks)
  int32_t grabWeaponFireChunks(int32_t which, uint32_t* words);
  // +0x1d0 MCX.EXE 2.99.7.2601 @ 0x0069eb50 ?updateWeaponFireChunks@Turret@@UAEJJ@Z (Turret::updateWeaponFireChunks)
  virtual int32_t updateWeaponFireChunks(int32_t which);
  // MCX.EXE 2.99.7.2601 @ 0x0069ee80 ?fireWeapon@Turret@@QAEXPAVGameObject@@@Z (Turret::fireWeapon)
  void fireWeapon(GameObject* target);
  // MCX.EXE 2.99.7.2601 @ 0x0069ff30 ?handleWeaponFire@Turret@@QAEJJPAVGameObject@@PAVvector_3d@@HMJJJJ@Z (Turret::handleWeaponFire)
  int32_t handleWeaponFire(int32_t weapon, GameObject* target, vector_3d* targetPoint, int hit, float entryAngle,
                           int32_t numMissiles, int32_t numMissilesHit, int32_t numAntiMissiles, int32_t hitLocation);
};
