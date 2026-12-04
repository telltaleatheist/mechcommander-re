#pragma once
// The interface's buttons (the original's L:\mcx\gui\aButton.cpp): a picture for up, down and grayed out, and a
// callback run when the left button comes up over it (another for the right). The close button, the tool button
// that stays pushed, and the spinner's pair of arrows that repeat while held. docs/gui.md.
#include <cstdint>

#include "gui/aobject.h"

class aCallback;

// 0x4c8 bytes. No constructor of its own: aObject's, then its vtable (0x0077b1b8).
class aButton : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4c8); }
  // MCX.EXE 2.99.7.2601 @ 0x006167f0 ??_EaButton@@UAEPAXI@Z (aButton::`vector deleting destructor'): aObject's
  // destructor alone.
  ~aButton() override = default;
  // The vtable: aObject's 77 slots with these over them, then five of its own.
  // MCX.EXE 2.99.7.2601 @ 0x006097c0 ?init@aButton@@UAEJJJJJPAD@Z (aButton::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x00609870 ?destroy@aButton@@UAEXXZ (aButton::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00609f10 ?draw@aButton@@UAEXXZ (aButton::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x00609d40 ?handleEvent@aButton@@UAEXPAVaEvent@@@Z (aButton::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060a890 ?getUpPicture@aButton@@UAEPAVaPort@@XZ (aButton::getUpPicture) (+0x134)
  virtual aPort* getUpPicture() { return upPort; }
  // MCX.EXE 2.99.7.2601 @ 0x0060a8a0 ?getDownPicture@aButton@@UAEPAVaPort@@XZ (aButton::getDownPicture)
  virtual aPort* getDownPicture() { return downPort; }
  // MCX.EXE 2.99.7.2601 @ 0x0060a8b0 ?getGrayPicture@aButton@@UAEPAVaPort@@XZ (aButton::getGrayPicture)
  virtual aPort* getGrayPicture() { return grayPort; }
  // MCX.EXE 2.99.7.2601 @ 0x0060a8c0 ?callback@aButton@@UAEPAVaCallback@@XZ (aButton::callback) (+0x140)
  virtual aCallback* callback() { return leftCallback; }
  // MCX.EXE 2.99.7.2601 @ 0x0060a8d0 ?rightCallback@aButton@@UAEPAVaCallback@@XZ (aButton::rightCallback)
  virtual aCallback* rightCallback() { return rightCallbackValue; }

  // Not virtual. The up and gray pictures size the button to them (and drop its back color); the down one doesn't.
  // MCX.EXE 2.99.7.2601 @ 0x00609960 ?setUpPicture@aButton@@QAEXPAD@Z (aButton::setUpPicture)
  void setUpPicture(const char* fileName);
  // MCX.EXE 2.99.7.2601 @ 0x00609a10 ?setGrayPicture@aButton@@QAEXPAD@Z (aButton::setGrayPicture)
  void setGrayPicture(const char* fileName);
  // MCX.EXE 2.99.7.2601 @ 0x00609ac0 ?setDownPicture@aButton@@QAEXPAD@Z (aButton::setDownPicture)
  void setDownPicture(const char* fileName);
  // MCX.EXE 2.99.7.2601 @ 0x00609b50 ?setUpPicture@aButton@@QAEXJ@Z (aButton::setUpPicture)
  void setUpPicture(int32_t artPacket);
  // MCX.EXE 2.99.7.2601 @ 0x00609c00 ?setGrayPicture@aButton@@QAEXJ@Z (aButton::setGrayPicture)
  void setGrayPicture(int32_t artPacket);
  // MCX.EXE 2.99.7.2601 @ 0x00609cb0 ?setDownPicture@aButton@@QAEXJ@Z (aButton::setDownPicture)
  void setDownPicture(int32_t artPacket);

  // The fields, after aObject's.
  aPort* upPort = nullptr;                // +0x4ac
  aPort* downPort = nullptr;              // +0x4b0 shown while it has the mouse
  aPort* grayPort = nullptr;              // +0x4b4 shown while disabled
  aCallback* leftCallback = nullptr;      // +0x4b8 the left button's (guiHeap)
  aCallback* rightCallbackValue = nullptr;  // +0x4bc the right's
  int32_t disabled = 0;                   // +0x4c0 non-zero: grayed, no events
  int32_t framed = 0;                     // +0x4c4 a raised (sunken while down) frame drawn (init: -1)

 protected:
  // The release over the button (left up: drawn first): its callback run when the cursor is still on it.
  bool releasedOver(aEvent* event, bool redraw);
};

// A title bar's close button (vtable 0x0077b7f0): the left button's up handled first.
class aCloseButton : public aButton {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x0060a010 ?handleEvent@aCloseButton@@UAEXPAVaEvent@@@Z (aCloseButton::handleEvent)
  void handleEvent(aEvent* event) override;
};

// A button that stays pushed or not, a click each (vtable 0x0077a8d8, 0x4d8 bytes made).
class aToolButton : public aButton {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4d8); }
  // MCX.EXE 2.99.7.2601 @ 0x0060a1e0 ?init@aToolButton@@UAEJJJJJPAD@Z (aToolButton::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060a210 ?handleEvent@aToolButton@@UAEXPAVaEvent@@@Z (aToolButton::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060a270 ?draw@aToolButton@@UAEXXZ (aToolButton::draw)
  void draw() override;

  int32_t pushed = 0;  // +0x4c8
  uint8_t unused4cc[0xc] = {};  // +0x4cc to the 0x4d8 made (nothing reads them)
};

// One of a spinner's arrows (vtable 0x0077a3e4): held, its callback runs at once, again after a
// second, then four times a second (timers 1 and 2).
class aSpinnerButton : public aToolButton {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x0060a8e0 ??_GaSpinnerButton@@UAEPAXI@Z (aSpinnerButton::`vector deleting destructor')
  ~aSpinnerButton() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x0060a3d0 ?handleEvent@aSpinnerButton@@UAEXPAVaEvent@@@Z (aSpinnerButton::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060a4e0 ?draw@aSpinnerButton@@UAEXXZ (aSpinnerButton::draw)
  void draw() override;
};

// An up and a down arrow, one over the other, posting 0x15 and 0x16 to its parent. Never made by the game
// (preserved).
class aSpinner : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4b4); }
  // MCX.EXE 2.99.7.2601 @ 0x0060a550 ?init@aSpinner@@UAEJJJJJPAD@Z (aSpinner::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060a910 ?destroy@aSpinner@@UAEXXZ (aSpinner::destroy)
  void destroy() override;

  aSpinnerButton* upButton = nullptr;    // +0x4ac
  aSpinnerButton* downButton = nullptr;  // +0x4b0
};
