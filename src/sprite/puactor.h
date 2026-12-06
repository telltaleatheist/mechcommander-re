#pragma once
#include <cstdint>

#include "Appear/appear.h"
#include "Appear/apprtype.h"
#include "sprite/gvactor.h"
#include "sprite/heaptable.h"

using PUActorData = GVActorData;

class PUAppearanceType : public AppearanceType {
 public:
  PUActorData* states = nullptr;  // +0x2c
  HeapTable<Shape> shapes;        // +0x30
  uint8_t scaled = 0;             // +0x34
  uint32_t numShapes = 0;         // +0x38

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x3c); }
  ~PUAppearanceType() override { PUAppearanceType::destroy(); }

  int32_t init(PacketFile* file, uint32_t size, int32_t keepIt) override;
  void destroy() override;
  void removeShape(Shape* shape) override;
  HeapTable<Shape>* frameTable() override { return &shapes; }

  int32_t loadIniFile(PacketFile* file, uint32_t size);
  Shape* getShape(int32_t state, int32_t rotation, int32_t part, float& frameRate);
};

class PUAppearance : public Appearance {
 public:
  PUAppearanceType* type = nullptr;  // +0x38
  Shape* currentShape = nullptr;     // +0x3c
  int32_t currentFrame = -1;         // +0x40
  int32_t field44 = 0;               // +0x44
  int32_t field48 = 0;               // +0x48
  float time = 0;                    // +0x4c
  float frameRate = 15.0f;           // +0x50
  int32_t frameCount = 0;            // +0x54
  int32_t state = 0;                 // +0x58
  float facing = 0;                  // +0x5c
  uint8_t* hazeTable = nullptr;      // +0x64
  float shapeLeft = -25.0f;          // +0x68
  float shapeTop = -25.0f;           // +0x6c
  float shapeWidth = 50.0f;          // +0x70
  float shapeHeight = 50.0f;         // +0x74

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x78); }
  // inline in Gate::init 0x00667070
  // inline in Turret::init 0x006a1415
  PUAppearance() { PUAppearance::init(nullptr, nullptr); }
  // MCX.EXE 2.99.7.2601 @ 0x00667200 ??_EPUAppearance@@UAEPAXI@Z (PUAppearance's deleting destructor)
  ~PUAppearance() override { PUAppearance::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x00640a50 ?init@PUAppearance@@UAEJPAVAppearanceType@@PAVGameObject@@@Z
  int32_t init(AppearanceType* type, GameObject* obj) override;
  // MCX.EXE 2.99.7.2601 @ 0x006412d0 ?destroy@PUAppearance@@UAEXXZ (PUAppearance::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006411f0 ?update@PUAppearance@@UAEJXZ (PUAppearance::update)
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x00640d70 ?render@PUAppearance@@UAEJJ@Z (PUAppearance::render)
  int32_t render(int32_t depth) override;
  // MCX.EXE 2.99.7.2601 @ 0x006671d0 ?getAppearanceType@PUAppearance@@UAEPAVAppearanceType@@XZ
  AppearanceType* getAppearanceType() override { return type; }
  // MCX.EXE 2.99.7.2601 @ 0x00641320 ?drawBars@PUAppearance@@UAEXXZ (PUAppearance::drawBars)
  void drawBars() override;
  // MCX.EXE 2.99.7.2601 @ 0x00640ac0 ?recalcBounds@PUAppearance@@UAEHPAVCamera@@@Z (PUAppearance::recalcBounds)
  int32_t recalcBounds(Camera* camera) override;
  // MCX.EXE 2.99.7.2601 @ 0x006671e0 ?setTypeId@PUAppearance@@UAEXW4PUActorState@@@Z (PUAppearance::setTypeId)
  virtual void setTypeId(int32_t state);

  // MCX.EXE 2.99.7.2601 @ 0x006412f0 ?stateExists@PUAppearance@@QAEJW4PUActorState@@@Z (PUAppearance::stateExists)
  int32_t stateExists(int32_t state);
  // MCX.EXE 2.99.7.2601 @ 0x006410d0 ?setDestroyed@PUAppearance@@QAEXXZ (PUAppearance::setDestroyed)
  void setDestroyed();
  // MCX.EXE 2.99.7.2601 @ 0x006410e0 ?setCombatMode@PUAppearance@@QAEJH@Z (PUAppearance::setCombatMode)
  int32_t setCombatMode(int32_t combat);

  int32_t staleIndex() const;
  static uint8_t* recolorTable(int32_t index);
};
