#pragma once
#include <cstddef>
#include <cstdint>

struct PANE;
struct WINDOW;

// FIX (A): docs/fixes.md (WINDOW).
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
  virtual ~aPort();

  // vtable 0x0077aa20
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
  WINDOW* bitmapValue = nullptr;    // +0x0c
  PANE* frameValue = nullptr;       // +0x10
};

// vtable 0x0077b300
class aScrollPort : public aPort {
 public:
  ~aScrollPort() override { aScrollPort::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x0060cbf0 ?init@aScrollPort@@UAEJJJ@Z (aScrollPort::init)
  int32_t init(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x0060cce0 ?destroy@aScrollPort@@UAEXXZ (aScrollPort::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0060cd30 ?resize@aScrollPort@@UAEJJJ@Z (aScrollPort::resize)
  int32_t resize(int32_t w, int32_t h) override;
};

extern aPort* screenPort;  // 0x007aa7d0
