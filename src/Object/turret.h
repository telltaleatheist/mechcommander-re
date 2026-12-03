#pragma once
// object\turret: a pop-up turret's type (the original's L:\mcx\Object\turret.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

class TurretType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00690a80 ?init@TurretType@@QAEXXZ (TurretType::init)
  // The constructor's values: the members' initial values below.
  uint32_t dmgLevel = 0;          // +0x30
  uint32_t dmgLevelClosed = 0;    // +0x34 its DmgLevel when not given
  uint32_t blownEffectId = -1;    // +0x38
  uint32_t normalEffectId = -1;   // +0x3c
  uint32_t damageEffectId = -1;   // +0x40
  float tonnage = 0;              // +0x44 20 when not given
  int32_t basePixelOffsetX = 0;   // +0x48 (unset by the constructor)
  int32_t basePixelOffsetY = 0;   // +0x4c (unset by the constructor)
  float explosionDamage = 0;      // +0x50
  float explosionRadius = 0;      // +0x54
  float littleExtent = 0;         // +0x58 20 when not given (unset by the constructor)
  float attackRadius = 0;         // +0x5c (unset by the constructor)
  float maxTurretYawRate = 0;     // +0x60
  int32_t weaponType = -1;        // +0x64
  int32_t pilotSkill = 0;         // +0x68
  int32_t buildingName = 0;       // +0x6c a text id, 164 when not given
  int32_t fireOffsetX = 0;        // +0x70
  int32_t fireOffsetY = 0;        // +0x74
  int32_t centerOffsetX = 0;      // +0x78
  int32_t centerOffsetY = 0;      // +0x7c

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690ad0 ??_ETurretType@@UAEPAXI@Z (TurretType::`vector deleting destructor')
  ~TurretType() override { TurretType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x0069db70 ?destroy@TurretType@@UAEXXZ (TurretType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x0069e000 ?handleDestruction@TurretType@@UAEHPAVGameObject@@0@Z (TurretType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
