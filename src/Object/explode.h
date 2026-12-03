#pragma once
// object\explode: an explosion's type (the original's L:\mcx\Object\explode.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

class ExplosionType : public ObjectType {
 public:
  uint32_t dmgLevel = 0;         // +0x30
  uint32_t soundEffectId = -1;   // +0x34
  uint32_t lightObjectId = 0;    // +0x38 -1 when not given (unset by the constructor)
  int32_t explosionRadius = 0;   // +0x3c read as a whole number
  float damageChunkSize = 0;     // +0x40 5 when not given

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690480 ??_EExplosionType@@UAEPAXI@Z (ExplosionType::`vector deleting destructor')
  ~ExplosionType() override { ExplosionType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x0065f8e0 ?destroy@ExplosionType@@UAEXXZ (ExplosionType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x0065fd50 ?handleDestruction@ExplosionType@@UAEHPAVGameObject@@0@Z (ExplosionType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
