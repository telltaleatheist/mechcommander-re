#pragma once
// object\jet: a jet's type (the original's L:\mcx\Object\jet.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

class JetType : public ObjectType {
 public:
  uint32_t soundEffectId = -1;  // +0x30
  uint32_t smokeObjectId = -1;  // +0x34
  int32_t field38 = -1;         // +0x38 (set by the constructor only)

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690960 ??_EJetType@@UAEPAXI@Z (JetType::`vector deleting destructor')
  ~JetType() override { JetType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x00672980 ?destroy@JetType@@UAEXXZ (JetType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  // MCX.EXE 2.99.7.2601 @ 0x00672a50 ?handleCollision@JetType@@UAEHPAVGameObject@@0@Z (JetType::handleCollision)
  int32_t handleCollision(GameObject*, GameObject*) override { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00672a60 ?handleDestruction@JetType@@UAEHPAVGameObject@@0@Z (JetType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
