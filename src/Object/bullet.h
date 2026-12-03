#pragma once
// object\bullet: a bullet's type (the original's L:\mcx\Object\bullet.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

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
