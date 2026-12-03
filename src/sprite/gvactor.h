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

// A ground vehicle's appearance (MC1-48): here only its two frames, which the type clears when let go.
class GVAppearance : public Appearance {
 public:
  Shape* bodyShape = nullptr;    // +0x3c
  Shape* turretShape = nullptr;  // +0x40
};
