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

// An arm's appearance (MC1-48): here only its frame, which the type clears when let go.
class ArmAppearance : public Appearance {
 public:
  Shape* currentShape = nullptr;  // +0x40
};
