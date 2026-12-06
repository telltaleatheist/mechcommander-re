#pragma once
#include <cstdint>

#include "Appear/appear.h"
#include "Appear/apprtype.h"
#include "Lib/cvmath.h"

struct LineStateData {
  int32_t state;        // +0x00
  int32_t startColor;   // +0x04
  int32_t endColor;     // +0x08
  int32_t fadeTable;    // +0x0c
  int32_t singleColor;  // +0x10
};

class LineAppearanceType : public AppearanceType {
 public:
  LineStateData* states = nullptr;  // +0x2c
  UserHeap* lineHeap = nullptr;     // +0x30

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x34); }
  ~LineAppearanceType() override { LineAppearanceType::destroy(); }

  int32_t initLine(PacketFile* file, uint32_t size, int32_t keepIt);
  void destroy() override;

  int32_t loadIniFile(PacketFile* file, uint32_t size);
};

class LineAppearance : public Appearance {
 public:
  LineAppearanceType* type = nullptr;  // +0x38
  int32_t state = 0;                   // +0x3c
  vector_3d start{};                   // +0x40
  vector_3d end{};                     // +0x4c
  vector_2d screenStart{};             // +0x58
  vector_2d screenEnd{};               // +0x60

  // MCX.EXE 2.99.7.2601 @ 0x006ace40 ?init@LineAppearance@@UAEJPAVAppearanceType@@PAVGameObject@@@Z
  int32_t init(AppearanceType* type, GameObject* obj) override;
  // MCX.EXE 2.99.7.2601 @ 0x006ace70 ?recalcBounds@LineAppearance@@UAEHPAVCamera@@@Z (LineAppearance::recalcBounds)
  int32_t recalcBounds(Camera* camera) override;
  // MCX.EXE 2.99.7.2601 @ 0x006ad050 ?render@LineAppearance@@UAEJXZ (LineAppearance::render)
  int32_t render(int32_t depth) override;
  // MCX.EXE 2.99.7.2601 @ 0x006ad110 ?update@LineAppearance@@UAEJXZ (LineAppearance::update)
  int32_t update() override { return 1; }
  // MCX.EXE 2.99.7.2601 @ 0x006ad120 ?destroy@LineAppearance@@UAEXXZ (LineAppearance::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006ad130 ?stateExists@LineAppearance@@QAEJW4LineState@@@Z (LineAppearance::stateExists)
  int32_t stateExists(int32_t which) { return which < 3 && which >= 0 ? 1 : 0; }
};
