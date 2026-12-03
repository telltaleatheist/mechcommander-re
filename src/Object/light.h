#pragma once
// object\light: a light's type (the original's L:\mcx\Object\light.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

class LightType : public ObjectType {
 public:
  int32_t oneShotFlag = 0;    // +0x30 (unset by the constructor)
  float altitudeOffset = 0;   // +0x34 (unset by the constructor)

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690b90 ??_ELightType@@UAEPAXI@Z (LightType::`vector deleting destructor')
  ~LightType() override { LightType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x00674720 ?destroy@LightType@@UAEXXZ (LightType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  // MCX.EXE 2.99.7.2601 @ 0x00674810 ?handleCollision@LightType@@UAEHPAVGameObject@@0@Z (LightType::handleCollision)
  int32_t handleCollision(GameObject*, GameObject*) override { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00674820 ?handleDestruction@LightType@@UAEHPAVGameObject@@0@Z (LightType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
