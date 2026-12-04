#pragma once
// The interface's scroll bar (the original's L:\mcx\gui\aScroll.cpp): an 18-pixel-wide bar with an arrow at each
// end, a tab dragged between them, and the areas above and below the tab that page by ten. Its position goes to its
// parent as event 0x6c. docs/gui.md.
#include <cstdint>

#include "gui/aobject.h"

// MCX.EXE 2.99.7.2601 @ 0x0060cda0 ?ScrollEventHandler@@YAXPAVaObject@@PAVaEvent@@@Z (ScrollEventHandler)
// The arrows' and areas' events: held, their message posted to the bar at once, after a second, then five times a
// second (timers 4 and 5).
void ScrollEventHandler(aObject* object, aEvent* event);
// MCX.EXE 2.99.7.2601 @ 0x0060ce80 ?ScrollTabHandler@@YAXPAVaObject@@PAVaEvent@@@Z (ScrollTabHandler)
void ScrollTabHandler(aObject* tab, aEvent* event);
// MCX.EXE 2.99.7.2601 @ 0x0060cfc0 ?ScrollTabPaint@@YAXPAVaObject@@@Z (ScrollTabPaint)
void ScrollTabPaint(aObject* tab);

// An arrow (vtable 0x0077aca0, 0x4b0 bytes): an aObject with the message it posts.
class aScrollButton : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4b0); }
  // MCX.EXE 2.99.7.2601 @ 0x0060d500 ??_GaScrollButton@@UAEPAXI@Z (aScrollButton::`vector deleting destructor')
  ~aScrollButton() override = default;

  uint8_t message = 0;  // +0x4ac 0x65 up, 0x66 down
};

// The space above or below the tab (vtable 0x0077ab6c, 0x4b0 bytes): a frame and nothing to draw.
class aScrollArea : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4b0); }
  // MCX.EXE 2.99.7.2601 @ 0x0060d530 ??_GaScrollArea@@UAEPAXI@Z (aScrollArea::`vector deleting destructor')
  ~aScrollArea() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x0060d8d0 ?init@aScrollArea@@UAEJJJJJPAD@Z (aScrollArea::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060d9b0 ?destroy@aScrollArea@@UAEXXZ (aScrollArea::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0060da10 ?resize@aScrollArea@@UAEXJJ@Z (aScrollArea::resize)
  void resize(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060d4e0 ?draw@aScrollArea@@UAEXXZ (aScrollArea::draw): nothing.
  void draw() override {}
  // MCX.EXE 2.99.7.2601 @ 0x0060d9f0 ?handleEvent@aScrollArea@@UAEXPAVaEvent@@@Z (aScrollArea::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060d4f0 ?display@aScrollArea@@UAEXXZ (aScrollArea::display): nothing.
  void display() override {}

  uint8_t message = 0;  // +0x4ac 0x67 page up, 0x68 page down
};

// The bar (vtable 0x0077aa38, 0x4c4 bytes). Events: 0x65/0x66 a line, 0x67/0x68 ten, 0x6a and 0x6b to the position
// in lParam (0x6b without telling the parent).
class aScrollBar : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4c4); }
  // MCX.EXE 2.99.7.2601 @ 0x0060d100 ??0aScrollBar@@QAE@XZ (aScrollBar::aScrollBar)
  aScrollBar() = default;
  // MCX.EXE 2.99.7.2601 @ 0x0060d130 ??_GaScrollBar@@UAEPAXI@Z (aScrollBar::`vector deleting destructor')
  ~aScrollBar() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x0060d160 ?init@aScrollBar@@UAEJJJJJPAD@Z (aScrollBar::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060d560 ?destroy@aScrollBar@@UAEXXZ (aScrollBar::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0060d6d0 ?draw@aScrollBar@@UAEXXZ (aScrollBar::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x0060d630 ?handleEvent@aScrollBar@@UAEXPAVaEvent@@@Z (aScrollBar::handleEvent)
  void handleEvent(aEvent* event) override;

  // MCX.EXE 2.99.7.2601 @ 0x0060d7b0 ?SetScrollMax@aScrollBar@@QAEXF@Z (aScrollBar::SetScrollMax)
  void SetScrollMax(int16_t max);
  // MCX.EXE 2.99.7.2601 @ 0x0060d7f0 ?SetScrollPos@aScrollBar@@QAEXF@Z (aScrollBar::SetScrollPos)
  void SetScrollPos(int16_t pos);
  // MCX.EXE 2.99.7.2601 @ 0x0060d820 ?ResizeAreas@aScrollBar@@AAEXXZ (aScrollBar::ResizeAreas)
  // Private in the original; public here for the tests.
  void ResizeAreas();

  int16_t scrollMax = 0;              // +0x4ac 0: no tab
  int16_t scrollPos = 0;              // +0x4ae
  aScrollButton* upButton = nullptr;    // +0x4b0
  aScrollButton* downButton = nullptr;  // +0x4b4
  aScrollArea* areaAbove = nullptr;     // +0x4b8
  aScrollArea* areaBelow = nullptr;     // +0x4bc
  aObject* tab = nullptr;               // +0x4c0
};
