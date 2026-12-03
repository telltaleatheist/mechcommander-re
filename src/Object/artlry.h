#pragma once
// object\artlry: an artillery strike's and a camera drone's types (the original's L:\mcx\Object\artlry.cpp, the
// types). docs/objects.md.
#include "Object/objtype.h"

class ArtilleryType : public ObjectType {
 public:
  uint8_t* shape = nullptr;            // +0x30 ArtillerySpriteName's shape file, in the sprite manager's shape RAM
  uint32_t frameCount = 0;             // +0x34
  uint32_t startFrame = 0;             // +0x38
  float frameRate = 0;                 // +0x3c
  float nominalTimeToImpact = 0;       // +0x40
  float nominalTimeToLaunch = 0;       // +0x44 impact time - 10 when not given
  float nominalDamage = 0;             // +0x48
  float nominalMajorRange = 0;         // +0x4c
  float nominalMajorHits = 0;          // +0x50
  float nominalMinorRange = 0;         // +0x54
  float nominalMinorHits = 0;          // +0x58
  float nominalSensorTime = 0;         // +0x5c
  float nominalSensorRange = 0;        // +0x60
  float fontScale = 0;                 // +0x64
  float fontXOffset = 0;               // +0x68
  float fontYOffset = 0;               // +0x6c
  uint32_t fontColor = 0;              // +0x70
  int32_t numExplosions = 0;           // +0x74 only with damage
  float* explosionOffsetX = nullptr;   // +0x78 systemHeap, numExplosions each
  float* explosionOffsetY = nullptr;   // +0x7c
  float* explosionDelay = nullptr;     // +0x80
  int32_t explosionsPerExplosion = 0;  // +0x84
  int32_t explosionRandomOffsetX = 0;  // +0x88
  int32_t explosionRandomOffsetY = 0;  // +0x8c
  int32_t minArtilleryHeadRange = 0;   // +0x90 5 when not given

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690850 ??_EArtilleryType@@UAEPAXI@Z (ArtilleryType::`vector deleting destructor')
  ~ArtilleryType() override { ArtilleryType::destroy(); }
  void destroy() override;
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x0064f8f0 ?handleDestruction@ArtilleryType@@UAEHPAVGameObject@@0@Z (ArtilleryType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};

class CameraDroneType : public ObjectType {
 public:
  float maxVelocity = 0;  // +0x30 (unset by the constructor)
  int32_t maxDamage = 0;  // +0x34 (unset by the constructor)
  int32_t brValue = 0;    // +0x38 BRValue, 0 when not given (unset by the constructor)

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x006908a0 ??_ECameraDroneType@@UAEPAXI@Z (CameraDroneType::`vector deleting destructor')
  ~CameraDroneType() override { CameraDroneType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x00650e80 ?destroy@CameraDroneType@@UAEXXZ (CameraDroneType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  // MCX.EXE 2.99.7.2601 @ 0x00690890 ?handleCollision@CameraDroneType@@UAEHPAVGameObject@@0@Z (CameraDroneType::handleCollision)
  int32_t handleCollision(GameObject*, GameObject*) override { return 0; }
  int32_t handleDestruction(GameObject* collidee, GameObject* collider) override;
};
