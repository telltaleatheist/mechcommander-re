#pragma once
#include <cstdint>

#include "gui/aobject.h"

class aCallback;

// vtable 0x0077b1b8
class aButton : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4c8); }
  // MCX.EXE 2.99.7.2601 @ 0x006167f0 ??_EaButton@@UAEPAXI@Z (aButton::`vector deleting destructor'): aObject's
  ~aButton() override = default;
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

  aPort* upPort = nullptr;                // +0x4ac
  aPort* downPort = nullptr;              // +0x4b0
  aPort* grayPort = nullptr;              // +0x4b4
  aCallback* leftCallback = nullptr;      // +0x4b8
  aCallback* rightCallbackValue = nullptr;  // +0x4bc
  int32_t disabled = 0;                   // +0x4c0
  int32_t framed = 0;                     // +0x4c4

 protected:
  bool releasedOver(aEvent* event, bool redraw);
};

// vtable 0x0077b7f0
class aCloseButton : public aButton {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x0060a010 ?handleEvent@aCloseButton@@UAEXPAVaEvent@@@Z (aCloseButton::handleEvent)
  void handleEvent(aEvent* event) override;
};

// vtable 0x0077a8d8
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
  uint8_t unused4cc[0xc] = {};  // +0x4cc
};

// vtable 0x0077a3e4
class aSpinnerButton : public aToolButton {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x0060a8e0 ??_GaSpinnerButton@@UAEPAXI@Z (aSpinnerButton::`vector deleting destructor')
  ~aSpinnerButton() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x0060a3d0 ?handleEvent@aSpinnerButton@@UAEXPAVaEvent@@@Z (aSpinnerButton::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060a4e0 ?draw@aSpinnerButton@@UAEXXZ (aSpinnerButton::draw)
  void draw() override;
};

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
