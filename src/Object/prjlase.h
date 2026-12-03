#pragma once
// object\prjlase: a projectile laser's type (the original's L:\mcx\Object\prjlase.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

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
