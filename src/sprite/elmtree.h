#pragma once
// Elemental appearances: armored infantry, one part, a frame for each gesture and facing (the original's
// L:\mcx\sprite\elmtree.cpp and sprite\elmtree.h). Its appearance, ElementalActor, is in sprite/lactor.h.
// docs/appearance.md.
#include <cstdint>

#include "Appear/appear.h"
#include "Appear/apprtype.h"
#include "sprite/heaptable.h"

#pragma pack(push, 1)
// A gesture (0x12 bytes, packed, in the data heap): the FIT's Gestures<n>.
struct ElementalGesture {
  uint32_t numFrames;    // +0x00
  uint32_t basePacket;   // +0x04
  float frameRate;       // +0x08 negative: played backward
  float velocity;        // +0x0c
  uint8_t state;         // +0x10
  uint8_t numRotations;  // +0x11
};
#pragma pack(pop)
static_assert(sizeof(ElementalGesture) == 0x12);

class ElementalTree : public AppearanceType {
 public:
  ElementalGesture* gestures = nullptr;  // +0x2c
  uint32_t numGestures = 0;              // +0x30
  HeapTable<Shape> shapes;               // +0x34 a frame for each packet of the shape packet
  float* jumpMaxDistance = nullptr;      // +0x38 SpecialInfo's, in the data heap
  uint32_t numShapes = 0;                // +0x3c

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x40); }
  ~ElementalTree() override { ElementalTree::destroy(); }

  int32_t init(PacketFile* file, uint32_t size, int32_t keepIt) override;
  void destroy() override;
  void removeShape(Shape* shape) override;
  HeapTable<Shape>* frameTable() override { return &shapes; }

  void preloadGestures(int32_t unused1, float unused2);
  int32_t loadIniFile(PacketFile* file, uint32_t size);
  void setGesture(int32_t gesture, float rotation, float& frameRate);
  Shape* getGesture(int32_t gesture, float rotation, float& frameRate, int32_t unused);
};

