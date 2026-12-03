#pragma once
// Line appearances: a beam drawn as a line, its colors for each of three states (the original's
// L:\mcx\Appear\lineappr.cpp). The appearances themselves are MC1-48's. docs/appearance.md.
#include <cstdint>

#include "Appear/apprtype.h"

// A state's colors (0x14 bytes, in the type's own heap): the FIT's State<n>.
struct LineStateData {
  int32_t state;        // +0x00
  int32_t startColor;   // +0x04
  int32_t endColor;     // +0x08
  int32_t fadeTable;    // +0x0c
  int32_t singleColor;  // +0x10
};

class LineAppearanceType : public AppearanceType {
 public:
  LineStateData* states = nullptr;  // +0x2c 3 of them (0x3c bytes), in its heap
  UserHeap* lineHeap = nullptr;     // +0x30 its own, Main Info's HeapSize bytes

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x34); }
  ~LineAppearanceType() override { LineAppearanceType::destroy(); }

  // Not in the vtable: its first slot is AppearanceType::init, so getAppearance's init of a line type reads nothing
  // (docs/appearance.md, "Line types"). Never called; preserved.
  int32_t initLine(PacketFile* file, uint32_t size, int32_t keepIt);
  void destroy() override;

  int32_t loadIniFile(PacketFile* file, uint32_t size);
};
