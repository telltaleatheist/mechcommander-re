#pragma once
// The logistics screens' news ticker (the original's L:\mcx\logistics\ticker.cpp, 0x5e0 bytes): a line of text that
// scrolls along a strip of a logistics port when it is wider than the strip, and sits still when it fits.
// docs/gui.md, "The ticker".
#include <cstddef>
#include <cstdint>

#include "logistics/lport.h"

class aFont;
class Ticker;

// globalLogPtr (0x00808634) +0x00: the logistics screens' ticker (Logistics::init makes it); its destructor clears
// it. Set by whoever makes the logistics screens (or a test).
extern Ticker* logisticsTicker;

// vtable 0x00782cac: lObject's with the destructor, destroy, draw, handleEvent and display its own.
class Ticker : public lObject {
 public:
  // Logistics::init's `new Ticker`: lObject::operator new (0x00710d40) with the Ticker's size.
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x5e0); }

  // Inline at each new: aObject's constructor, then init().
  Ticker() { init(); }
  // MCX.EXE 2.99.7.2601 @ 0x007006c0 ??1Ticker@@UAE@XZ (Ticker::~Ticker): its destroy, the logistics screens'
  // pointer cleared, then lObject's destroy and aObject's destructor.
  // MCX.EXE 2.99.7.2601 @ 0x006f03f0 ??_ETicker@@UAEPAXI@Z (Ticker::`vector deleting destructor'): the destructor,
  // then lObject::operator delete.
  ~Ticker() override;

  // MCX.EXE 2.99.7.2601 @ 0x00729520 ?init@Ticker@@QAEXXZ (Ticker::init)
  void init();
  // MCX.EXE 2.99.7.2601 @ 0x00729570 ?init@Ticker@@QAEXJJJJPAVlPort@@@Z (Ticker::init)
  void init(int32_t atX, int32_t atY, int32_t w, int32_t h, lPort* given);
  using aObject::init;  // the vtable's init (aObject's)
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
  // in lObject's own port's place (+0x4ac); not its own (destroy lets go of it).
  void setPort(lPort* port) { lportValue = port; }
  // MCX.EXE 2.99.7.2601 @ 0x00729a40 ?setBackPane@Ticker@@QAEXPAVlPort@@@Z (Ticker::setBackPane)
  void setBackPane(lPort* port);

  char text[0x100] = {};        // +0x4bc the string shown (254 characters at most, setString)
  int32_t scroll = 0;           // +0x5bc how far the text has scrolled, in pixels
  aFont* font = nullptr;        // +0x5c0 the text is measured in it (and drawn in medWhiteFont)
  lPort* backPane = nullptr;    // +0x5c4 a copy of the background under the strip
  lPort* textPort = nullptr;    // +0x5c8 the text drawn, as wide as it is (and half the strip before it, scrolling)
  lPort* stripPort = nullptr;   // +0x5cc the strip, maxWidth wide: the scrolled text put together here
  int32_t stripX = 0;           // +0x5d0 where in the port the strip goes
  int32_t stripY = 0;           // +0x5d4
  int32_t textWidth = 0;        // +0x5d8 the text port's width; 0 with no text
  int32_t maxWidth = 0;         // +0x5dc the strip's width
};
