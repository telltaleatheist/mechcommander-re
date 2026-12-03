#pragma once
// object\smoke: a smoke trail's type (the original's L:\mcx\Object\smoke.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

class SmokeType : public ObjectType {
 public:
  float zVelocity = 0;          // +0x30 read in meters, kept in world units
  float smokePerSecond = 0;     // +0x34
  float slowDownPercent = 0;    // +0x38
  uint32_t maxSmokeSpheres = 0; // +0x3c (unset by the constructor)
  uint8_t* shape = nullptr;     // +0x40 SmokeShape's shape file, in the smoke manager's heap
  int32_t duration = 0;         // +0x44
  float randomVelX = 0;         // +0x48
  float randomVelY = 0;         // +0x4c
  float randomVelZ = 0;         // +0x50
  float randomPosX = 0;         // +0x54
  float randomPosY = 0;         // +0x58
  float randomPosZ = 0;         // +0x5c
  int32_t hasRotation = 0;      // +0x60
  int32_t numRotations = 0;     // +0x64 read only with HasRotation (unset by the constructor)
  float frameRate = 0;          // +0x68 15 when not given (unset by the constructor)

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x006905f0 ??_ESmokeType@@UAEPAXI@Z (SmokeType::`vector deleting destructor')
  ~SmokeType() override { SmokeType::destroy(); }
  void destroy() override;
  GameObject* createInstance() override;
  // MCX.EXE 2.99.7.2601 @ 0x00693b30 ?handleCollision@SmokeType@@UAEHPAVGameObject@@0@Z (SmokeType::handleCollision)
  int32_t handleCollision(GameObject*, GameObject*) override { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00693b40 ?handleDestruction@SmokeType@@UAEHPAVGameObject@@0@Z (SmokeType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
