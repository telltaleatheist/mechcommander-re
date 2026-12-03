#pragma once
// object\train: a train car's type (the original's L:\mcx\Object\train.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

class TrainCarType : public ObjectType {
 public:
  int32_t name = 0;                   // +0x30 a text id
  uint8_t explosionChance = 0;        // +0x34 "Explosion Chance"
  uint8_t explosionDamage = 0;        // +0x35 "Explosion Damage"
  uint8_t velocityMultiplier = 0;     // +0x36 "Velocity Multiplier"
  float topSpeed = 0;                 // +0x38
  float acceleration = 0;             // +0x3c
  float deceleration = 0;             // +0x40
  int32_t damage = 0;                 // +0x44
  int32_t field48 = -1;               // +0x48 (set by the constructor only)
  float tonnageClass = -1.0f;         // +0x4c

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690a40 ??_ETrainCarType@@UAEPAXI@Z (TrainCarType::`vector deleting destructor')
  ~TrainCarType() override { TrainCarType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x0069a360 ?destroy@TrainCarType@@UAEXXZ (TrainCarType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  int32_t handleDestruction(GameObject* collidee, GameObject* collider) override;
};
