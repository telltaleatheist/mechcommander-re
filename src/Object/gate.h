#pragma once
// object\gate: a gate's type (the original's L:\mcx\Object\gate.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

class GateType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00690b10 ?init@GateType@@QAEXXZ (GateType::init)
  // The constructor's values: the members' initial values below.
  uint32_t dmgLevel = 0;          // +0x30
  uint32_t blownEffectId = -1;    // +0x34
  uint32_t normalEffectId = -1;   // +0x38
  uint32_t damageEffectId = -1;   // +0x3c
  int32_t field40 = 0;            // +0x40 (set by the constructor only)
  int32_t basePixelOffsetX = 0;   // +0x44 (unset by the constructor)
  int32_t basePixelOffsetY = 0;   // +0x48 (unset by the constructor)
  float explosionDamage = 0;      // +0x4c
  float explosionRadius = 0;      // +0x50
  float openRadius = 0;           // +0x54 (unset by the constructor)
  float littleExtent = 0;         // +0x58 20 when not given (unset by the constructor)
  int32_t buildingName = 0;       // +0x5c a text id, 165 when not given
  int32_t blocksLineOfFire = 0;   // +0x60 (unset by the constructor)

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690b50 ??_EGateType@@UAEPAXI@Z (GateType::`vector deleting destructor')
  ~GateType() override { GateType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x00665a00 ?destroy@GateType@@UAEXXZ (GateType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x00665cf0 ?handleDestruction@GateType@@UAEHPAVGameObject@@0@Z (GateType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
