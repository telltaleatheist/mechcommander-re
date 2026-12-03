#pragma once
// Building appearances: a building's frames, its damage and tile frames first (the original's
// L:\mcx\sprite\Bactor.cpp and sprite\bactor.h). The appearances themselves are MC1-48's. docs/appearance.md.
#include <cstdint>

#include "Appear/appear.h"
#include "Appear/apprtype.h"
#include "sprite/heaptable.h"

// An animation state (8 bytes, in the data heap): the FIT's AnimState<n>.
struct BuildingAnimData {
  uint32_t numFrames;  // +0x00
  float frameRate;     // +0x04
};

class VFXBuildingAppearanceType : public AppearanceType {
 public:
  HeapTable<Shape> shapes;                // +0x2c a frame for each packet of the shape packet
  uint32_t numFrames = 0;                 // +0x30 Main Info's NumFrames
  BuildingAnimData* animStates = nullptr; // +0x34 the AnimationInfo block's, in the data heap
  uint32_t numAnimStates = 0;             // +0x38
  uint32_t numShapes = 0;                 // +0x3c

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x40); }
  ~VFXBuildingAppearanceType() override { VFXBuildingAppearanceType::destroy(); }

  int32_t init(PacketFile* file, uint32_t size, int32_t keepIt) override;
  void destroy() override;
  void removeShape(Shape* shape) override;
  HeapTable<Shape>* frameTable() override { return &shapes; }

  int32_t loadIniFile(PacketFile* file, uint32_t size);
  Shape* getShape(uint32_t frame);
  Shape* getTileShape(uint32_t tile);

 private:
  Shape* frameAt(uint32_t packet);
};

// A building's appearance (MC1-48): here only its two frames, which the type clears when let go.
class VFXBuildingAppearance : public Appearance {
 public:
  Shape* currentShape = nullptr;  // +0x3c
  Shape* tileShape = nullptr;     // +0x90
};
