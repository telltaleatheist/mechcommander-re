#pragma once
// object\prjlase: a projectile laser (a pulse laser's bolt) and its type (the original's L:\mcx\Object\prjlase.cpp).
// docs/shots.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"
#include "Object/wchunk.h"

class ArmAppearance;

class ProjectileLaserType : public ObjectType {
 public:
  uint32_t soundEffectId = -1;  // +0x30
  uint32_t hitEffect = -1;      // +0x34 ProjectileHitEffect, a type read and kept with it
  uint32_t missEffect = -1;     // +0x38 ProjectileMissEffect, likewise
  uint32_t smokeObjectId = 0;   // +0x3c -1 when not given (unset by the constructor)
  uint32_t lightObjectId = 0;   // +0x40 -1 when not given (unset by the constructor)
  float velocity = 0;           // +0x44 (unset by the constructor)
  float closeDistance = 0;      // +0x48 (unset by the constructor)
  uint8_t fColor[4] = {};       // +0x4c f0Color..f3Color
  uint8_t eColor[4] = {};       // +0x50 e0Color..e3Color
  float projectileLength = 0;   // +0x54
  float bulgeLength = 0;        // +0x58
  float bulgeWidth = 0;         // +0x5c

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x006909a0 ??_EProjectileLaserType@@UAEPAXI@Z (ProjectileLaserType::`vector deleting destructor')
  ~ProjectileLaserType() override { ProjectileLaserType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x006916f0 ?destroy@ProjectileLaserType@@UAEXXZ (ProjectileLaserType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  // MCX.EXE 2.99.7.2601 @ 0x00691970 ?handleCollision@ProjectileLaserType@@UAEHPAVGameObject@@0@Z (ProjectileLaserType::handleCollision)
  int32_t handleCollision(GameObject*, GameObject*) override { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00691980 ?handleDestruction@ProjectileLaserType@@UAEHPAVGameObject@@0@Z (ProjectileLaserType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};

// ---- ProjectileLaser: 0x130 bytes, vtable 0x0077f4f0. Class 0x1a. In weaponList (an element's or turret's
// fireWeapon). A bolt flying at its type's Velocity, drawn as two quads (a diamond with a bulge) from its head back.
class ProjectileLaser : public BigGameObject {
 public:
  int32_t justCreated = 1;              // +0x84 its first update still to run
  GameObject* owner = nullptr;          // +0x88 what fired it
  uint32_t ownerHotSpot = 0;            // +0x8c the owner's hot spot it starts from (and aims at its target's)
  GameObject* target = nullptr;         // +0x90 what it flies at, or none (then targetPosition)
  uint32_t targetHotSpot = 0;           // +0x94 where its hit effect goes on the target (a turret sets it)
  vector_3d* targetPosition = nullptr;  // +0x98 where it flies (made when first set)
  float closest = 0;                    // +0x9c its least squared distance across the ground so far
  ArmAppearance* appearance = nullptr;  // +0xa0
  _WeaponShotInfo shot;                 // +0xa4 the shot it hits its target with
  vector_3d head{};                     // +0xb8 its front
  vector_3d bulgeLeft{};                // +0xc4 the bulge's sides, BulgeWidth across from its middle
  vector_3d bulgeRight{};               // +0xd0
  vector_3d tail{};                     // +0xdc ProjectileLength behind the head
  vector_3d bulge{};                    // +0xe8 the bulge's middle, BulgeLength behind the head
  GameObject* smoke = nullptr;          // +0xf4 its type's smoke trail, or none
  vector_3d smokeFlight{};              // +0xf8 moved with the smoke each update, never read
  frame_of_ref frame{};                 // +0x104 its owner's, at its first update
  GameObject* light = nullptr;          // +0x128 its type's light, or none
  int32_t depth = 0;                    // +0x12c its appearance's draw depth

  ProjectileLaser() { objectClass = 0x1a; }
  // MCX.EXE 2.99.7.2601 @ 0x006916a0 ??_EProjectileLaser@@UAEPAXI@Z (ProjectileLaser's vector deleting destructor)
  ~ProjectileLaser() override { ProjectileLaser::destroy(); }

  int32_t init(ObjectType* type) override;
  // MCX.EXE 2.99.7.2601 @ 0x006915b0 ?init@ProjectileLaser@@UAEXXZ (ProjectileLaser::init)
  void init() override {}
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00691680 ?kill@ProjectileLaser@@UAEJXZ (ProjectileLaser::kill)
  int32_t kill() override { return 0; }
  int32_t update() override;
  void render() override;
  // MCX.EXE 2.99.7.2601 @ 0x006915c0 ?getFrame@ProjectileLaser@@UAE?AVframe_of_ref@@XZ (ProjectileLaser::getFrame)
  frame_of_ref getFrame() override { return frame; }
  // MCX.EXE 2.99.7.2601 @ 0x00691620 ?setFrame@ProjectileLaser@@UAEXAAVframe_of_ref@@@Z (ProjectileLaser::setFrame)
  void setFrame(const frame_of_ref& newFrame) override { frame = newFrame; }
  // MCX.EXE 2.99.7.2601 @ 0x00691690 ?getAppearancePtr@ProjectileLaser@@UAEPAVAppearance@@XZ (ProjectileLaser::getAppearancePtr)
  virtual void* getAppearancePtr() { return nullptr; }  // +0x1d0

  int32_t isVisible();
  // MCX.EXE 2.99.7.2601 @ 0x00692c60 ?setOwner@ProjectileLaser@@QAEXPAVBaseObject@@@Z (ProjectileLaser::setOwner)
  void setOwner(GameObject* newOwner) { owner = newOwner; }
  // MCX.EXE 2.99.7.2601 @ 0x00692c70 ?setTarget@ProjectileLaser@@QAEXPAVBaseObject@@@Z (ProjectileLaser::setTarget)
  void setTarget(GameObject* newTarget) { target = newTarget; }
  void setTargetPosition(vector_3d position);
  void connect(GameObject* newOwner, vector_3d position, _WeaponShotInfo* info, int32_t hotSpot);
};
