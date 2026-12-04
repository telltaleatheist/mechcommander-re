// The interface's drawing surfaces (the original's L:\mcx\gui\Aport.cpp): docs/gui.md.
#include "gui/aport.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Packet.h"
#include "Lib/aError.h"
#include "Vfx/sprites.h"
#include "Vfx/vfx.h"
#include "gui/asystem.h"
#include "gui/events.h"

aPort* screenPort = nullptr;

void* aPort::operator new(size_t size) { return heapObjectNew(guiHeap, size, 0x14); }
void aPort::operator delete(void* p) { heapObjectDelete(guiHeap, p); }

void* guiHeapNewBlock(size_t size) { return heapObjectNew(guiHeap, size, 0x14); }
void guiHeapDelete(void* p) { heapObjectDelete(guiHeap, p); }

aPort::~aPort() { aPort::destroy(); }

// A w by h window (its pixels from guiHeap; the screen's port has none until aLockScreen gives it the screen's) and a
// pane on all of it, unless the size is already that. 3: no memory.
int32_t aPort::init(int32_t w, int32_t h) {
  if (w == widthValue && h == heightValue) return 0;
  if (bitmapValue) {
    if (bitmapValue->buffer) guiHeap->free(bitmapValue->buffer);
    guiHeapDelete(bitmapValue);
  }
  bitmapValue = guiHeapNew<WINDOW>();
  if (!bitmapValue) return 3;
  bitmapValue->x_max = w - 1;
  bitmapValue->y_max = h - 1;
  bitmapValue->stencil = nullptr;
  bitmapValue->shadow = nullptr;
  if (this != screenPort) {
    bitmapValue->buffer = static_cast<uint8_t*>(guiHeap->malloc(uint32_t(w * h)));
    if (!bitmapValue->buffer) return 3;
  }
  if (frameValue) guiHeapDelete(frameValue);
  frameValue = guiHeapNew<PANE>();
  if (!frameValue) return 3;
  frameValue->window = bitmapValue;
  frameValue->x0 = 0;
  frameValue->y0 = 0;
  frameValue->x1 = w - 1;
  widthValue = w;
  frameValue->y1 = h - 1;
  heightValue = h;
  return 0;
}

// The GIF in art.pak's packet, at its size.
int32_t aPort::init(int32_t artPacket) {
  if (artFile->seekPacket(artPacket) != 0) {
    Fatal(0, "Art packet not found", nullptr);
    return -1;
  }
  File file;
  if (file.open(artFile, uint32_t(artFile->getPacketSize()), 50) != 0) Fatal(0, "Cant open child file.", nullptr);
  const uint32_t size = file.fileSize();
  if (size == 0) Fatal(uint32_t(-2), "Bad child file in art.pak", nullptr);
  uint8_t* gif = static_cast<uint8_t*>(guiHeap->malloc(size));
  if (!gif) Fatal(3, "Not enough memory to read art file", nullptr);
  file.read(gif, int32_t(size));
  file.close();
  const uint32_t resolution = VFX_GIF_resolution(gif, size);
  uint8_t* work = static_cast<uint8_t*>(std::malloc(0x502e));
  if (!work) Fatal(3, "Not enough memory to decode gif file", nullptr);
  // Quirk (kept): a size that can't be made leaves the GIF and the work buffer unfreed.
  if (const int32_t error = init(int32_t(resolution >> 16), int32_t(resolution & 0xffff))) return error;
  VFX_GIF_draw(frameValue, gif, work, size);
  guiHeap->free(gif);
  std::free(work);
  return 0;
}

// An 8-bit picture file (a TGA: 18 bytes of header with the width and height at +0xc and +0xe, 768 of colors, then
// the pixels, copied as they are) from <artPath>, at its size. On planet 1 the "x_" file first. -2: not read.
int32_t aPort::init(const char* fileName) {
  File file;
  char path[252];
  bool opened = false;
  if (events.CurPlanet == 1) {
    std::snprintf(path, sizeof path, "%sx_%s", artPath, fileName);
    opened = file.open(path, READ, 50) == 0;
  }
  if (!opened) {
    std::snprintf(path, sizeof path, "%s%s", artPath, fileName);
    if (file.open(path, READ, 50) != 0) {
      std::snprintf(path, sizeof path, "%s", fileName);
      if (file.open(path, READ, 50) != 0) {
        // FIX (A): the original's message buffer is 52 bytes; a longer message ran on into its other locals.
        char message[256 + 20];
        std::snprintf(message, sizeof message, "Error reading '%s'", path);
        GeneralMsg(message);
        return -2;
      }
    }
  }
  const uint32_t size = file.fileSize();
  if (size == 0) {
    char message[256];
    std::snprintf(message, sizeof message, "Error reading '%s'", path);
    GeneralMsg(message);
    return -2;
  }
  // FIX (A): the original falls back on VirtualAlloc when malloc fails; here a failed malloc is the end.
  uint8_t* data = static_cast<uint8_t*>(std::malloc(size));
  if (!data) {
    char message[204];
    std::snprintf(message, sizeof message, " Could Not Commit %d bytes in Heap of size %d ", int32_t(size),
                  int32_t(size));
    Fatal(3, message, nullptr);
  }
  file.read(data, int32_t(size));
  file.close();
  int16_t w, h;
  std::memcpy(&w, data + 0xc, 2);
  std::memcpy(&h, data + 0xe, 2);
  if (const int32_t error = init(int32_t(w), int32_t(h))) {
    char message[1024];
    std::snprintf(message, sizeof message, "Failed trying to create a %d by %d aPort with dataBuffer", int32_t(w),
                  int32_t(h));
    Fatal(uint32_t(error), message, nullptr);
  }
  std::memcpy(frameValue->window->buffer, data + 0x312, uint32_t(int32_t(w) * int32_t(h)));
  std::free(data);
  return 0;
}

void aPort::destroy() {
  heightValue = -1;
  widthValue = -1;
  if (bitmapValue) {
    if (bitmapValue->buffer) guiHeap->free(bitmapValue->buffer);
    guiHeapDelete(bitmapValue);
    bitmapValue = nullptr;
  }
  if (frameValue) {
    guiHeapDelete(frameValue);
    frameValue = nullptr;
  }
}

// A new size: new pixels (not kept; the screen's port keeps its own), the window and pane made to fit.
int32_t aPort::resize(int32_t w, int32_t h) {
  if (this != screenPort) {
    if (bitmapValue->buffer) guiHeap->free(bitmapValue->buffer);
    bitmapValue->buffer = static_cast<uint8_t*>(guiHeap->malloc(uint32_t(w * h)));
  }
  heightValue = h;
  bitmapValue->x_max = w - 1;
  bitmapValue->y_max = h - 1;
  frameValue->window = bitmapValue;
  frameValue->x1 = w - 1;
  frameValue->y1 = h - 1;
  widthValue = w;
  return 0;
}

// The port's pixels onto the target pane at x, y: all of them, or with color 0 left out (transparent).
void aPort::copyTo(PANE* target, int32_t x, int32_t y, int32_t transparent) {
  if (transparent != 0) {
    WINDOW* window = frameValue->window;
    DrawTransparent(target, window, x, y, window->x_max + 1, window->y_max + 1);
    return;
  }
  VFX_pane_copy(frameValue, 0, 0, target, x, y, NO_COLOR);
}

void* aPort::bits() {
  if (!bitmapValue) return nullptr;
  return bitmapValue->buffer;
}

// aPort::init's work with the pixels from the C library, and made again whatever the size. 3: no memory.
int32_t aScrollPort::init(int32_t w, int32_t h) {
  if (WINDOW* old = bitmapValue) {
    if (old->buffer) std::free(old->buffer);
    guiHeapDelete(old);
  }
  WINDOW* window = guiHeapNew<WINDOW>();
  bitmapValue = window;
  if (!window) return 3;
  window->x_max = w - 1;
  window->y_max = h - 1;
  window->stencil = nullptr;
  window->shadow = nullptr;
  if (this != screenPort) {
    // FIX (A): zeroed; the original's pixels are whatever malloc held until the box is drawn (shown if it isn't).
    window->buffer = static_cast<uint8_t*>(std::calloc(size_t(w) * size_t(h), 1));
    if (!window->buffer) return 3;
  }
  if (frameValue) guiHeapDelete(frameValue);
  frameValue = guiHeapNew<PANE>();
  if (!frameValue) return 3;
  frameValue->window = window;
  frameValue->x0 = 0;
  frameValue->y0 = 0;
  widthValue = w;
  frameValue->x1 = w - 1;
  heightValue = h;
  frameValue->y1 = h - 1;
  return 0;
}

// The pixels, window and pane freed; the size left as it was (aPort's destructor then sets it to -1).
void aScrollPort::destroy() {
  if (bitmapValue) {
    if (bitmapValue->buffer) std::free(bitmapValue->buffer);
    guiHeapDelete(bitmapValue);
    bitmapValue = nullptr;
  }
  if (frameValue) {
    guiHeapDelete(frameValue);
    frameValue = nullptr;
  }
}

// aPort::resize with the pixels from the C library.
int32_t aScrollPort::resize(int32_t w, int32_t h) {
  if (this != screenPort) {
    if (bitmapValue->buffer) std::free(bitmapValue->buffer);
    bitmapValue->buffer = static_cast<uint8_t*>(std::calloc(size_t(w) * size_t(h), 1));  // FIX (A), as init's
  }
  heightValue = h;
  bitmapValue->x_max = w - 1;
  bitmapValue->y_max = h - 1;
  frameValue->window = bitmapValue;
  frameValue->x1 = w - 1;
  frameValue->y1 = h - 1;
  widthValue = w;
  return 0;
}
