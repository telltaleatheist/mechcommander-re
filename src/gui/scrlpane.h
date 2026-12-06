#pragma once
#include <cstddef>
#include <cstdint>

#include "logistics/lport.h"

struct ScrollPaneDrag {
  int32_t lastY = -1;         // 0x007a1560
  int32_t draggingThumb = 0;  // 0x00808744
  int32_t arrowHeld = 0;      // 0x00808748
};
extern ScrollPaneDrag scrollPaneDrag;

// vtable 0x00781318
class ScrollPane : public lObject {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00727580 ??2ScrollPane@@SAPAXI@Z (ScrollPane::operator new)
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x508); }
  // MCX.EXE 2.99.7.2601 @ 0x007275a0 ??3ScrollPane@@SAXPAX@Z (ScrollPane::operator delete)
  static void operator delete(void* p);

  ScrollPane() { init(); }
  // MCX.EXE 2.99.7.2601 @ 0x006da980 ??_EScrollPane@@UAEPAXI@Z (ScrollPane::`vector deleting destructor'):
  ~ScrollPane() override { ScrollPane::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x007275c0 ?init@ScrollPane@@QAEXXZ (ScrollPane::init)
  void init();
  // MCX.EXE 2.99.7.2601 @ 0x00727620 ?init@ScrollPane@@UAEJJJJJPAD@Z (ScrollPane::init)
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

  int32_t sliderHeight = 0;           // +0x4bc
  int32_t sliderTop = 0;              // +0x4c0
  int32_t sliderMaxTop = 0;           // +0x4c4
  uint8_t* sliderPixels = nullptr;    // +0x4c8
  uint32_t sliderBytes = 0;           // +0x4cc
  uint8_t field4d0[0x14] = {};        // +0x4d0
  int32_t childOffset = 0;            // +0x4e4
  int32_t field4e8 = 0;               // +0x4e8
  uint8_t* barPixels = nullptr;       // +0x4ec
  lPort* backPort = nullptr;          // +0x4f0
  lPort* fullPort = nullptr;          // +0x4f4
  lPort* barPort = nullptr;           // +0x4f8
  float scale = 0.0f;                 // +0x4fc
  float maxScroll = 0.0f;             // +0x500
  float scrollPos = 0.0f;             // +0x504
};
