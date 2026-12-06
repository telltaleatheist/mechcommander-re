#pragma once
#include <cstdint>

#include "Appear/appear.h"
#include "Appear/apprtype.h"
#include "sprite/heaptable.h"

struct ActorData {
  uint32_t state;         // +0x00
  uint8_t symmetrical;    // +0x04
  uint8_t numRotations;   // +0x05
  uint8_t subState;       // +0x06
  uint8_t loop;           // +0x07
  uint32_t numFrames;     // +0x08
  uint32_t basePacket;    // +0x0c
  float frameRate;        // +0x10
};
static_assert(sizeof(ActorData) == 0x14);

class VFXAppearanceType : public AppearanceType {
 public:
  ActorData* states = nullptr;      // +0x2c
  ActorData* subStates = nullptr;   // +0x30
  HeapTable<Shape> shapes;          // +0x34
  uint8_t numStates = 0;            // +0x38
  uint8_t scaled = 0;               // +0x39
  int16_t numShapes = 0;            // +0x3a
  int32_t delta = 0;                // +0x3c

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x40); }
  ~VFXAppearanceType() override { VFXAppearanceType::destroy(); }

  int32_t init(PacketFile* file, uint32_t size, int32_t keepIt) override;
  void destroy() override;
  void removeShape(Shape* shape) override;
  HeapTable<Shape>* frameTable() override { return &shapes; }

  int32_t loadIniFile(PacketFile* file, uint32_t size);
  Shape* getShape(int32_t state, uint8_t subState, int32_t rotation, int32_t unused, float& frameRate,
                  int32_t& flip);
};

class VFXAppearance : public Appearance {
 public:
  VFXAppearanceType* type = nullptr;  // +0x38
  Shape* currentShape = nullptr;      // +0x3c
  int32_t currentFrame = -1;          // +0x40
  int32_t field44 = 0;                // +0x44
  int32_t field48 = 0;                // +0x48
  float time = 0;                     // +0x4c
  float framesAdvanced = 0;           // +0x50
  int32_t frameCount = 0;             // +0x54
  int32_t loopStart = -1;             // +0x58
  int32_t loopEnd = -1;               // +0x5c
  int32_t state = 0;                  // +0x60
  uint8_t subState = 0xff;            // +0x64
  uint8_t* table = nullptr;           // +0x68
  int32_t damageSet = 0;              // +0x6c
  int32_t changed = 0;                // +0x70
  float shapeLeft = -15.0f;           // +0x74
  float shapeTop = -15.0f;            // +0x78
  float shapeWidth = 15.0f;           // +0x7c
  float shapeHeight = 15.0f;          // +0x80

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x84); }
  // inline in Explosion::init 0x00660331
  VFXAppearance() { VFXAppearance::init(nullptr, nullptr); }
  // MCX.EXE 2.99.7.2601 @ 0x00653170 ??_EVFXAppearance@@UAEPAXI@Z (VFXAppearance's deleting destructor)
  ~VFXAppearance() override { VFXAppearance::destroy(); }

  // vtable 0x0077cd8c
  // MCX.EXE 2.99.7.2601 @ 0x006386d0 ?init@VFXAppearance@@UAEJPAVAppearanceType@@PAVGameObject@@@Z
  int32_t init(AppearanceType* type, GameObject* obj) override;
  // MCX.EXE 2.99.7.2601 @ 0x00638ff0 ?destroy@VFXAppearance@@UAEXXZ (VFXAppearance::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00638e50 ?update@VFXAppearance@@UAEJXZ (VFXAppearance::update)
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x00638980 ?render@VFXAppearance@@UAEJJ@Z (VFXAppearance::render)
  int32_t render(int32_t depth) override;
  // MCX.EXE 2.99.7.2601 @ 0x00653100 ?getAppearanceType@VFXAppearance@@UAEPAVAppearanceType@@XZ
  AppearanceType* getAppearanceType() override { return type; }
  // MCX.EXE 2.99.7.2601 @ 0x00639040 ?drawBars@VFXAppearance@@UAEXXZ (VFXAppearance::drawBars)
  void drawBars() override;
  // MCX.EXE 2.99.7.2601 @ 0x00638750 ?recalcBounds@VFXAppearance@@UAEHPAVCamera@@@Z (VFXAppearance::recalcBounds)
  int32_t recalcBounds(Camera* camera) override;
  // MCX.EXE 2.99.7.2601 @ 0x00653110 ?setTypeId@VFXAppearance@@UAEXW4ActorState@@E@Z (VFXAppearance::setTypeId)
  virtual void setTypeId(int32_t state, uint8_t subState);
  // MCX.EXE 2.99.7.2601 @ 0x00638dc0 ?setDamageLvl@VFXAppearance@@UAEXK@Z (VFXAppearance::setDamageLvl)
  virtual void setDamageLvl(uint32_t damage);

  // MCX.EXE 2.99.7.2601 @ 0x00639010 ?stateExists@VFXAppearance@@QAEJW4ActorState@@@Z (VFXAppearance::stateExists)
  int32_t stateExists(int32_t state);

 private:
  const ActorData& animation() const;
};
