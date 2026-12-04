#pragma once
// A drawing surface the interface's objects own (the original's L:\mcx\gui\Aport.cpp): a VFX window (its pixels)
// and a pane on all of it. docs/gui.md.
#include <cstddef>
#include <cstdint>

struct PANE;
struct WINDOW;

// FIX (A): a VFX WINDOW or PANE (0x14 bytes in the original) from guiHeap: a block of the original's size there and
// the port's struct beside it, cleared (heapObjectNew, docs/heaps.md), so guiHeap fills as the original's did.
void* guiHeapNewBlock(size_t size);
void guiHeapDelete(void* p);
template <typename T>
T* guiHeapNew() {
  return static_cast<T*>(guiHeapNewBlock(sizeof(T)));
}

class aPort {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x0060c400 ??2aPort@@SAPAXI@Z (aPort::operator new)
  static void* operator new(size_t size);
  // MCX.EXE 2.99.7.2601 @ 0x0060c420 ??3aPort@@SAXPAX@Z (aPort::operator delete)
  static void operator delete(void* p);

  // MCX.EXE 2.99.7.2601 @ 0x0060c440 ??0aPort@@QAE@XZ (aPort::aPort)
  aPort() = default;
  // MCX.EXE 2.99.7.2601 @ 0x0060c460 ??1aPort@@QAE@XZ (aPort::~aPort)
  // Not virtual in the original (nothing derives from aPort); virtual here only so `delete` is clean C++. Calls
  // destroy directly.
  virtual ~aPort();

  // The vtable (0x0077aa20): init(w, h), destroy, resize.
  // MCX.EXE 2.99.7.2601 @ 0x0060c470 ?init@aPort@@UAEJJJ@Z (aPort::init)
  virtual int32_t init(int32_t w, int32_t h);
  // MCX.EXE 2.99.7.2601 @ 0x0060ca70 ?destroy@aPort@@UAEXXZ (aPort::destroy)
  virtual void destroy();
  // MCX.EXE 2.99.7.2601 @ 0x0060cad0 ?resize@aPort@@UAEJJJ@Z (aPort::resize)
  virtual int32_t resize(int32_t w, int32_t h);

  // MCX.EXE 2.99.7.2601 @ 0x0060c580 ?init@aPort@@QAEJJ@Z (aPort::init)
  int32_t init(int32_t artPacket);
  // MCX.EXE 2.99.7.2601 @ 0x0060c6e0 ?init@aPort@@QAEJPAD@Z (aPort::init)
  int32_t init(const char* fileName);
  // MCX.EXE 2.99.7.2601 @ 0x0060cb40 ?copyTo@aPort@@QAEXPAU_pane@@JJH@Z (aPort::copyTo)
  void copyTo(PANE* target, int32_t x, int32_t y, int32_t transparent);
  // MCX.EXE 2.99.7.2601 @ 0x0060cba0 ?width@aPort@@QAEJXZ (aPort::width)
  int32_t width() { return widthValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060cbb0 ?height@aPort@@QAEJXZ (aPort::height)
  int32_t height() { return heightValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060cbc0 ?bitmap@aPort@@QAEPAU_window@@XZ (aPort::bitmap)
  WINDOW* bitmap() { return bitmapValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060cbd0 ?bits@aPort@@QAEPAXXZ (aPort::bits)
  void* bits();
  // MCX.EXE 2.99.7.2601 @ 0x0060cbe0 ?frame@aPort@@QAEPAU_pane@@XZ (aPort::frame)
  PANE* frame() { return frameValue; }

  int32_t widthValue = -1;          // +0x04
  int32_t heightValue = -1;         // +0x08
  WINDOW* bitmapValue = nullptr;    // +0x0c from guiHeap; its pixels from guiHeap too (the screen's: the screen's)
  PANE* frameValue = nullptr;       // +0x10 from guiHeap, on all of the window
};

// A text box's port (vtable 0x0077b300): an aPort whose pixels come from the C library (malloc), not guiHeap, made
// for a scrolling text box taller than the box. Its window and pane come from guiHeap as aPort's do.
class aScrollPort : public aPort {
 public:
  // Not in the original (aPort's destructor runs, after destroy); here so a port deleted without destroy frees its
  // pixels with free, not guiHeap's.
  ~aScrollPort() override { aScrollPort::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x0060cbf0 ?init@aScrollPort@@UAEJJJ@Z (aScrollPort::init)
  int32_t init(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060cce0 ?destroy@aScrollPort@@UAEXXZ (aScrollPort::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0060cd30 ?resize@aScrollPort@@UAEJJJ@Z (aScrollPort::resize)
  int32_t resize(int32_t w, int32_t h) override;
};

extern aPort* screenPort;  // 0x007aa7d0 the screen's port, its pixels the screen buffer (aLockScreen)
