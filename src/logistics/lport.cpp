// The logistics screens' window and drawing surface (the original's L:\mcx\logistics\lport.cpp): docs/gui.md,
// "Logistics objects".
#include "logistics/lport.h"

#include <cstdio>
#include <cstring>

#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Vfx/vfx.h"
#include "gui/aanim.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "gui/winput.h"

UserHeap* logisticsHeap = nullptr;

void* logisticsHeapNewBlock(size_t size) { return heapObjectNew(logisticsHeap, size, 0x14); }
void logisticsHeapDelete(void* p) { heapObjectDelete(logisticsHeap, p); }

namespace {
template <typename T>
T* logisticsHeapNew() {
  return static_cast<T*>(logisticsHeapNewBlock(sizeof(T)));
}
}  // namespace

void* lPort::operator new(size_t size) noexcept { return heapObjectNew(logisticsHeap, size, 0x14); }
void lPort::operator delete(void* p) { heapObjectDelete(logisticsHeap, p); }

// A w by h window and a pane on all of it, made again whatever the size (the old ones freed). Its pixels only when
// asked (every caller asks), the screen's port never. 3: no memory.
int32_t lPort::init(int32_t w, int32_t h, int32_t withPixels) {
  if (WINDOW* old = bitmapValue) {
    if (old->buffer) logisticsHeap->free(old->buffer);
    logisticsHeapDelete(old);
  }
  WINDOW* window = logisticsHeapNew<WINDOW>();
  bitmapValue = window;
  if (!window) return 3;
  window->x_max = w - 1;
  window->y_max = h - 1;
  window->stencil = nullptr;
  window->shadow = nullptr;
  // Not asked for, the original's pixels are whatever the block held (here none).
  if (withPixels != 0 && this != screenPort) {
    window->buffer = static_cast<uint8_t*>(logisticsHeap->malloc(uint32_t(w * h)));
    if (!window->buffer) return 3;
  }
  if (frameValue) logisticsHeapDelete(frameValue);
  frameValue = logisticsHeapNew<PANE>();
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

// An 8-bit picture file (a TGA: the width and height at +0xc and +0xe, the pixels at +0x312) from <artPath>, else
// the name as given, at its size. Unlike aPort's, no "x_" file on planet 1. -2: not read; 3: no memory.
int32_t lPort::init(const char* fileName) {
  File file;
  char path[252];
  // FIX (A): snprintf; the original's sprintf and strcpy ran a long name on past the 252 bytes.
  std::snprintf(path, sizeof path, "%s%s", artPath, fileName);
  if (file.open(path, READ, 50) != 0) {
    std::snprintf(path, sizeof path, "%s", fileName);
    if (file.open(path, READ, 50) != 0) {
      char message[256];
      std::snprintf(message, sizeof message, "Error reading '%s'", fileName);  // FIX (A), as above
      GeneralMsg(message);
      return -2;
    }
  }
  const uint32_t size = file.fileSize();
  if (size == 0) {
    char message[256];
    std::snprintf(message, sizeof message, "Error reading '%s'", fileName);
    GeneralMsg(message);
    return -2;
  }
  uint8_t* data = static_cast<uint8_t*>(logisticsHeap->malloc(size));
  if (!data) return 3;
  file.read(data, int32_t(size));
  file.close();
  // FIX (A): a file too short for its header or its pixels: the missing bytes read as 0 and nothing is copied past
  // its end (the original read on into the heap).
  int16_t w = 0, h = 0;
  if (size >= 0x10) {
    std::memcpy(&w, data + 0xc, 2);
    std::memcpy(&h, data + 0xe, 2);
  }
  // Quirk (kept): a size that can't be made leaves the file's memory unfreed.
  if (const int32_t error = init(int32_t(w), int32_t(h), -1)) return error;
  uint32_t count = uint32_t(int32_t(h) * int32_t(w));
  const uint32_t has = size > 0x312 ? size - 0x312 : 0;
  if (count > has) count = has;
  std::memcpy(frameValue->window->buffer, data + 0x312, count);
  logisticsHeap->free(data);
  return 0;
}

// A new size: new pixels (not kept; the screen's port keeps its own), the window and pane made to fit.
int32_t lPort::resize(int32_t w, int32_t h) {
  if (this != screenPort) {
    WINDOW* window = bitmapValue;
    if (window->buffer) logisticsHeap->free(window->buffer);
    window->buffer = static_cast<uint8_t*>(logisticsHeap->malloc(uint32_t(w * h)));
  }
  heightValue = h;
  frameValue->window = bitmapValue;
  frameValue->x1 = w - 1;
  frameValue->y1 = h - 1;
  bitmapValue->x_max = w - 1;
  bitmapValue->y_max = h - 1;
  widthValue = w;
  return 0;
}

// The pixels, window and pane freed; the size left as it was (aPort's destructor then sets it to -1).
void lPort::destroy() {
  if (WINDOW* window = bitmapValue) {
    if (window->buffer) logisticsHeap->free(window->buffer);
    logisticsHeapDelete(window);
    bitmapValue = nullptr;
  }
  if (frameValue) {
    logisticsHeapDelete(frameValue);
    frameValue = nullptr;
  }
}

void* lObject::newBlock(size_t size, uint32_t originalSize) noexcept {
  return heapObjectNew(logisticsHeap, size, originalSize);
}
void lObject::operator delete(void* p) { heapObjectDelete(logisticsHeap, p); }

// aObject::init's work with its port an lPort (from the logistics heap, as its frame), or none of its own when one is
// given (kept at +0x4b0). The drop targets and aObject's port are left as they were. Non-zero: no memory.
int32_t lObject::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char*, lPort* given) {
  xValue = atX;
  maxX = atX;
  normalX = atX;
  iconX = atX;
  savedX = atX;
  widthValue = w;
  lportValue = nullptr;  // not freed (an init over another leaks it)
  displayPort = nullptr;
  heightValue = h;
  yValue = atY;
  maxW = w;
  maxH = h;
  maxY = atY;
  normalW = w;
  normalH = h;
  normalY = atY;
  iconW = w;
  iconH = h;
  iconY = atY;
  slide = 0;
  savedY = atY;
  stateValue = 0;
  showing = -1;
  draggingValue = 0;
  transparent = 0;
  backColorValue = 0xff;
  field4b8 = 0;
  if (!given) {
    lportValue = new lPort;
    // FIX (A): with the heap full the original initializes no port (a crash); here that's no memory.
    if (!lportValue) return 3;
    if (const int32_t error = lportValue->init(w, h, -1)) return error;
  } else {
    displayPort = given;
  }
  if (frameValue) {
    // FIX (A): the original frees its frame (from the logistics heap) to the C library, a crash; here to its heap.
    logisticsHeapDelete(frameValue);
    frameValue = nullptr;
  }
  frameValue = logisticsHeapNew<PANE>();
  if (!frameValue) return 3;
  frameValue->window = screenPort->bitmap();
  frameValue->x0 = atX;
  frameValue->y0 = atY;
  // Quirk (kept, as aObject's): one past the right and bottom edges, until the first moveTo.
  frameValue->x1 = atX + w;
  hidden = 0;
  frameValue->y1 = atY + h;
  hideDirection = 3;
  if (paintRoutine) paintRoutine = nullptr;
  if (eventRoutine) eventRoutine = nullptr;
  numChildren = 0;
  parent = nullptr;
  depthValue = 0;
  animationValue = nullptr;  // not freed (an init over another leaks them, as aObject's)
  animating = 0;
  iconValue = nullptr;
  backgroundPort = nullptr;
  lbackground = nullptr;
  field58 = -1;
  return 0;
}

// Its timers, port, frame, backgrounds, icon and animation freed, its children taken out and deleted (see the quirk),
// out of its parent, and let go of by the application.
void lObject::destroy() {
  application->RemoveTimers(this);
  if (lPort* p = lportValue) {
    p->destroy();
    delete p;
    lportValue = nullptr;
  }
  if (frameValue) {
    logisticsHeapDelete(frameValue);
    frameValue = nullptr;
  }
  if (aPort* p = backgroundPort) {
    p->destroy();
    delete p;
    backgroundPort = nullptr;
  }
  if (lPort* p = lbackground) {
    p->destroy();
    delete p;
    lbackground = nullptr;
  }
  if (aAnimation* a = iconValue) {
    a->destroy();
    delete a;
    iconValue = nullptr;
  }
  if (aAnimation* a = animationValue) {
    a->destroy();
    delete a;
    animationValue = nullptr;
  }
  // Quirk (kept): the first child is taken out, then the new first is deleted (which takes itself out), and so on.
  // So with two or more children the first is left undeleted (out of the tree, its memory kept), and each turn after
  // the first takes out the child just deleted (no longer listed, so nothing happens). With one, removeChild leaves
  // it in the list's first place and it is deleted. docs/discoveries.md.
  if (numChildren > 0) {
    aObject* c = childList[0];
    do {
      removeChild(c);
      c = childList[0];
      if (c) delete c;
    } while (numChildren > 0);
  }
  if (parent) parent->removeChild(this);
  parent = nullptr;
  animating = 0;
  if (application->grabbedObject() == this) application->release();
  if (application->textObject() == this) application->releaseText();
  if (application->modalObject() == this) application->clearModal();
  if (application->currentObject() == this) {
    int32_t cx, cy;
    winput::cursorPos(&cx, &cy);  // GetCursorPos and MapWindowPoints (FIX (A), docs/input.md)
    application->setCurrentObject(events.screenWindow->findObject(cx, cy));
  }
}

// Into its own port: iconized, the icon; else its background (color 0 left out) and its animation (when started),
// then its paint routine and its children's draw.
void lObject::draw() {
  const int32_t st = stateValue;
  // FIX (A): with no port of its own (one given to init), the original draws through a null port; nothing here.
  PANE* pane = lportValue ? lportValue->frame() : nullptr;
  aAnimation* a;
  if (st == 2) {
    a = iconValue;
  } else {
    if (lbackground && pane) lbackground->copyTo(pane, 0, 0, -1);
    a = animationValue;
    if (animating == 0) a = nullptr;
  }
  // FIX (A): iconized with no icon, the original draws through a null animation; nothing here.
  if (a && pane) a->draw(pane, 0, 0);
  if (st != 2) {
    paint();
    for (int32_t i = 0, n = numChildren; i < n; ++i) childList[i]->draw();
  }
}

// aObject::display's work with its own port: the animation drawn into it, a slide moved on a step, then the port (if
// it has one) copied onto its frame and, unless iconized, its children shown.
void lObject::display() {
  if (showing == 0) return;
  if (IsHidden() != 0 && slide == 0) return;
  if (stateValue == 2) {
    if (iconValue) draw();
  } else if (aAnimation* a = animationValue) {
    if (lportValue) a->draw(lportValue->frame(), 0, 0);  // FIX (A): no port, as draw
    draw();
  }
  if (slide != 0) {
    if (hideDirection == 0 || hideDirection == 2)
      moveTo(x() + slide, y(), -1);
    else
      moveTo(x(), y() + slide, -1);
    bool done = false;
    if (hidden != 0) {
      done = rectIntersect(0, 0, application->width(), application->height()) == 0;
    } else {
      bool back = false;
      if (slide < 0)
        back = savedX >= globalX() && savedY >= globalY();
      else
        back = savedX <= globalX() && savedY <= globalY();
      if (back) {
        moveTo(savedX - parent->globalX(), savedY - parent->globalY(), -1);
        done = true;
      }
    }
    if (done) slide = 0;
  }
  if (lportValue) lportValue->copyTo(frameValue, 0, 0, transparent);
  if (stateValue != 2)
    for (int32_t i = 0, n = numChildren; i < n; ++i) childList[i]->display();
}

// A new size (positive, and different; no grid): its port and frame made that size.
void lObject::resize(int32_t w, int32_t h) {
  if (w <= 0 || h <= 0 || (w == widthValue && h == heightValue)) return;
  if (lportValue) lportValue->resize(w, h);
  widthValue = w;
  heightValue = h;
  frameValue->x1 = frameValue->x0 - 1 + w;
  frameValue->y1 = frameValue->y0 - 1 + h;
}

// A rectangle of its port wiped to the color (a pane copied from the port's, its sides the arguments).
void lObject::FillBox(int16_t l, int16_t t, int16_t r, int16_t b, uint8_t color) {
  if (!lportValue) return;  // FIX (A): no port of its own, as draw
  PANE pane = *lportValue->frame();
  pane.x0 = l;
  pane.y0 = t;
  pane.x1 = r;
  pane.y1 = b;
  VFX_pane_wipe(&pane, color);
}

// A new background lPort, from a picture file.
int32_t lObject::setBackground(const char* fileName) {
  if (lPort* p = lbackground) {
    p->destroy();
    delete p;
    lbackground = nullptr;
  }
  lbackground = new lPort;
  if (!lbackground) Fatal(0, "Not enough memory to create background port", nullptr);
  return lbackground->init(fileName);
}
