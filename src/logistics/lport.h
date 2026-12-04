#pragma once
// The logistics screens' window and drawing surface (the original's L:\mcx\logistics\lport.cpp): an lPort is an
// aPort whose window, pane and pixels come from the logistics heap; an lObject is an aObject drawn into an lPort,
// made in that heap too. docs/gui.md, "Logistics objects".
#include <cstddef>
#include <cstdint>

#include "gui/aobject.h"
#include "gui/aport.h"

class UserHeap;

// globalLogPtr (0x00808634) +0x23c: the logistics heap, where every lPort, lObject and their memory live. Set by
// whoever makes the logistics screens (or a test); nothing is made in it while it is nullptr.
extern UserHeap* logisticsHeap;

// FIX (A): a VFX WINDOW or PANE (0x14 bytes in the original) from the logistics heap, as guiHeapNewBlock.
void* logisticsHeapNewBlock(size_t size);
void logisticsHeapDelete(void* p);

// vtable 0x007811a8: aPort::init(w, h) (never called on one), lPort::destroy, lPort::resize.
class lPort : public aPort {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00710570 ??2lPort@@SAPAXI@Z (lPort::operator new)
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x00710590 ??3lPort@@SAXPAX@Z (lPort::operator delete)
  static void operator delete(void* p);

  // Inline at each new: aPort's constructor, then the size 0 and no window or pane.
  lPort() {
    widthValue = 0;
    heightValue = 0;
  }
  // Inline at each delete: lPort::destroy, then aPort's destructor (which sets the size to -1).
  ~lPort() override { lPort::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x007105b0 ?init@lPort@@QAEJJJH@Z (lPort::init)
  int32_t init(int32_t w, int32_t h, int32_t withPixels);
  // MCX.EXE 2.99.7.2601 @ 0x007106d0 ?init@lPort@@QAEJPAD@Z (lPort::init)
  int32_t init(const char* fileName);
  using aPort::init;  // the vtable's init(w, h) is aPort's (pixels from guiHeap); nothing calls it on an lPort
  // MCX.EXE 2.99.7.2601 @ 0x00710890 ?resize@lPort@@UAEJJJ@Z (lPort::resize)
  int32_t resize(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x00710910 ?destroy@lPort@@UAEXXZ (lPort::destroy)
  void destroy() override;
};

// vtable 0x00780f40: aObject's with the destructor, destroy, resize, draw, setBackground(char*) and display its own.
class lObject : public aObject {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00710d40 ??2lObject@@SAPAXI@Z (lObject::operator new): from the logistics heap. FIX
  // (A): a block of the original's size there, the object beside it; each class names its size.
  static void* newBlock(size_t size, uint32_t originalSize) noexcept;
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4bc); }
  // MCX.EXE 2.99.7.2601 @ 0x00710d60 ??3lObject@@SAXPAX@Z (lObject::operator delete)
  static void operator delete(void* p);

  // Inline at each new: aObject's constructor (lObject's own fields are set by init).
  lObject() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006d43d0 ??_ElObject@@UAEPAXI@Z (lObject::`vector deleting destructor'): lObject's
  // destroy, then aObject's destructor.
  ~lObject() override { lObject::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x00710970 ?init@lObject@@QAEJJJJJPADPAVlPort@@@Z (lObject::init)
  int32_t init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name, lPort* displayPort);
  using aObject::init;  // the vtable's init (aObject's)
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

  lPort* lportValue = nullptr;      // +0x4ac its pixels (its own, made by init; or a scroll pane's content)
  lPort* displayPort = nullptr;     // +0x4b0 the port init was given in place of its own (only kept)
  lPort* lbackground = nullptr;     // +0x4b4 drawn into its port first (setBackground)
  int32_t field4b8 = 0;             // +0x4b8 init: 0; read by the logistics screens
};
