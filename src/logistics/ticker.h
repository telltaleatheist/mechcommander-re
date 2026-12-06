#pragma once
#include <cstddef>
#include <cstdint>

#include "logistics/lport.h"

class aFont;
class Ticker;

extern Ticker* logisticsTicker;

// vtable 0x00782cac
class Ticker : public lObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x5e0); }

  Ticker() { init(); }
  // MCX.EXE 2.99.7.2601 @ 0x007006c0 ??1Ticker@@UAE@XZ (Ticker::~Ticker): its destroy, the logistics screens'
  // MCX.EXE 2.99.7.2601 @ 0x006f03f0 ??_ETicker@@UAEPAXI@Z (Ticker::`vector deleting destructor'): the destructor,
  ~Ticker() override;

  // MCX.EXE 2.99.7.2601 @ 0x00729520 ?init@Ticker@@QAEXXZ (Ticker::init)
  void init();
  // MCX.EXE 2.99.7.2601 @ 0x00729570 ?init@Ticker@@QAEXJJJJPAVlPort@@@Z (Ticker::init)
  void init(int32_t atX, int32_t atY, int32_t w, int32_t h, lPort* given);
  using aObject::init;
  // MCX.EXE 2.99.7.2601 @ 0x007295b0 ?destroy@Ticker@@UAEXXZ (Ticker::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006f03d0 ?draw@Ticker@@UAEXXZ (Ticker::draw)
  void draw() override {}
  // MCX.EXE 2.99.7.2601 @ 0x006f03e0 ?display@Ticker@@UAEXXZ (Ticker::display)
  void display() override {}
  // MCX.EXE 2.99.7.2601 @ 0x00729660 ?handleEvent@Ticker@@UAEXPAVaEvent@@@Z (Ticker::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x007297c0 ?setFont@Ticker@@QAEXPAVaFont@@@Z (Ticker::setFont)
  void setFont(aFont* f) { font = f; }
  // MCX.EXE 2.99.7.2601 @ 0x007297d0 ?setString@Ticker@@QAEXPAD@Z (Ticker::setString)
  void setString(const char* string);
  // MCX.EXE 2.99.7.2601 @ 0x00729980 ?setPos@Ticker@@QAEXJJ@Z (Ticker::setPos)
  void setPos(int32_t atX, int32_t atY) {
    stripX = atX;
    stripY = atY;
  }
  // MCX.EXE 2.99.7.2601 @ 0x007299a0 ?setMaxWidth@Ticker@@QAEXJ@Z (Ticker::setMaxWidth)
  void setMaxWidth(int32_t w);
  // MCX.EXE 2.99.7.2601 @ 0x00729a30 ?setPort@Ticker@@QAEXPAVlPort@@@Z (Ticker::setPort): the port it draws into,
  void setPort(lPort* port) { lportValue = port; }
  // MCX.EXE 2.99.7.2601 @ 0x00729a40 ?setBackPane@Ticker@@QAEXPAVlPort@@@Z (Ticker::setBackPane)
  void setBackPane(lPort* port);

  char text[0x100] = {};        // +0x4bc
  int32_t scroll = 0;           // +0x5bc
  aFont* font = nullptr;        // +0x5c0
  lPort* backPane = nullptr;    // +0x5c4
  lPort* textPort = nullptr;    // +0x5c8
  lPort* stripPort = nullptr;   // +0x5cc
  int32_t stripX = 0;           // +0x5d0
  int32_t stripY = 0;           // +0x5d4
  int32_t textWidth = 0;        // +0x5d8
  int32_t maxWidth = 0;         // +0x5dc
};
