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

// A VFX appearance (MC1-48): here only its frame, which the type clears when the frame is let go.
class VFXAppearance : public Appearance {
 public:
  Shape* currentShape = nullptr;  // +0x3c
};
