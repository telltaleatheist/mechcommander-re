#pragma once
// Pop-up appearances, gates and pop-up turrets (the original's L:\mcx\sprite\puactor.cpp and sprite\puactor.h): six states, each part's
// frames a turn of NumRotations. The appearances themselves are MC1-48's. docs/appearance.md.
#include <cstdint>

#include "Appear/appear.h"
#include "Appear/apprtype.h"
#include "sprite/gvactor.h"
#include "sprite/heaptable.h"

using PUActorData = GVActorData;  // the same 0x14 bytes, not cleared either

class PUAppearanceType : public AppearanceType {
 public:
  PUActorData* states = nullptr;  // +0x2c 6 of them (0x78 bytes), in the data heap
  HeapTable<Shape> shapes;        // +0x30 a frame for each packet of the shape packet
  uint8_t scaled = 0;             // +0x34 the half size frames follow each state's full size ones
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

// A pop-up appearance (0x78 bytes; a gate's or a turret's look): one part, turned to the object's facing in its
// state's steps, opening (1), open (2), closing (3) and shut (0) by setCombatMode, 4 or 5 when destroyed.
// docs/appearance.md, "PU appearances".
class PUAppearance : public Appearance {
 public:
  PUAppearanceType* type = nullptr;  // +0x38
  Shape* currentShape = nullptr;     // +0x3c the frame render last drew
  int32_t currentFrame = -1;         // +0x40 the animation's step (-1 until the first update)
  int32_t field44 = 0;               // +0x44 init's 0, not read
  int32_t field48 = 0;               // +0x48 init's 0, not read
  float time = 0;                    // +0x4c seconds in the state
  float frameRate = 15.0f;           // +0x50 the state's (getShape sets it)
  int32_t frameCount = 0;            // +0x54 the steps so far (time times the rate, floored)
  int32_t state = 0;                 // +0x58 a PUActorState: 0 shut, 1 opening, 2 open, 3 closing, 4 and 5 destroyed
  float facing = 0;                  // +0x5c degrees, as last drawn (rounded to the state's steps)
  // +0x60 the recolor table's index: nothing writes it, so render reads it from the heap block (staleIndex).
  // docs/appearance.md, "A pop-up's tint".
  uint8_t* hazeTable = nullptr;      // +0x64 a gate's render puts its haze here; nothing reads it
  float shapeLeft = -25.0f;          // +0x68 the frame's corner from its hot spot, and its size (recalcBounds)
  float shapeTop = -25.0f;           // +0x6c
  float shapeWidth = 50.0f;          // +0x70
  float shapeHeight = 50.0f;         // +0x74

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x78); }
  // The constructor (inline in Gate::init at 0x00667070 and Turret::init at 0x006a1415): the base's fields cleared,
  // then init(0, 0). The object then calls init with its type.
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

  // The word at +0x60 of the appearance's heap block, as the original reads it (the port's object doesn't hold it).
  int32_t staleIndex() const;
  // The recolor table render draws with for that index: fade table (index + 2 * numBitmapHazeLevels), or none.
  static uint8_t* recolorTable(int32_t index);
};
