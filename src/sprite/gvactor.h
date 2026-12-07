#pragma once
#include <cstdint>

#include "Appear/appear.h"
#include "Appear/apprtype.h"
#include "sprite/heaptable.h"

struct GVActorData {
  uint32_t state;        // +0x00
  uint8_t numRotations;  // +0x04
  uint8_t slack[3];      // +0x05
  uint32_t numFrames;    // +0x08
  uint32_t basePacket;   // +0x0c
  float frameRate;       // +0x10
};
static_assert(sizeof(GVActorData) == 0x14);

class GVAppearanceType : public AppearanceType {
 public:
  GVActorData* states = nullptr;  // +0x2c
  HeapTable<Shape> shapes;        // +0x30
  uint32_t numParts = 0;          // +0x34
  float turretOffset = 0;         // +0x38
  uint32_t numShapes = 0;         // +0x3c
  int32_t fourStates = 0;         // +0x40

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x44); }
  ~GVAppearanceType() override { GVAppearanceType::destroy(); }

  int32_t init(PacketFile* file, uint32_t size, int32_t keepIt) override;
  void destroy() override;
  void removeShape(Shape* shape) override;
  HeapTable<Shape>* frameTable() override { return &shapes; }

  int32_t loadIniFile(PacketFile* file, uint32_t size);
  Shape* getShape(int32_t state, int32_t rotation, int32_t part, float& frameRate);
};

class GVAppearance : public Appearance {
 public:
  GVAppearanceType* type = nullptr;  // +0x38
  Shape* partShapes[2] = {};         // +0x3c
  int32_t partFrames[2] = {-1, -1};  // +0x44
  int32_t field4c[2] = {};           // +0x4c
  int32_t partOrder[2] = {};         // +0x54
  uint32_t numParts = 0;             // +0x5c
  float turretOffset = 0;            // +0x60
  int32_t field64 = 0;               // +0x64
  float time = 0;                    // +0x68
  float frameRate = 15.0f;           // +0x6c
  int32_t frameCount = 0;            // +0x70
  int32_t state = 0;                 // +0x74
  float bodyFacing = 0;              // +0x78
  float turretFacing = 0;            // +0x7c
  int32_t paletteIndex = -1;         // +0x80
  uint8_t* hazeTable = nullptr;      // +0x84 a turret's render puts its haze table here (artillery and train cars clear it)
  float shapeLeft = -25.0f;          // +0x88
  float shapeTop = -25.0f;           // +0x8c
  float shapeWidth = 50.0f;          // +0x90
  float shapeHeight = 50.0f;         // +0x94

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x98); }
  // inline in CameraDrone::init 0x00650f06
  GVAppearance() { GVAppearance::init(nullptr, nullptr); }
  // MCX.EXE 2.99.7.2601 @ 0x006511e0 ??_EGVAppearance@@UAEPAXI@Z (GVAppearance's deleting destructor)
  ~GVAppearance() override { GVAppearance::destroy(); }

  // vtable 0x0077cae0
  // MCX.EXE 2.99.7.2601 @ 0x0063b6e0 ?init@GVAppearance@@UAEJPAVAppearanceType@@PAVGameObject@@@Z
  int32_t init(AppearanceType* type, GameObject* obj) override;
  // MCX.EXE 2.99.7.2601 @ 0x0063c110 ?destroy@GVAppearance@@UAEXXZ (GVAppearance::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0063c010 ?update@GVAppearance@@UAEJXZ (GVAppearance::update)
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x0063b9e0 ?render@GVAppearance@@UAEJJ@Z (GVAppearance::render)
  int32_t render(int32_t depth) override;
  // MCX.EXE 2.99.7.2601 @ 0x006511b0 ?getAppearanceType@GVAppearance@@UAEPAVAppearanceType@@XZ
  AppearanceType* getAppearanceType() override { return type; }
  // MCX.EXE 2.99.7.2601 @ 0x0063c170 ?drawBars@GVAppearance@@UAEXXZ (GVAppearance::drawBars)
  void drawBars() override;
  // MCX.EXE 2.99.7.2601 @ 0x0063b780 ?recalcBounds@GVAppearance@@UAEHPAVCamera@@@Z (GVAppearance::recalcBounds)
  int32_t recalcBounds(Camera* camera) override;
  // MCX.EXE 2.99.7.2601 @ 0x006511c0 ?setTypeId@GVAppearance@@UAEXW4GVActorState@@@Z (GVAppearance::setTypeId)
  virtual void setTypeId(int32_t state);

  // MCX.EXE 2.99.7.2601 @ 0x0063c130 ?stateExists@GVAppearance@@QAEJW4GVActorState@@@Z (GVAppearance::stateExists)
  int32_t stateExists(int32_t state);
};
