// The logistics screens' scrolling pane (the original's L:\mcx\gui\scrlpane.cpp): docs/gui.md, "The scroll pane".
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
// The bar is 13 pixels wide; each arrow 16 high (its picture 15).
constexpr int32_t BAR = 13;

// A bar picture from <artPath>logart\, in a new lPort (deleted by the caller).
lPort* barPicture(const char* name) {
  lPort* p = new lPort;
  if (!p) return nullptr;  // FIX (A): the original initializes no port (a crash)
  char path[256];
  std::snprintf(path, sizeof path, "%slogart\\%s", artPath, name);
  p->init(path);
  return p;
}

// The bar's pixels: 13 by the pane's height at init, as its clean copy (barPixels); 0 with no bar.
uint32_t barSize(lPort* bar) {
  return bar && bar->bitmap() && bar->bitmap()->buffer ? uint32_t(bar->width() * bar->height()) : 0;
}

// n bytes into a bar's pixels (size bytes) from byte at on. FIX (A): what falls outside them is left out; the
// original writes it on into the heap's other blocks (a thumb in a pane under 35 high, or one resized taller).
void copyInto(uint8_t* to, uint32_t size, int64_t at, const uint8_t* from, uint32_t n) {
  if (!to || !from) return;
  int64_t first = 0, last = int64_t(n);
  if (at < 0) first = -at;
  if (at + last > int64_t(size)) last = int64_t(size) - at;
  if (first < last) std::memcpy(to + at + first, from + first, size_t(last - first));
}

// A picture's pixels, rows of its width, into the bar's clean copy from byte at on. FIX (A): one that didn't load
// (no pane) is left out, the original copies through the null pane; and what falls outside, as copyInto.
void copyPicture(lPort* p, uint8_t* bar, uint32_t size, int64_t at) {
  if (!p || !p->frame()) return;
  copyInto(bar, size, at, p->frame()->window->buffer, uint32_t(p->height() * p->width()));
}

// A port copied onto a pane. FIX (A): one that didn't load (no pane) is left out; the original copies through it.
void copyLoaded(lPort* p, PANE* to, int32_t atX, int32_t atY) {
  if (p && p->frame()) p->copyTo(to, atX, atY, -1);
}
}  // namespace

void ScrollPane::operator delete(void* p) { heapObjectDelete(logisticsHeap, p); }

// No ports, no thumb pixels, at the top; the thumb -1 (setUpSlider decides).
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

// The pane with the named picture (if any) under its content: read into an lPort, made, then deleted. 0.
int32_t ScrollPane::init(int32_t w, int32_t h, int32_t atX, int32_t atY, const char* backgroundName) {
  lPort* background = nullptr;
  if (backgroundName) {
    background = new lPort;
    if (background) background->init(backgroundName);  // FIX (A): no port (the heap full), no picture
  }
  init(w, h, atX, atY, background);
  delete background;
  return 0;
}

// A w by h pane at x, y: its content an lPort the pane's height and 13 less wide, wiped to color 0x10; a copy of the
// background given (if any); its lObject made on the content port; the bar drawn from logart's pictures (scroll.tga
// down it, the arrows at the top and bottom) and kept clean in barPixels. Then the thumb set up, at the top, hidden,
// at depth 100.
void ScrollPane::init(int32_t w, int32_t h, int32_t atX, int32_t atY, lPort* background) {
  lportValue = nullptr;  // not freed: an init over another leaks the old ones
  frameValue = nullptr;
  lPort* content = new lPort;
  fullPort = content;
  Assert(content != nullptr, 0, " not enough memory for fullPane buffer ", nullptr);
  if (!content) return;  // FIX (A): the original goes on with no port (a crash)
  content->init(w - BAR, h, -1);
  VFX_pane_wipe(content->frame(), 0x10);
  lPort* picture = new lPort;
  if (background) {
    delete backPort;  // lPort::destroy and the delete, not destroy through the vtable
    backPort = new lPort;
    if (backPort) {  // FIX (A): no port (the heap full), as above
      backPort->init(background->width(), background->height(), -1);
      copyLoaded(background, backPort->frame(), 0, 0);  // FIX (A): a background that didn't load isn't copied
    }
  }
  const int32_t error = lObject::init(atX, atY, w, h, nullptr, content);
  Assert(error == 0, 0, " could not initialize ScrollPane ", nullptr);
  lportValue = fullPort;
  barPort = new lPort;
  Assert(barPort != nullptr, 0, " not enought memory to allocate slider control ", nullptr);
  if (!barPort || !picture) {  // FIX (A), as above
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
  // FIX (A): a tile that didn't load is 0 high, and the original divides by it (a crash); then no tiles.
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
  if (barPixels) std::memcpy(barPixels, barPort->frame()->window->buffer, bytes);  // FIX (A): the heap full
  setUpSlider();
  setScrollPos(0.0f);
  ShowGUIWindow(0);
  setDepth(100);
}

// Its own port (+0x4ac) let go of (it is the content), lObject's destroy, then its bar and content ports, the bar's
// clean copy and the thumb freed, and the background copy deleted.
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

// The scroll, from 0 to the largest; with a thumb, the thumb moved to match (its top 16 plus that share of the bar
// between the arrows) and the children placed for it.
void ScrollPane::setScrollPos(float percent) {
  scrollPos = percent;
  if (percent > maxScroll) scrollPos = maxScroll;
  if (!(scrollPos >= 0.0f)) scrollPos = 0.0f;  // below 0 or not a number
  if (sliderHeight == 0) return;
  eraseSlider();
  const int32_t top =
      crt_ftol(double(heightValue - 32) * double(0.01f) * double(scrollPos) + double(16.0f));
  setChildren();
  sliderTop = top;
  copyInto(barSize(barPort) ? barPort->bitmap()->buffer : nullptr, barSize(barPort), int64_t(top) * BAR, sliderPixels,
           sliderBytes);  // FIX (A), as copyInto
}

// The thumb's top (from 16 to its lowest), the scroll made to match (at most the largest), the children placed.
void ScrollPane::setSliderPos(int32_t top) {
  if (sliderHeight == 0) return;
  if (top > sliderMaxTop) top = sliderMaxTop;
  if (top < 16) top = 16;
  eraseSlider();
  sliderTop = top;
  const double percent = double(top - 16) / double(heightValue - 32) * 100.0;
  scrollPos = float(percent);
  if (percent > double(maxScroll)) scrollPos = maxScroll;  // compared before it is rounded to a float
  setChildren();
  copyInto(barSize(barPort) ? barPort->bitmap()->buffer : nullptr, barSize(barPort), int64_t(sliderTop) * BAR,
           sliderPixels, sliderBytes);  // FIX (A), as copyInto
}

// Each child moved up by how far the scroll went since they were last placed.
void ScrollPane::setChildren() {
  field4e8 = -1;
  for (int32_t i = 0; i < numberOfChildren(); ++i) {
    aObject* c = child(i);
    const int32_t offset = getScrollOffset();
    c->moveTo(c->x(), childOffset - offset + c->y(), 0);
  }
  childOffset = getScrollOffset();
}

// When shown: the background copy, the content at the scroll and the bar at the right, onto its frame. Its
// children aren't shown (the content is drawn by its owner).
void ScrollPane::display() {
  if (IsShowing() == 0) return;
  if (backPort) backPort->copyTo(frameValue, 0, 0, -1);
  if (fullPort) fullPort->copyTo(frameValue, 0, crt_ftol(-(double(scrollPos) * double(scale))), -1);
  // FIX (A): a pane never made (no bar) draws none; the original copies through the null port.
  if (barPort) barPort->copyTo(frameValue, widthValue - BAR, 0, -1);
}

// A thumb when the content is taller than the pane: its height that share of the bar between the arrows (3 at
// least), drawn in 13-pixel rows (dark edges, a light top row and a shaded bottom one); at the top.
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
  if (!p) return;  // FIX (A): the heap full (the original draws through null)
  if (rows > 0) {
    static const uint8_t row[BAR] = {0x35, 0x10, 0x1c, 0x1a, 0x1a, 0x1a, 0x1a, 0x1a, 0x1a, 0x1a, 0x17, 0x10, 0x35};
    std::memcpy(p, row, BAR);
    // The original copies the first row on over the rest in one overlapping forward copy: each row the same.
    for (int32_t i = 1; i < rows; ++i) std::memcpy(p + i * BAR, p, BAR);
  }
  std::memset(p + 3, 0x1c, 8);
  std::memset(p + bytes - 11, 0x17, 9);
}

// A new content port (the old one deleted when asked; none: no content), the scale and the largest scroll worked out
// from its height, the thumb made again at the top; unless told to keep the place, the share the children were
// scrolled by is kept (a content as tall as the pane or taller).
void ScrollPane::setDisplayPort(lPort* port, int32_t deleteOld, int32_t keepPlace) {
  if (deleteOld != 0 && fullPort) delete fullPort;  // lPort::destroy and the delete; not nulled until below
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

// The bar's clean copy back over the bar (the thumb erased), when there is a thumb.
void ScrollPane::eraseSlider() {
  if (sliderHeight == 0) return;
  // FIX (A): at most the bar's own pixels (a pane resized taller: the original copies past both), as copyInto.
  const uint32_t size = barSize(barPort);
  copyInto(size ? barPort->bitmap()->buffer : nullptr, size, 0, barPixels, uint32_t(std::max(height(), 0) * BAR));
}

namespace {
// A content height share as the scroll's percent, in the original's floats.
float percentOf(int32_t pixels, int32_t contentHeight) {
  const float f = float(pixels);
  return float(double(f) / double(contentHeight) * double(100.0f));
}

// The child under the point (inside its box, edges included) handed the event. Yes: one was.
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

// Nothing without a content port. The bar: the left button on an arrow presses it (its pressed picture into the
// bar's clean copy), starts a 200 ms repeat (timer 6) and steps a row (the first child's height; with no children a
// line of the black font), in the middle it pages by the thumb's height or, on the thumb, starts a drag. Letting go
// puts the arrow back; moving drags the thumb. Off the bar the event goes to the child under it (the left button:
// whichever child's rows hold it). Keys go to the parent.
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
        // The down arrow.
        lPort* pressed = barPicture("lscsb04.tga");
        if (pressed && pressed->frame())  // FIX (A), as copyPicture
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
        // FIX (A): a first child 0 high: no step (the original divides by it, a crash).
        if (rowH != 0) {
          const int32_t rows = offset / rowH + (offset % rowH == 0 ? 1 : 2);
          setScrollPos(percentOf(rowH * rows, fullPort->height()));
        }
        scrollPaneDrag.arrowHeld = 2;
        return;
      }
      // The up arrow.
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
      if (rowH == 0) return;  // FIX (A), as above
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
        // Quirk (kept): let go off the bar, the arrow stays held (and pressed), and the thumb can't be dragged
        // until an arrow is let go of on the bar. docs/discoveries.md.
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
          if (down && down->frame())  // FIX (A), as copyPicture
            copyPicture(down, barPixels, barSize(barPort),
                        int64_t(height()) * BAR - int64_t(down->height()) * down->width());
          delete down;
        } else {
          return;
        }
        setScrollPos(scrollPos);
        if (parent) parent->draw();  // FIX (A): the original draws through a null parent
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
        if (parent) parent->draw();  // FIX (A), as above
        return;
      }
      if (globalX() - 14 + widthValue <= e->x) return;
      passToChild(this, e);
      return;
    case EVENT_KEY_UP:
    case EVENT_KEY_DOWN:
      if (parent) parent->handleEvent(e);  // FIX (A), as above
      return;
    case EVENT_TIMER: {
      // The arrow's repeat, by where the cursor is: above the bar's top 16, up; else down. Quirk (kept): a step up
      // here goes one row further than a click's.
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
      if (rowH == 0) return;  // FIX (A), as above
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

// The content's pixels scrolled off the top.
int32_t ScrollPane::getScrollOffset() { return crt_ftol(double(scrollPos) * double(scale)); }

// The content's row at the pane's bottom.
int32_t ScrollPane::getScrollBottom() { return crt_ftol(double(height()) + double(scrollPos) * double(scale)); }
