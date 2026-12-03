#pragma once
// Line appearances: a beam drawn as a line, its colors for each of three states (the original's
// L:\mcx\Appear\lineappr.cpp). docs/appearance.md, "Line appearances".
#include <cstdint>

#include "Appear/appear.h"
#include "Appear/apprtype.h"
#include "Lib/cvmath.h"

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

// A line appearance: a line between two points in the world, colored by its type's state. Nothing in the exe makes
// one (it has no vtable, and no code names its functions): each function is never called; preserved. Its size is
// the fields' extent (no constructor gives one).
class LineAppearance : public Appearance {
 public:
  LineAppearanceType* type = nullptr;  // +0x38
  int32_t state = 0;                   // +0x3c 0 to 2: which of the type's colors
  vector_3d start{};                   // +0x40 the line's ends in the world (nothing sets them)
  vector_3d end{};                     // +0x4c
  vector_2d screenStart{};             // +0x58 on screen (recalcBounds)
  vector_2d screenEnd{};               // +0x60

  // MCX.EXE 2.99.7.2601 @ 0x006ace40 ?init@LineAppearance@@UAEJPAVAppearanceType@@PAVGameObject@@@Z
  int32_t init(AppearanceType* type, GameObject* obj) override;
  // MCX.EXE 2.99.7.2601 @ 0x006ace70 ?recalcBounds@LineAppearance@@UAEHPAVCamera@@@Z (LineAppearance::recalcBounds)
  int32_t recalcBounds(Camera* camera) override;
  // MCX.EXE 2.99.7.2601 @ 0x006ad050 ?render@LineAppearance@@UAEJXZ (LineAppearance::render)
  // The original's takes no depth (and pops none); the port's slot's depth is unread.
  int32_t render(int32_t depth) override;
  // MCX.EXE 2.99.7.2601 @ 0x006ad110 ?update@LineAppearance@@UAEJXZ (LineAppearance::update)
  int32_t update() override { return 1; }
  // MCX.EXE 2.99.7.2601 @ 0x006ad120 ?destroy@LineAppearance@@UAEXXZ (LineAppearance::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006ad130 ?stateExists@LineAppearance@@QAEJW4LineState@@@Z (LineAppearance::stateExists)
  int32_t stateExists(int32_t which) { return which < 3 && which >= 0 ? 1 : 0; }
};
