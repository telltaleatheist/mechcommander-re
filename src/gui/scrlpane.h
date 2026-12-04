#pragma once
// The logistics screens' scrolling pane (the original's L:\mcx\gui\scrlpane.cpp, 0x508 bytes): an lObject showing a
// window onto a taller port, with a 13-pixel scroll bar at its right (arrows, a drawn thumb). docs/gui.md, "The
// scroll pane".
#include <cstddef>
#include <cstdint>

#include "logistics/lport.h"

// The thumb's drag and the arrow held, shared by every scroll pane.
struct ScrollPaneDrag {
  int32_t lastY = -1;         // 0x007a1560 the cursor's y at the drag's last step
  int32_t draggingThumb = 0;  // 0x00808744
  int32_t arrowHeld = 0;      // 0x00808748 1 the up arrow, 2 the down one
};
extern ScrollPaneDrag scrollPaneDrag;

// vtable 0x00781318: lObject's with the destructor, init(w, h, x, y, name), destroy, draw, handleEvent and display its
// own, and a new slot (+0x134) setUpSlider.
class ScrollPane : public lObject {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00727580 ??2ScrollPane@@SAPAXI@Z (ScrollPane::operator new)
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x508); }
  // MCX.EXE 2.99.7.2601 @ 0x007275a0 ??3ScrollPane@@SAXPAX@Z (ScrollPane::operator delete)
  static void operator delete(void* p);

  // Inline at each new: aObject's constructor, then init().
  ScrollPane() { init(); }
  // MCX.EXE 2.99.7.2601 @ 0x006da980 ??_EScrollPane@@UAEPAXI@Z (ScrollPane::`vector deleting destructor'):
  // ScrollPane's destroy, lObject's, then aObject's destructor.
  ~ScrollPane() override { ScrollPane::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x007275c0 ?init@ScrollPane@@QAEXXZ (ScrollPane::init)
  void init();
  // MCX.EXE 2.99.7.2601 @ 0x00727620 ?init@ScrollPane@@UAEJJJJJPAD@Z (ScrollPane::init)
  // aObject's init slot, its arguments taken as (w, h, x, y), not aObject's (x, y, w, h); every caller passes them so.
  int32_t init(int32_t w, int32_t h, int32_t atX, int32_t atY, const char* backgroundName) override;
  // MCX.EXE 2.99.7.2601 @ 0x007276b0 ?init@ScrollPane@@QAEXJJJJPAVlPort@@@Z (ScrollPane::init)
  void init(int32_t w, int32_t h, int32_t atX, int32_t atY, lPort* background);
  // MCX.EXE 2.99.7.2601 @ 0x00727a60 ?destroy@ScrollPane@@UAEXXZ (ScrollPane::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00727b60 ?setScrollPos@ScrollPane@@QAEXM@Z (ScrollPane::setScrollPos)
  void setScrollPos(float percent);
  // MCX.EXE 2.99.7.2601 @ 0x00727c30 ?setSliderPos@ScrollPane@@QAEXJ@Z (ScrollPane::setSliderPos)
  void setSliderPos(int32_t top);
  // MCX.EXE 2.99.7.2601 @ 0x00727cf0 ?setChildren@ScrollPane@@QAEXXZ (ScrollPane::setChildren)
  void setChildren();
  // MCX.EXE 2.99.7.2601 @ 0x00727da0 ?draw@ScrollPane@@UAEXXZ (ScrollPane::draw)
  void draw() override {}
  // MCX.EXE 2.99.7.2601 @ 0x00727db0 ?display@ScrollPane@@UAEXXZ (ScrollPane::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x00727e30 ?setUpSlider@ScrollPane@@UAEXXZ (ScrollPane::setUpSlider)
  virtual void setUpSlider();
  // MCX.EXE 2.99.7.2601 @ 0x00727f80 ?setDisplayPort@ScrollPane@@QAEXPAVlPort@@HH@Z (ScrollPane::setDisplayPort)
  void setDisplayPort(lPort* port, int32_t deleteOld, int32_t keepPlace);
  using aObject::setDisplayPort;
  // MCX.EXE 2.99.7.2601 @ 0x007280c0 ?eraseSlider@ScrollPane@@QAEXXZ (ScrollPane::eraseSlider)
  void eraseSlider();
  // MCX.EXE 2.99.7.2601 @ 0x00728110 ?lport@ScrollPane@@QAEPAVlPort@@XZ (ScrollPane::lport)
  lPort* lport() { return fullPort; }
  // MCX.EXE 2.99.7.2601 @ 0x00728120 ?getDisplayPort@ScrollPane@@QAEXAAPAVlPort@@@Z (ScrollPane::getDisplayPort)
  void getDisplayPort(lPort*& port) { port = fullPort; }
  // MCX.EXE 2.99.7.2601 @ 0x00728140 ?handleEvent@ScrollPane@@UAEXPAVaEvent@@@Z (ScrollPane::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x00728dc0 ?getScrollOffset@ScrollPane@@QAEJXZ (ScrollPane::getScrollOffset)
  int32_t getScrollOffset();
  // MCX.EXE 2.99.7.2601 @ 0x00728de0 ?getScrollBottom@ScrollPane@@QAEJXZ (ScrollPane::getScrollBottom)
  int32_t getScrollBottom();

  int32_t sliderHeight = 0;           // +0x4bc the thumb's height; 0: no thumb (the content fits)
  int32_t sliderTop = 0;              // +0x4c0 the thumb's top in the bar
  int32_t sliderMaxTop = 0;           // +0x4c4 its lowest top (setDisplayPort)
  uint8_t* sliderPixels = nullptr;    // +0x4c8 the thumb's pixels, 13 a row (the logistics heap)
  uint32_t sliderBytes = 0;           // +0x4cc
  uint8_t field4d0[0x14] = {};        // +0x4d0 the logistics screens' (FileScrollPane)
  int32_t childOffset = 0;            // +0x4e4 the scroll offset the children were last placed for
  int32_t field4e8 = 0;               // +0x4e8 init and setChildren: -1
  uint8_t* barPixels = nullptr;       // +0x4ec the bar without its thumb, 13 a row (the logistics heap)
  lPort* backPort = nullptr;          // +0x4f0 a copy of the background given to init, drawn under the content
  lPort* fullPort = nullptr;          // +0x4f4 the content, all of it (its window is the pane's height)
  lPort* barPort = nullptr;           // +0x4f8 the bar, 13 wide
  float scale = 0.0f;                 // +0x4fc the content's height / 100: pixels a percent
  float maxScroll = 0.0f;             // +0x500 the largest scroll, in percent
  float scrollPos = 0.0f;             // +0x504 the scroll, in percent of the content's height
};
