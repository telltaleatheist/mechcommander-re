#pragma once
#include <cstdint>

#include "Lib/cvmath.h"
#include "gui/aobject.h"

class GameObject;

bool floatHelpNoTerrainPos(GameObject* object, vector_2d& screen);  // FIX (A): docs/fixes.md (FloatHelpHooks)

struct FloatHelpHooks {
  bool (*miscTerrainScreenPos)(GameObject* object, vector_2d& screen) = floatHelpNoTerrainPos;  // stands for MiscTerrainObject::getScreenPos 0x00653ec0
};
extern FloatHelpHooks floatHelpHooks;

// vtable 0x00780a70
class aFloatHelp : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4f4); }
  aFloatHelp() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006cc420 ??_EaFloatHelp@@UAEPAXI@Z (aFloatHelp::`vector_deleting_destructor')
  ~aFloatHelp() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x0060ae10 ?init@aFloatHelp@@UAEJJJJJPAD@Z (aFloatHelp::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060aea0 ?draw@aFloatHelp@@UAEXXZ (aFloatHelp::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x006cc410 ?findObject@aFloatHelp@@UAEPAVaObject@@JJ@Z (aFloatHelp::findObject)
  aObject* findObject(int32_t, int32_t) override { return nullptr; }
  // MCX.EXE 2.99.7.2601 @ 0x006cc400 ?enter@aFloatHelp@@UAEXXZ (aFloatHelp::enter)
  void enter() override { ShowGUIWindow(1); }
  // MCX.EXE 2.99.7.2601 @ 0x0060afe0 ?display@aFloatHelp@@UAEXXZ (aFloatHelp::display)
  void display() override;

  // MCX.EXE 2.99.7.2601 @ 0x0060ae60 ?tossBitmaps@aFloatHelp@@QAEXXZ (aFloatHelp::tossBitmaps)
  void tossBitmaps();
  // MCX.EXE 2.99.7.2601 @ 0x0060b130 ?SetHelpText@aFloatHelp@@QAEXPAD@Z (aFloatHelp::SetHelpText)
  void SetHelpText(const char* newText);

  char text[0x40] = {};           // +0x4ac
  GameObject* object = nullptr;   // +0x4ec
  uint8_t color = 0;              // +0x4f0
};
