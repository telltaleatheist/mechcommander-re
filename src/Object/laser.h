#pragma once
// object\laser: a laser beam's type (the original's L:\mcx\Object\Laser.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

class LaserType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006903e0 ?init@LaserType@@QAEXXZ (LaserType::init)
  // The constructor's values: the members' initial values below.
  uint8_t pixelWidth = 0;         // +0x30
  uint8_t numStages = 0;          // +0x31 the beam's stages: FLaser0.. then ELaser0..
  float* stageDuration = nullptr; // +0x34 objectTypeCache, 2 x numStages (the FLasers' then the ELasers')
  uint8_t* stageCool = nullptr;   // +0x38 likewise
  uint8_t* stageHot = nullptr;    // +0x3c likewise
  uint32_t dmgLevel = 0;          // +0x40
  uint32_t soundEffectId = 0;     // +0x44 (unset by the constructor)
  uint32_t hitEffect = -1;        // +0x48 LaserHitEffect, a type read and kept with it
  uint32_t missEffect = -1;       // +0x4c LaserMissEffect, likewise
  uint8_t* effectShape = nullptr; // +0x50 LaserEffectShape's shape file (PPCs), in objectTypeCache
  uint32_t numPPCFrames = 0;      // +0x54
  uint32_t lPPC = 0;              // +0x58
  uint32_t tPPC = 0;              // +0x5c
  uint32_t rPPC = 0;              // +0x60
  uint32_t bPPC = 0;              // +0x64
  uint32_t hitPPC = 0;            // +0x68
  float lengthPPC = 0;            // +0x6c
  float animPPC = 0;              // +0x70

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690440 ??_ELaserType@@UAEPAXI@Z (LaserType::`vector deleting destructor')
  ~LaserType() override { LaserType::destroy(); }
  void destroy() override;
  GameObject* createInstance() override;
  // MCX.EXE 2.99.7.2601 @ 0x00673750 ?handleCollision@LaserType@@UAEHPAVGameObject@@0@Z (LaserType::handleCollision)
  int32_t handleCollision(GameObject*, GameObject*) override { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00673760 ?handleDestruction@LaserType@@UAEHPAVGameObject@@0@Z (LaserType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
