#pragma once
// object\debris: a falling piece's type (the original's L:\mcx\Object\debris.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

class DebrisType : public ObjectType {
 public:
  float armFallYaw = 0;        // +0x30
  float armFallYawRange = 0;   // +0x34
  float armFallVelMag = 0;     // +0x38
  float armFallVelRange = 0;   // +0x3c
  float armFallDecelRate = 0;  // +0x40

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690740 ??_EDebrisType@@UAEPAXI@Z (DebrisType::`vector deleting destructor')
  ~DebrisType() override { DebrisType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x00659d70 ?destroy@DebrisType@@UAEXXZ (DebrisType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  // MCX.EXE 2.99.7.2601 @ 0x00659ed0 ?handleCollision@DebrisType@@UAEHPAVGameObject@@0@Z (DebrisType::handleCollision)
  int32_t handleCollision(GameObject*, GameObject*) override { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00659ee0 ?handleDestruction@DebrisType@@UAEHPAVGameObject@@0@Z (DebrisType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
