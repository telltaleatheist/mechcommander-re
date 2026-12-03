#pragma once
// object\fire: a fire's type (the original's L:\mcx\Object\fire.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

class FireType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00690780 ?init@FireType@@QAEXXZ (FireType::init)
  // The constructor's values: the members' initial values below.
  uint32_t dmgLevel = 0;               // +0x30
  uint32_t soundEffectId = -1;         // +0x34
  uint32_t lightObjectId = 0;          // +0x38 -1 when not given (unset by the constructor)
  uint32_t startLoopFrame = 0;         // +0x3c (unset by the constructor)
  uint32_t endLoopFrame = 0;           // +0x40 (unset by the constructor)
  uint32_t numLoops = 0;               // +0x44 (unset by the constructor)
  float maxExtentRadius = 0;           // +0x48
  float timeToMaxExtent = 0;           // +0x4c
  int32_t totalFireShapes = 1;         // +0x50
  float* fireOffsetX = nullptr;        // +0x54 systemHeap, totalFireShapes each
  float* fireOffsetY = nullptr;        // +0x58
  float* fireDelay = nullptr;          // +0x5c
  int32_t* fireRandomOffsetX = nullptr;// +0x60
  int32_t* fireRandomOffsetY = nullptr;// +0x64
  int32_t* fireRandomDelay = nullptr;  // +0x68

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x006907d0 ??_EFireType@@UAEPAXI@Z (FireType::`vector deleting destructor')
  ~FireType() override { FireType::destroy(); }
  void destroy() override;
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x00660c40 ?handleDestruction@FireType@@UAEHPAVGameObject@@0@Z (FireType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
