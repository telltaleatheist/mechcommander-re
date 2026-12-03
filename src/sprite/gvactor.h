#pragma once
// Ground vehicle appearances: a body and a turret, each turning (the original's L:\mcx\sprite\Gvactor.cpp and
// sprite\gvactor.h). The appearances themselves are MC1-48's. docs/appearance.md.
#include <cstdint>

#include "Appear/appear.h"
#include "Appear/apprtype.h"
#include "sprite/heaptable.h"

// One state's animation (0x14 bytes, in the data heap, not cleared: bytes 5-7 are what the heap held).
struct GVActorData {
  uint32_t state;        // +0x00 the FIT's State
  uint8_t numRotations;  // +0x04
  uint8_t slack[3];      // +0x05
  uint32_t numFrames;    // +0x08
  uint32_t basePacket;   // +0x0c
  float frameRate;       // +0x10
};
static_assert(sizeof(GVActorData) == 0x14);

class GVAppearanceType : public AppearanceType {
 public:
  GVActorData* states = nullptr;  // +0x2c 4 of them (0x50 bytes), in the data heap
  HeapTable<Shape> shapes;        // +0x30 a frame for each packet of the shape packet
  uint32_t numParts = 0;          // +0x34 the FIT's NumParts (the body, the turret)
  float turretOffset = 0;         // +0x38 the FIT's TurretOffset
  uint32_t numShapes = 0;         // +0x3c
  int32_t fourStates = 0;         // +0x40 NumStates is 4 (else 3)

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x44); }
  ~GVAppearanceType() override { GVAppearanceType::destroy(); }

  int32_t init(PacketFile* file, uint32_t size, int32_t keepIt) override;
  void destroy() override;
  void removeShape(Shape* shape) override;
  HeapTable<Shape>* frameTable() override { return &shapes; }

  int32_t loadIniFile(PacketFile* file, uint32_t size);
  Shape* getShape(int32_t state, int32_t rotation, int32_t part, float& frameRate);
};

// A ground vehicle's appearance (0x98 bytes): a vehicle, a train car, a turret or the camera drone, drawn as a body
// and (with two parts) a turret, each turned to its own facing. docs/appearance.md, "GV appearances".
class GVAppearance : public Appearance {
 public:
  GVAppearanceType* type = nullptr;  // +0x38
  Shape* partShapes[2] = {};         // +0x3c the body's frame and the turret's, as render last chose them
  int32_t partFrames[2] = {-1, -1};  // +0x44 each part's animation step (-1 until the first update)
  int32_t field4c[2] = {};           // +0x4c init's 0, not read
  int32_t partOrder[2] = {};         // +0x54 render's: the parts in the order drawn (0, then 1)
  uint32_t numParts = 0;             // +0x5c the type's
  float turretOffset = 0;            // +0x60 the type's: how far the turret sits from the body's hot spot
  int32_t field64 = 0;               // +0x64 init's 0, not read
  float time = 0;                    // +0x68 seconds animated
  float frameRate = 15.0f;           // +0x6c the state's, as getShape last gave it
  int32_t frameCount = 0;            // +0x70 the steps so far (time times the rate, floored)
  int32_t state = 0;                 // +0x74 a GVActorState
  float bodyFacing = 0;              // +0x78 degrees, then rounded down to the state's rotations
  float turretFacing = 0;            // +0x7c degrees, 0 to 360
  int32_t paletteIndex = -1;         // +0x80 a fade table's (-1 none): nothing in the game sets it
  int32_t field84 = 0;               // +0x84 never written: the heap's bytes
  float shapeLeft = -25.0f;          // +0x88 the body's frames' corner from the hot spot and size: only ever grow
  float shapeTop = -25.0f;           // +0x8c
  float shapeWidth = 50.0f;          // +0x90
  float shapeHeight = 50.0f;         // +0x94

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x98); }
  // The constructor (inline in the objects' init, e.g. CameraDrone::init at 0x00650f06): the base's fields cleared,
  // then init(0, 0). The object then calls init with its type.
  GVAppearance() { GVAppearance::init(nullptr, nullptr); }
  // MCX.EXE 2.99.7.2601 @ 0x006511e0 ??_EGVAppearance@@UAEPAXI@Z (GVAppearance's deleting destructor)
  ~GVAppearance() override { GVAppearance::destroy(); }

  // In the vtable's order (0x0077cae0).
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
