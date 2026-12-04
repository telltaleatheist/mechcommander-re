#pragma once
// object\bullet: a bullet (an autocannon's or machine gun's round, a missile) and its type (the original's
// L:\mcx\Object\bullet.cpp). docs/shots.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"
#include "Object/wchunk.h"

class ArmAppearance;
class Smoke;

class BulletType : public ObjectType {
 public:
  uint32_t soundEffectId = -1;  // +0x30
  uint32_t hitEffect = -1;      // +0x34 BulletHitEffect, a type read and kept with it
  uint32_t missEffect = -1;     // +0x38 BulletMissEffect, likewise
  uint32_t smokeObjectId = -1;  // +0x3c likewise
  uint32_t lightObjectId = 0;   // +0x40 -1 when not given (unset by the constructor)
  float velocity = 0;           // +0x44 (unset by the constructor)
  float closeDistance = 0;      // +0x48 (unset by the constructor)

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x006906c0 ??_EBulletType@@UAEPAXI@Z (BulletType::`vector deleting destructor')
  ~BulletType() override { BulletType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x006552e0 ?destroy@BulletType@@UAEXXZ (BulletType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  // MCX.EXE 2.99.7.2601 @ 0x00655440 ?handleCollision@BulletType@@UAEHPAVGameObject@@0@Z (BulletType::handleCollision)
  int32_t handleCollision(GameObject*, GameObject*) override { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00655450 ?handleDestruction@BulletType@@UAEHPAVGameObject@@0@Z (BulletType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};

// ---- Bullet: 0x124 bytes, vtable 0x0077cfa0. Class 0x12. In weaponList (an element's or turret's fireWeapon).
class Bullet : public BigGameObject {
 public:
  int32_t justCreated = 1;                // +0x84 its first update still to run
  GameObject* owner = nullptr;            // +0x88 what fired it
  uint32_t ownerHotSpot = 0;              // +0x8c the owner's hot spot it starts from (and aims at its target's)
  GameObject* target = nullptr;           // +0x90 what it flies at, or none (then targetPosition)
  uint32_t targetHotSpot = 0;             // +0x94 where its hit effect goes on the target (a turret sets it)
  vector_3d* targetPosition = nullptr;    // +0x98 where it flies (made when first set)
  float closest = 0;                      // +0x9c its least squared distance across the ground so far
  ArmAppearance* appearance = nullptr;    // +0xa0
  int32_t numShots = 0;                   // +0xa4 the shots it hits its target with (up to 5)
  _WeaponShotInfo shots[5];               // +0xa8
  GameObject* smoke = nullptr;            // +0x10c its type's smoke trail, or none
  vector_3d flight{};                     // +0x110 where it is (its position is its owner's hot spot)
  GameObject* light = nullptr;            // +0x11c its type's light, or none
  int32_t depth = 0;                      // +0x120 its appearance's draw depth

  Bullet() { objectClass = 0x12; }
  // MCX.EXE 2.99.7.2601 @ 0x00655290 ??_EBullet@@UAEPAXI@Z (Bullet's vector deleting destructor)
  ~Bullet() override { Bullet::destroy(); }

  int32_t init(ObjectType* type) override;
  // MCX.EXE 2.99.7.2601 @ 0x00655260 ?init@Bullet@@UAEXXZ (Bullet::init)
  void init() override {}
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00655270 ?kill@Bullet@@UAEJXZ (Bullet::kill)
  int32_t kill() override { return 0; }
  int32_t update() override;
  void render() override;
  // MCX.EXE 2.99.7.2601 @ 0x00655280 ?getAppearancePtr@Bullet@@UAEPAVAppearance@@XZ (Bullet::getAppearancePtr)
  virtual void* getAppearancePtr() { return nullptr; }  // +0x1d0

  int32_t isVisible();
  // MCX.EXE 2.99.7.2601 @ 0x00655d20 ?setOwner@Bullet@@QAEXPAVBaseObject@@@Z (Bullet::setOwner)
  void setOwner(GameObject* newOwner) { owner = newOwner; }
  // MCX.EXE 2.99.7.2601 @ 0x00655d30 ?setTarget@Bullet@@QAEXPAVBaseObject@@@Z (Bullet::setTarget)
  void setTarget(GameObject* newTarget) { target = newTarget; }
  void setTargetPosition(vector_3d position);
  // MCX.EXE 2.99.7.2601 @ 0x0065f6e0 ?connect@Bullet@@QAEXPAVGameObject@@Vvector_3d@@J@Z (Bullet::connect)
  void connect(GameObject* newOwner, vector_3d position, int32_t hotSpot) {
    owner = newOwner;
    ownerHotSpot = uint32_t(hotSpot);
    setTargetPosition(position);
  }
};

// The shots' shared steps (Bullet's and ProjectileLaser's update, inline in each).
namespace shots {

// The draw depth of a shot fired by owner: -150, or 150 when a mech (class 2) faces more than 90 degrees from
// UnitX, which puts the shot behind it. acos is the C runtime's (Bullet) or frame_of_ref::my_acos (ProjectileLaser),
// the same function after the same clamp.
int32_t depthFor(GameObject* owner);

// handleWeaponHit for each shot: 0 single-player, 1 on a multiplayer server; none on a client.
void hit(GameObject* target, _WeaponShotInfo* shots, int32_t count);

// A miss on the ground at position: a crater of craterType when the shot is on the map's lists (inList), and a
// mine on its tile set off (its explosion made, both mine fields marked).
void groundHit(vector_3d& position, int32_t craterType, bool inList);

}  // namespace shots
