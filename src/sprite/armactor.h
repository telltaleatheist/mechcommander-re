#pragma once
// Arm appearances: one turning part, a mech's weapon arm (the original's L:\mcx\sprite\armactor.cpp and
// sprite\armactor.h). The appearances themselves are MC1-48's. docs/appearance.md.
#include <cstdint>

#include "Appear/appear.h"
#include "Appear/apprtype.h"
#include "sprite/heaptable.h"

// The one state's animation (0x14 bytes, in the data heap, not cleared).
struct ArmActorData {
  uint8_t numRotations;  // +0x00
  uint8_t slack[3];      // +0x01
  uint32_t numFrames;    // +0x04
  uint32_t basePacket;   // +0x08
  float frameRate;       // +0x0c
  uint32_t symmetrical;  // +0x10
};
static_assert(sizeof(ArmActorData) == 0x14);

class ArmAppearanceType : public AppearanceType {
 public:
  ArmActorData* data = nullptr;  // +0x2c
  HeapTable<Shape> shapes;       // +0x30 a frame for each packet of the shape packet
  uint8_t checkForHeader = 1;    // +0x34 the FIT's CheckForHeader (1 when missing)
  uint32_t numShapes = 0;        // +0x38

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x3c); }
  ~ArmAppearanceType() override { ArmAppearanceType::destroy(); }

  int32_t init(PacketFile* file, uint32_t size, int32_t keepIt) override;
  void destroy() override;
  void removeShape(Shape* shape) override;
  HeapTable<Shape>* frameTable() override { return &shapes; }

  void preloadGestures();
  int32_t loadIniFile(PacketFile* file, uint32_t size);
  Shape* getShape(int32_t rotation, int32_t unused, float& frameRate, int32_t& flip);
};

class GameObject;

// An arm appearance (MC1-48): one part turned to the object's facing, the look of a bullet, a laser, a jet or a piece
// of debris (Bullet::init, ProjectileLaser::init, Jet::init and Debris::init make it). docs/appearance.md, "Arm
// appearances".
class ArmAppearance : public Appearance {
 public:
  GameObject* owner = nullptr;           // +0x38 the bullet or laser that fired it (its crash-report name), or none
  ArmAppearanceType* type = nullptr;     // +0x3c
  Shape* currentShape = nullptr;         // +0x40 the frame render last drew (the type clears it when let go)
  int32_t currentFrame = -1;             // +0x44 the animation's step (-1 until the first update)
  int32_t field48 = 0;                   // +0x48 init's 0, not read
  int32_t flip = 0;                      // +0x4c drawn mirrored (getShape sets it, nothing clears it)
  int32_t field50 = 0;                   // +0x50 init's 0, not read
  float time = 0;                        // +0x54 seconds since made
  // +0x58 the frame rate: init leaves it (the heap block's bytes); update and getShape set it, nothing reads it.
  float frameRate = 0;
  int32_t frameCount = 0;                // +0x5c the steps so far (time times the rate, floored)
  float rotation = 0;                    // +0x60 degrees from UnitX, as last drawn
  int32_t paletteIndex = -1;             // +0x64 the recolor table's index: init's -1 (none), nothing sets it
  float shapeLeft = -15.0f;              // +0x68 the frames' corner from the hot spot, and size (recalcBounds)
  float shapeTop = -15.0f;               // +0x6c
  float shapeWidth = 15.0f;              // +0x70
  float shapeHeight = 15.0f;             // +0x74

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x78); }
  // The constructor (inline in Bullet::init at 0x00655ba0, Debris::init, Jet::init and ProjectileLaser::init): the
  // base's fields cleared, init(0, 0), the owner none. The object then calls init with its type.
  ArmAppearance() {
    ArmAppearance::init(nullptr, nullptr);
    owner = nullptr;
  }
  // MCX.EXE 2.99.7.2601 @ 0x00655ce0 ??_EArmAppearance@@UAEPAXI@Z (ArmAppearance's deleting destructor)
  ~ArmAppearance() override { ArmAppearance::destroy(); }

  // In the vtable's order (0x0077d180); getAppearanceType and drawBars are the base's (no type answered, no bars).
  // MCX.EXE 2.99.7.2601 @ 0x006397b0 ?init@ArmAppearance@@UAEJPAVAppearanceType@@PAVGameObject@@@Z
  int32_t init(AppearanceType* type, GameObject* obj) override;
  // MCX.EXE 2.99.7.2601 @ 0x00639d30 ?destroy@ArmAppearance@@UAEXXZ (ArmAppearance::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00639c80 ?update@ArmAppearance@@UAEJXZ (ArmAppearance::update)
  int32_t update() override;
  // MCX.EXE 2.99.7.2601 @ 0x00639a50 ?render@ArmAppearance@@UAEJJ@Z (ArmAppearance::render)
  int32_t render(int32_t depth) override;
  // MCX.EXE 2.99.7.2601 @ 0x00639820 ?recalcBounds@ArmAppearance@@UAEHPAVCamera@@@Z (ArmAppearance::recalcBounds)
  int32_t recalcBounds(Camera* camera) override;
  // MCX.EXE 2.99.7.2601 @ 0x00655cd0 ?getFrameNumber@ArmAppearance@@UAEJXZ (ArmAppearance::getFrameNumber)
  int32_t getFrameNumber() override { return currentFrame; }
};
