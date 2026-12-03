#pragma once
// object\tree: a tree's type (the original's L:\mcx\Object\tree.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

class TreeType : public ObjectType {
 public:
  uint32_t dmgLevel = 0;               // +0x30
  uint8_t* normalShadow = nullptr;     // +0x34 NormalShadow's shape file, in objectTypeCache
  uint8_t* destroyedShadow = nullptr;  // +0x38 DestroyedShadow's
  float explosionDamage = 0;           // +0x3c (unset by the constructor)
  float explosionRadius = 0;           // +0x40 (unset by the constructor)

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690810 ??_ETreeType@@UAEPAXI@Z (TreeType::`vector deleting destructor')
  ~TreeType() override { TreeType::destroy(); }
  void destroy() override;
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x0069cc20 ?handleDestruction@TreeType@@UAEHPAVGameObject@@0@Z (TreeType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};

// A shape file read whole into objectTypeCache (trees' and tree buildings' shadows): 0, or the open's error.
int32_t readTypeShape(const char* shapeName, uint8_t*& data);
