#include "gui/scrlpane.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Vfx/vfx.h"
#include "crt/ftol.h"
#include "gui/afont.h"
#include "gui/asystem.h"
#include "gui/events.h"

ScrollPaneDrag scrollPaneDrag;

namespace {
constexpr int32_t BAR = 13;

lPort* barPicture(const char* name) {
  lPort* p = new lPort;
  if (!p) return nullptr;  // FIX (A): docs/fixes.md (init).
  char path[256];
  std::snprintf(path, sizeof path, "%slogart\\%s", artPath, name);
  p->init(path);
  return p;
}

uint32_t barSize(lPort* bar) {
  return bar && bar->bitmap() && bar->bitmap()->buffer ? uint32_t(bar->width() * bar->height()) : 0;
}

// FIX (A): docs/fixes.md (copyInto).
void copyInto(uint8_t* to, uint32_t size, int64_t at, const uint8_t* from, uint32_t n) {
  if (!to || !from) return;
  int64_t first = 0, last = int64_t(n);
  if (at < 0) first = -at;
  if (at + last > int64_t(size)) last = int64_t(size) - at;
  if (first < last) std::memcpy(to + at + first, from + first, size_t(last - first));
}

// FIX (A): docs/fixes.md (copyPicture).
void copyPicture(lPort* p, uint8_t* bar, uint32_t size, int64_t at) {
  if (!p || !p->frame()) return;
  copyInto(bar, size, at, p->frame()->window->buffer, uint32_t(p->height() * p->width()));
}

// FIX (A): docs/fixes.md (scrlpane).
void copyLoaded(lPort* p, PANE* to, int32_t atX, int32_t atY) {
  if (p && p->frame()) p->copyTo(to, atX, atY, -1);
}
}  // namespace

void ScrollPane::operator delete(void* p) { heapObjectDelete(logisticsHeap, p); }

void ScrollPane::init() {
  barPixels = nullptr;
  backPort = nullptr;
  fullPort = nullptr;
  barPort = nullptr;
  sliderHeight = -1;
  sliderTop = 0;
  sliderPixels = nullptr;
  sliderBytes = 0;
  childOffset = 0;
  scale = 0.0f;
  scrollPos = 0.0f;
  maxScroll = 0.0f;
  sliderMaxTop = 0;
  field4e8 = -1;
}

int32_t ScrollPane::init(int32_t w, int32_t h, int32_t atX, int32_t atY, const char* backgroundName) {
  lPort* background = nullptr;
  if (backgroundName) {
    background = new lPort;
    if (background) background->init(backgroundName);  // FIX (A): docs/fixes.md (ScrollPane::init).
  }
  init(w, h, atX, atY, background);
  delete background;
  return 0;
}

void ScrollPane::init(int32_t w, int32_t h, int32_t atX, int32_t atY, lPort* background) {
  lportValue = nullptr;
  frameValue = nullptr;
  lPort* content = new lPort;
  fullPort = content;
  Assert(content != nullptr, 0, " not enough memory for fullPane buffer ", nullptr);
  if (!content) return;  // FIX (A): docs/fixes.md (ScrollPane::init).
  content->init(w - BAR, h, -1);
  VFX_pane_wipe(content->frame(), 0x10);
  lPort* picture = new lPort;
  if (background) {
    delete backPort;
    backPort = new lPort;
    if (backPort) {  // FIX (A): docs/fixes.md (ScrollPane::init).
      backPort->init(background->width(), background->height(), -1);
      copyLoaded(background, backPort->frame(), 0, 0);  // FIX (A): docs/fixes.md (ScrollPane::init).
    }
  }
  const int32_t error = lObject::init(atX, atY, w, h, nullptr, content);
  Assert(error == 0, 0, " could not initialize ScrollPane ", nullptr);
  lportValue = fullPort;
  barPort = new lPort;
  Assert(barPort != nullptr, 0, " not enought memory to allocate slider control ", nullptr);
  if (!barPort || !picture) {  // FIX (A): docs/fixes.md (ScrollPane::init).
    delete picture;
    return;
  }
  barPort->init(BAR, h, -1);
  char path[256];
  std::snprintf(path, sizeof path, "%slogart\\scroll.tga", artPath);
  if (barPixels) logisticsHeap->free(barPixels);
  const uint32_t bytes = uint32_t(h * BAR);
  barPixels = static_cast<uint8_t*>(logisticsHeap->malloc(bytes));
  picture->init(path);
  // FIX (A): docs/fixes.md (ScrollPane::init).
  if (picture->height() != 0) {
    const int32_t tiles = h / picture->height() - 1;
    for (int32_t i = 0; i < tiles; ++i) copyLoaded(picture, barPort->frame(), 0, picture->height() * i + 1);
  }
  std::snprintf(path, sizeof path, "%slogart\\supbup.tga", artPath);
  picture->init(path);
  copyLoaded(picture, barPort->frame(), 0, 0);
  picture->destroy();
  std::snprintf(path, sizeof path, "%slogart\\sdnbup.tga", artPath);
  picture->init(path);
  copyLoaded(picture, barPort->frame(), 0, h - 15);
  delete picture;
  if (barPixels) std::memcpy(barPixels, barPort->frame()->window->buffer, bytes);  // FIX (A): docs/fixes.md (ScrollPane::init).
  setUpSlider();
  setScrollPos(0.0f);
  ShowGUIWindow(0);
  setDepth(100);
}

void ScrollPane::destroy() {
  lportValue = nullptr;
  lObject::destroy();
  if (barPixels) {
    logisticsHeap->free(barPixels);
    barPixels = nullptr;
  }
  if (lPort* p = fullPort) {
    p->destroy();
    delete p;
    fullPort = nullptr;
  }
  if (lPort* p = barPort) {
    p->destroy();
    delete p;
    barPort = nullptr;
  }
  if (sliderPixels) {
    logisticsHeap->free(sliderPixels);
    sliderPixels = nullptr;
  }
  if (backPort) {
    delete backPort;
    backPort = nullptr;
  }
}

void ScrollPane::setScrollPos(float percent) {
  scrollPos = percent;
  if (percent > maxScroll) scrollPos = maxScroll;
  if (!(scrollPos >= 0.0f)) scrollPos = 0.0f;
  if (sliderHeight == 0) return;
  eraseSlider();
  const int32_t top =
      crt_ftol(double(heightValue - 32) * double(0.01f) * double(scrollPos) + double(16.0f));
  setChildren();
  sliderTop = top;
  copyInto(barSize(barPort) ? barPort->bitmap()->buffer : nullptr, barSize(barPort), int64_t(top) * BAR, sliderPixels,
           sliderBytes);  // FIX (A): docs/fixes.md (ScrollPane::setScrollPos).
}

void ScrollPane::setSliderPos(int32_t top) {
  if (sliderHeight == 0) return;
  if (top > sliderMaxTop) top = sliderMaxTop;
  if (top < 16) top = 16;
  eraseSlider();
  sliderTop = top;
  const double percent = double(top - 16) / double(heightValue - 32) * 100.0;
  scrollPos = float(percent);
  if (percent > double(maxScroll)) scrollPos = maxScroll;
  setChildren();
  copyInto(barSize(barPort) ? barPort->bitmap()->buffer : nullptr, barSize(barPort), int64_t(sliderTop) * BAR,
           sliderPixels, sliderBytes);  // FIX (A): docs/fixes.md (ScrollPane::setSliderPos).
}

void ScrollPane::setChildren() {
  field4e8 = -1;
  for (int32_t i = 0; i < numberOfChildren(); ++i) {
    aObject* c = child(i);
    const int32_t offset = getScrollOffset();
    c->moveTo(c->x(), childOffset - offset + c->y(), 0);
  }
  childOffset = getScrollOffset();
}

void ScrollPane::display() {
  if (IsShowing() == 0) return;
  if (backPort) backPort->copyTo(frameValue, 0, 0, -1);
  if (fullPort) fullPort->copyTo(frameValue, 0, crt_ftol(-(double(scrollPos) * double(scale))), -1);
  // FIX (A): docs/fixes.md (ScrollPane::display).
  if (barPort) barPort->copyTo(frameValue, widthValue - BAR, 0, -1);
}

void ScrollPane::setUpSlider() {
  const int32_t h = heightValue;
  if (fullPort->height() <= h) {
    sliderHeight = 0;
    return;
  }
  if (sliderPixels) logisticsHeap->free(sliderPixels);
  const float paneHeight = float(h);
  const int32_t thumb = crt_ftol(double(paneHeight) / double(fullPort->height()) * double(h - 32));
  sliderHeight = thumb;
  sliderTop = 16;
  if (thumb < 3) sliderHeight = 3;
  const int32_t rows = sliderHeight;
  const uint32_t bytes = uint32_t(rows * BAR);
  sliderBytes = bytes;
  uint8_t* p = static_cast<uint8_t*>(logisticsHeap->malloc(bytes));
  sliderPixels = p;
  if (!p) return;  // FIX (A): docs/fixes.md (ScrollPane::setUpSlider).
  if (rows > 0) {
    static const uint8_t row[BAR] = {0x35, 0x10, 0x1c, 0x1a, 0x1a, 0x1a, 0x1a, 0x1a, 0x1a, 0x1a, 0x17, 0x10, 0x35};
    std::memcpy(p, row, BAR);
    for (int32_t i = 1; i < rows; ++i) std::memcpy(p + i * BAR, p, BAR);
  }
  std::memset(p + 3, 0x1c, 8);
  std::memset(p + bytes - 11, 0x17, 9);
}

void ScrollPane::setDisplayPort(lPort* port, int32_t deleteOld, int32_t keepPlace) {
  if (deleteOld != 0 && fullPort) delete fullPort;
  if (!port) {
    fullPort = nullptr;
    lportValue = nullptr;
    return;
  }
  fullPort = port;
  lportValue = port;
  const float perPercent = float(double(port->height()) * 0.01);
  scale = perPercent;
  maxScroll = float(double(port->height() - heightValue) / double(perPercent));
  float keep = 0.0f;
  if (keepPlace == 0 && height() <= port->height())
    keep = float(double(float(childOffset)) / double(port->height()) * double(100.0f));
  childOffset = 0;
  eraseSlider();
  setUpSlider();
  setScrollPos(0.0f);
  sliderMaxTop = heightValue - sliderHeight - 16;
  if (keep != 0.0f) setScrollPos(keep);
}

void ScrollPane::eraseSlider() {
  if (sliderHeight == 0) return;
  // FIX (A): docs/fixes.md (ScrollPane::eraseSlider).
  const uint32_t size = barSize(barPort);
  copyInto(size ? barPort->bitmap()->buffer : nullptr, size, 0, barPixels, uint32_t(std::max(height(), 0) * BAR));
}

namespace {
float percentOf(int32_t pixels, int32_t contentHeight) {
  const float f = float(pixels);
  return float(double(f) / double(contentHeight) * double(100.0f));
}

bool passToChild(aObject* pane, aEvent* e) {
  for (int32_t i = 0; i < pane->numberOfChildren(); ++i) {
    aObject* c = pane->child(i);
    if (c->globalX() <= e->x && e->x <= c->globalX() + c->width() && c->globalY() <= e->y &&
        e->y <= c->globalY() + c->height()) {
      pane->child(i)->handleEvent(e);
      return true;
    }
  }
  return false;
}
}  // namespace

void ScrollPane::handleEvent(aEvent* e) {
  if (!fullPort) return;
  switch (e->type) {
    case EVENT_LEFT_DOWN: {
      if (e->x <= globalX() - BAR + widthValue || globalX() + widthValue <= e->x) {
        const int32_t ey = e->y;
        for (int32_t i = 0; i < numberOfChildren(); ++i) {
          aObject* c = child(i);
          if (c->globalY() <= ey && ey <= c->globalY() + c->height()) {
            c->handleEvent(e);
            return;
          }
        }
        return;
      }
      application->grab(this);
      const int32_t ey = e->y;
      if (globalY() + 16 <= ey) {
        if (ey <= globalY() - 16 + heightValue) {
          if (globalY() + sliderTop < ey && ey < globalY() + sliderHeight + sliderTop) {
            scrollPaneDrag.lastY = ey;
            scrollPaneDrag.draggingThumb = 1;
            return;
          }
          const int32_t top = sliderTop;
          if (globalY() + 16 + top <= ey)
            setSliderPos(sliderHeight + top);
          else
            setSliderPos(top - sliderHeight);
          return;
        }
        lPort* pressed = barPicture("lscsb04.tga");
        if (pressed && pressed->frame())  // FIX (A): docs/fixes.md (ScrollPane::handleEvent).
          copyPicture(pressed, barPixels, barSize(barPort),
                      int64_t(height()) * BAR - int64_t(pressed->height()) * pressed->width());
        delete pressed;
        application->AddTimer(this, 6, 200, 0, 0, 0);
        if (child(0) == nullptr) {
          setSliderPos(guiFonts.blackFont->height() + sliderTop);
          scrollPaneDrag.arrowHeld = 2;
          return;
        }
        const int32_t rowH = child(0)->height();
        const int32_t offset = getScrollOffset();
        // FIX (A): docs/fixes.md (ScrollPane::handleEvent).
        if (rowH != 0) {
          const int32_t rows = offset / rowH + (offset % rowH == 0 ? 1 : 2);
          setScrollPos(percentOf(rowH * rows, fullPort->height()));
        }
        scrollPaneDrag.arrowHeld = 2;
        return;
      }
      lPort* pressed = barPicture("lscsb03.tga");
      copyPicture(pressed, barPixels, barSize(barPort), 0);
      delete pressed;
      scrollPaneDrag.arrowHeld = 1;
      application->AddTimer(this, 6, 200, 0, 0, 0);
      if (child(0) == nullptr) {
        setSliderPos(sliderTop - guiFonts.blackFont->height());
        return;
      }
      const int32_t offset = getScrollOffset();
      const int32_t rowH = child(0)->height();
      if (rowH == 0) return;  // FIX (A): docs/fixes.md (ScrollPane::handleEvent).
      int32_t rows = offset / rowH;
      if (offset % rowH == 0) rows--;
      setScrollPos(percentOf(rowH * rows, fullPort->height()));
      return;
    }
    case EVENT_LEFT_UP: {
      application->RemoveTimer(this, 6);
      if (application->grabbedObject()) {
        application->release();
        scrollPaneDrag.draggingThumb = 0;
        scrollPaneDrag.lastY = -1;
      }
      if (globalX() - 14 + widthValue <= e->x) {
        if (scrollPaneDrag.arrowHeld == 1) {
          application->release();
          scrollPaneDrag.arrowHeld = 0;
          lPort* up = barPicture("supbup.tga");
          copyPicture(up, barPixels, barSize(barPort), 0);
          delete up;
        } else if (scrollPaneDrag.arrowHeld == 2) {
          application->release();
          scrollPaneDrag.arrowHeld = 0;
          lPort* down = barPicture("sdnbup.tga");
          if (down && down->frame())  // FIX (A): docs/fixes.md (ScrollPane::handleEvent).
            copyPicture(down, barPixels, barSize(barPort),
                        int64_t(height()) * BAR - int64_t(down->height()) * down->width());
          delete down;
        } else {
          return;
        }
        setScrollPos(scrollPos);
        if (parent) parent->draw();  // FIX (A): docs/fixes.md (ScrollPane::handleEvent).
        return;
      }
      passToChild(this, e);
      return;
    }
    case EVENT_MOUSE_MOVE:
      if (application->grabbedObject()) {
        if (scrollPaneDrag.arrowHeld != 0 || scrollPaneDrag.draggingThumb == 0) return;
        const int32_t ey = e->y;
        setSliderPos(sliderTop - scrollPaneDrag.lastY + ey);
        scrollPaneDrag.lastY = ey;
        if (parent) parent->draw();  // FIX (A): docs/fixes.md (ScrollPane::handleEvent).
        return;
      }
      if (globalX() - 14 + widthValue <= e->x) return;
      passToChild(this, e);
      return;
    case EVENT_KEY_UP:
    case EVENT_KEY_DOWN:
      if (parent) parent->handleEvent(e);  // FIX (A): docs/fixes.md (ScrollPane::handleEvent).
      return;
    case EVENT_TIMER: {
      const bool up = e->y < globalY() + 16;
      if (child(0) == nullptr) {
        if (up)
          setSliderPos(sliderTop - guiFonts.blackFont->height());
        else
          setSliderPos(guiFonts.blackFont->height() + sliderTop);
        return;
      }
      const int32_t rowH = child(0)->height();
      const int32_t offset = getScrollOffset();
      if (rowH == 0) return;  // FIX (A): docs/fixes.md (ScrollPane::handleEvent).
      int32_t rows;
      if (up) {
        rows = offset / rowH + (offset % rowH == 0 ? -1 : -2);
        if (rows < 0) rows = 0;
      } else {
        rows = offset / rowH + (offset % rowH == 0 ? 1 : 2);
      }
      setScrollPos(percentOf(rowH * rows, fullPort->height()));
      return;
    }
    default:
      if (globalX() - 14 + widthValue <= e->x) return;
      passToChild(this, e);
      return;
  }
}

int32_t ScrollPane::getScrollOffset() { return crt_ftol(double(scrollPos) * double(scale)); }

int32_t ScrollPane::getScrollBottom() { return crt_ftol(double(height()) + double(scrollPos) * double(scale)); }
