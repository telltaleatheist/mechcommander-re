#pragma once
#include <cstddef>
#include <cstdint>

#include "gui/aobject.h"
#include "gui/aport.h"

class UserHeap;

extern UserHeap* logisticsHeap;

// FIX (A): docs/fixes.md (lPort).
void* logisticsHeapNewBlock(size_t size);
void logisticsHeapDelete(void* p);

// vtable 0x007811a8
class lPort : public aPort {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00710570 ??2lPort@@SAPAXI@Z (lPort::operator new)
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x00710590 ??3lPort@@SAXPAX@Z (lPort::operator delete)
  static void operator delete(void* p);

  lPort() {
    widthValue = 0;
    heightValue = 0;
  }
  ~lPort() override { lPort::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x007105b0 ?init@lPort@@QAEJJJH@Z (lPort::init)
  int32_t init(int32_t w, int32_t h, int32_t withPixels);
  // MCX.EXE 2.99.7.2601 @ 0x007106d0 ?init@lPort@@QAEJPAD@Z (lPort::init)
  int32_t init(const char* fileName);
  using aPort::init;
  // MCX.EXE 2.99.7.2601 @ 0x00710890 ?resize@lPort@@UAEJJJ@Z (lPort::resize)
  int32_t resize(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x00710910 ?destroy@lPort@@UAEXXZ (lPort::destroy)
  void destroy() override;
};

// vtable 0x00780f40
class lObject : public aObject {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00710d40 ??2lObject@@SAPAXI@Z (lObject::operator new)
  // FIX (A): docs/fixes.md (lObject::operator new).
  static void* newBlock(size_t size, uint32_t originalSize) noexcept;
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4bc); }
  // MCX.EXE 2.99.7.2601 @ 0x00710d60 ??3lObject@@SAXPAX@Z (lObject::operator delete)
  static void operator delete(void* p);

  lObject() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006d43d0 ??_ElObject@@UAEPAXI@Z (lObject::`vector deleting destructor'): lObject's
  ~lObject() override { lObject::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x00710970 ?init@lObject@@QAEJJJJJPADPAVlPort@@@Z (lObject::init)
  int32_t init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name, lPort* displayPort);
  using aObject::init;
  // MCX.EXE 2.99.7.2601 @ 0x00710b10 ?destroy@lObject@@UAEXXZ (lObject::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00710d30 ?lport@lObject@@QAEPAVlPort@@XZ (lObject::lport)
  lPort* lport() { return lportValue; }
  // MCX.EXE 2.99.7.2601 @ 0x00710d80 ?draw@lObject@@UAEXXZ (lObject::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x00710e20 ?display@lObject@@UAEXXZ (lObject::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x00710fe0 ?resize@lObject@@UAEXJJ@Z (lObject::resize)
  void resize(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x00711040 ?FillBox@lObject@@QAEXFFFFE@Z (lObject::FillBox)
  void FillBox(int16_t left, int16_t top, int16_t right, int16_t bottom, uint8_t color);
  // MCX.EXE 2.99.7.2601 @ 0x007110a0 ?setBackground@lObject@@UAEJPAD@Z (lObject::setBackground)
  int32_t setBackground(const char* fileName) override;
  using aObject::setBackground;

  lPort* lportValue = nullptr;      // +0x4ac
  lPort* displayPort = nullptr;     // +0x4b0
  lPort* lbackground = nullptr;     // +0x4b4
  int32_t field4b8 = 0;             // +0x4b8
};
