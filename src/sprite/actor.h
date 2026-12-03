#pragma once
// VFX appearances: a thing drawn from one shape packet, a frame for each state, rotation and step of its animation
// (the original's L:\mcx\sprite\Actor.cpp and sprite\actor.h). docs/appearance.md.
#include <cstdint>

#include "Appear/appear.h"
#include "Appear/apprtype.h"
#include "sprite/heaptable.h"

// One state's animation (0x14 bytes, in the data heap): the FIT's State<n> or Sub<k>State<n> block.
struct ActorData {
  uint32_t state;         // +0x00 the FIT's State
  uint8_t symmetrical;    // +0x04 the left's rotations drawn as the right's mirrored
  uint8_t numRotations;   // +0x05
  uint8_t subState;       // +0x06 a sub-state's Sub
  uint8_t loop;           // +0x07 a sub-state's Loop
  uint32_t numFrames;     // +0x08
  uint32_t basePacket;    // +0x0c its first frame's packet in the shape packet
  float frameRate;        // +0x10
};
static_assert(sizeof(ActorData) == 0x14);

class VFXAppearanceType : public AppearanceType {
 public:
  ActorData* states = nullptr;      // +0x2c 6 of them (0x78 bytes), in the data heap
  ActorData* subStates = nullptr;   // +0x30 the first state with sub-states has them made, in the data heap
  HeapTable<Shape> shapes;          // +0x34 a frame for each packet of the shape packet, read when first drawn
  uint8_t numStates = 0;            // +0x38
  uint8_t scaled = 0;               // +0x39 each frame twice, full size then half (the even packet, the odd)
  int16_t numShapes = 0;            // +0x3a
  int32_t delta = 0;                // +0x3c the FIT's delta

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

// A VFX appearance (0x84 bytes): an effect, a tree, a light or a terrain object's look, one shape packet's frames stepped through
// a state's animation (and its sub-state's), turned to the object's facing. docs/appearance.md, "VFX appearances".
class VFXAppearance : public Appearance {
 public:
  VFXAppearanceType* type = nullptr;  // +0x38
  Shape* currentShape = nullptr;      // +0x3c the frame render last drew
  int32_t currentFrame = -1;          // +0x40 the animation's step (-1 until the first update)
  int32_t field44 = 0;                // +0x44 init's 0, not read
  int32_t field48 = 0;                // +0x48 init's 0, not read
  float time = 0;                     // +0x4c seconds in the state (setTypeId's 0)
  float framesAdvanced = 0;           // +0x50 the steps update last moved
  int32_t frameCount = 0;             // +0x54 the steps so far (time times the state's rate, floored)
  int32_t loopStart = -1;             // +0x58 a loop's: where currentFrame goes back to at loopEnd
  int32_t loopEnd = -1;               // +0x5c compared unsigned: -1 none
  int32_t state = 0;                  // +0x60 an ActorState: 0 normal, 1 damaged, 3 dying, 4 dead (setDamageLvl)
  uint8_t subState = 0xff;            // +0x64 0xff none
  uint8_t* table = nullptr;           // +0x68 the recolor table, or none
  int32_t damageSet = 0;              // +0x6c 1 once setDamageLvl ran
  int32_t changed = 0;                // +0x70 1 after init and setTypeId, not read
  float shapeLeft = -15.0f;           // +0x74 the frame's corner from its hot spot, and its size (recalcBounds)
  float shapeTop = -15.0f;            // +0x78
  float shapeWidth = 15.0f;           // +0x7c
  float shapeHeight = 15.0f;          // +0x80

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x84); }
  // The constructor (inline in the objects' init, e.g. Explosion::init at 0x00660331): the base's fields cleared,
  // then init(0, 0). The object then calls init with its type.
  VFXAppearance() { VFXAppearance::init(nullptr, nullptr); }
  // MCX.EXE 2.99.7.2601 @ 0x00653170 ??_EVFXAppearance@@UAEPAXI@Z (VFXAppearance's deleting destructor)
  ~VFXAppearance() override { VFXAppearance::destroy(); }

  // In the vtable's order (0x0077cd8c).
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
  // The state's animation, or its sub-state's.
  const ActorData& animation() const;
};
