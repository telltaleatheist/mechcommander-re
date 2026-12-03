#pragma once
// Power-up appearances (the original's L:\mcx\sprite\puactor.cpp and sprite\puactor.h): six states, each part's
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

// A power-up's appearance (MC1-48): here only its frame, which the type clears when let go.
class PUAppearance : public Appearance {
 public:
  Shape* currentShape = nullptr;  // +0x3c
};
