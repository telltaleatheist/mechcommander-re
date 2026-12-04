#pragma once
// object\laser: a laser beam or PPC bolt and its type (the original's L:\mcx\Object\Laser.cpp). docs/shots.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"
#include "Object/objwtch.h"
#include "Object/wchunk.h"

class LaserType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006903e0 ?init@LaserType@@QAEXXZ (LaserType::init)
  // The constructor's values: the members' initial values below.
  uint8_t pixelWidth = 0;         // +0x30
  uint8_t numStages = 0;          // +0x31 the beam's stages: FLaser0.. then ELaser0..
  float* stageDuration = nullptr; // +0x34 objectTypeCache, 2 x numStages (the FLasers' then the ELasers')
  uint8_t* stageCool = nullptr;   // +0x38 likewise
  uint8_t* stageHot = nullptr;    // +0x3c likewise
  uint32_t dmgLevel = 0;          // +0x40
  uint32_t soundEffectId = 0;     // +0x44 (unset by the constructor)
  uint32_t hitEffect = -1;        // +0x48 LaserHitEffect, a type read and kept with it
  uint32_t missEffect = -1;       // +0x4c LaserMissEffect, likewise
  uint8_t* effectShape = nullptr; // +0x50 LaserEffectShape's shape file (PPCs), in objectTypeCache
  uint32_t numPPCFrames = 0;      // +0x54
  uint32_t lPPC = 0;              // +0x58
  uint32_t tPPC = 0;              // +0x5c
  uint32_t rPPC = 0;              // +0x60
  uint32_t bPPC = 0;              // +0x64
  uint32_t hitPPC = 0;            // +0x68
  float lengthPPC = 0;            // +0x6c
  float animPPC = 0;              // +0x70

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690440 ??_ELaserType@@UAEPAXI@Z (LaserType::`vector deleting destructor')
  ~LaserType() override { LaserType::destroy(); }
  void destroy() override;
  GameObject* createInstance() override;
  // MCX.EXE 2.99.7.2601 @ 0x00673750 ?handleCollision@LaserType@@UAEHPAVGameObject@@0@Z (LaserType::handleCollision)
  int32_t handleCollision(GameObject*, GameObject*) override { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00673760 ?handleDestruction@LaserType@@UAEHPAVGameObject@@0@Z (LaserType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};

// ---- Laser: 0xd4 bytes, vtable 0x0077e8fc. Class 0xe. In weaponList (an element's or turret's fireWeapon). A beam
// (its type's stages of colors, numStages > 0) or, when its type has a LaserEffectShape, a PPC's bolt (that shape's
// frames drawn as a picture stretched from owner to target).
class Laser : public BigGameObject {
 public:
  uint8_t stage = 0xff;                 // +0x84 the beam's stage, 0xff before its first update
  float timer = 0;                      // +0x88 the stage's time left
  uint32_t cool = 0;                    // +0x8c the stage's StageCool (the color drawn)
  uint32_t hot = 0;                     // +0x90 the stage's StageHot (only compared with cool)
  BaseObjectWatcher owner;              // +0x94 what fired it
  uint32_t ownerHotSpot = 0;            // +0x98 the owner's hot spot it starts from (and aims at its target's)
  BaseObjectWatcher target;             // +0x9c what it hits, or none (then targetPosition)
  int32_t fieldA0 = 0;                  // +0xa0 set to 0, never read
  vector_3d* targetPosition = nullptr;  // +0xa4 where it ends (made when first set)
  _WeaponShotInfo shot;                 // +0xa8 the shot it hits its target with
  int32_t effectMade = 0;               // +0xbc its hit (or miss) effect made
  int32_t frame = 0;                    // +0xc0 PPC: its shape's frame
  float animTimer = 0;                  // +0xc4 PPC: AnimPPC, counted down and restarted (nothing else)
  float frameTimer = 0;                 // +0xc8 PPC: LengthPPC, counted down to the next frame
  int32_t justCreated = 1;              // +0xcc its first update still to run
  int32_t hitDealt = 0;                 // +0xd0 its shot dealt (or, on a multiplayer client, passed)

  Laser() { objectClass = 0xe; }
  // MCX.EXE 2.99.7.2601 @ 0x00673160 ??_ELaser@@UAEPAXI@Z (Laser's vector deleting destructor)
  ~Laser() override {
    Laser::destroy();
    target.free();
    owner.free();
  }

  int32_t init(ObjectType* type) override;
  void init() override;
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00673150 ?kill@Laser@@UAEJXZ (Laser::kill)
  int32_t kill() override { return 0; }
  int32_t update() override;
  void render() override;

  void setTargetPosition(vector_3d position);
  void connect(GameObject* newOwner, vector_3d position, _WeaponShotInfo* info, int32_t hotSpot);

 private:
  void startStage(int32_t base, uint32_t at);
  void dealHit();
};

// The PPC bolts' picture: one buffer for every PPC, with its pane and window, made in systemHeap at the first PPC
// drawn and sized by its type's LPPC..BPPC. The pane and window are the original's 20-byte blocks (their pointers as
// the heap's addresses).
// MCX.EXE 2.99.7.2601 @ 0x007de52c ?laserEffectBuffer@@3PAEA
extern uint8_t* laserEffectBuffer;
// MCX.EXE 2.99.7.2601 @ 0x007de530 ?laserPane@@3PAU_pane@@A
extern uint8_t* laserPane;
// MCX.EXE 2.99.7.2601 @ 0x007de534 ?laserWindow@@3PAU_window@@A
extern uint8_t* laserWindow;
