#pragma once
// The help tip that floats below an object on the map (the original's L:\mcx\gui\ahelp.cpp): one or more lines in
// the line font, following the object while the game runs. docs/gui.md.
#include <cstdint>

#include "Lib/cvmath.h"
#include "gui/aobject.h"

class GameObject;

// What aFloatHelp reaches that isn't ported yet.
struct FloatHelpHooks {
  // A class 0x18 object that isn't a MiscTerrainObject (the tests' stand-ins): its place on the screen, as
  // MiscTerrainObject::getScreenPos gives a wall's (Object/bridge.cpp). Without it that object's tip isn't shown.
  bool (*miscTerrainScreenPos)(GameObject* object, vector_2d& screen) = nullptr;
};
extern FloatHelpHooks floatHelpHooks;

// Vtable 0x00780a70, 0x4f4 bytes. Made by the interface (Iface.cpp).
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
  // Never found under the mouse.
  aObject* findObject(int32_t, int32_t) override { return nullptr; }
  // MCX.EXE 2.99.7.2601 @ 0x006cc400 ?enter@aFloatHelp@@UAEXXZ (aFloatHelp::enter)
  void enter() override { ShowGUIWindow(1); }
  // MCX.EXE 2.99.7.2601 @ 0x0060afe0 ?display@aFloatHelp@@UAEXXZ (aFloatHelp::display)
  void display() override;

  // MCX.EXE 2.99.7.2601 @ 0x0060ae60 ?tossBitmaps@aFloatHelp@@QAEXXZ (aFloatHelp::tossBitmaps)
  // Its port's pixels given back to guiHeap.
  void tossBitmaps();
  // MCX.EXE 2.99.7.2601 @ 0x0060b130 ?SetHelpText@aFloatHelp@@QAEXPAD@Z (aFloatHelp::SetHelpText)
  void SetHelpText(const char* newText);

  char text[0x40] = {};           // +0x4ac lines split by '\n'
  GameObject* object = nullptr;   // +0x4ec the object it floats below (set by the interface)
  uint8_t color = 0;              // +0x4f0 the text's (init: 0x1f)
};
