// The interface's scroll bar (the original's L:\mcx\gui\aScroll.cpp): docs/gui.md.
#include "gui/ascroll.h"

#include <new>

#include "Vfx/vfx.h"
#include "crt/ftol.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "gui/winput.h"

namespace {
// The byte at +0x4ac of the object the handler is given: an arrow's or an area's message (0 for anything else,
// which the original would read past an aObject: FIX (A)).
int32_t scrollMessage(aObject* o) {
  if (auto* b = dynamic_cast<aScrollButton*>(o)) return b->message;
  if (auto* a = dynamic_cast<aScrollArea*>(o)) return a->message;
  return 0;
}
}  // namespace

void ScrollEventHandler(aObject* o, aEvent* e) {
  switch (e->type) {
    case EVENT_LEFT_DOWN:
      application->grab(o);
      application->AddTimer(o, 4, 1000, 0, 0, 0);
      aPostMessage(o->parent, scrollMessage(o));
      break;
    case EVENT_LEFT_UP:
      application->release();
      application->RemoveTimer(o, 4);
      application->RemoveTimer(o, 5);
      break;
    case EVENT_TIMER:
      if (e->wParam == 4) {
        application->RemoveTimer(o, 4);
        application->AddTimer(o, 5, 200, 0, 0, 0);
      }
      aPostMessage(o->parent, scrollMessage(o));
      break;
    default:
      break;
  }
}

// Left down: the cursor put on the tab's middle and the tab takes the mouse. Dragged: the position under the
// cursor (max times the cursor's height in the bar over its height less 18, plus a half) sent to the bar as 0x6a
// when it differs. Quirk (kept): the tab is placed on a track 34 shorter than the bar (ResizeAreas), so it drifts
// from under the cursor as it is dragged; a bar 18 high divides by zero.
void ScrollTabHandler(aObject* tab, aEvent* e) {
  auto* bar = static_cast<aScrollBar*>(tab->parent);
  switch (e->type) {
    case EVENT_LEFT_DOWN: {
      const int32_t cx = tab->width() / 2 + tab->globalX();
      const int32_t cy = tab->height() / 2 + tab->globalY();
      winput::setCursorPos(cx, cy);  // FIX (A): ClientToScreen and SetCursorPos, through the platform layer
      application->grab(tab);
      break;
    }
    case EVENT_LEFT_UP:
      application->release();
      break;
    case EVENT_MOUSE_MOVE:
      if (application->grabbedObject() == tab) {
        // FIX (A): a bar 18 high divides by zero in the original (a crash); here the tab doesn't move it.
        if (bar->height() == 0x12) break;
        const int32_t inBar = e->y - bar->globalY();
        const int32_t t = int32_t(bar->scrollMax) * inBar / (bar->height() - 0x12);
        const double exact = double(t) + 0.5;
        const float stored = float(exact);
        if (int16_t(crt_ftol(exact)) != bar->scrollPos) {
          aEvent move;
          move.clear();  // wParam 0 here, the stack's leftover there (FIX (A), docs/fixes.md)
          move.type = 0x6a;
          move.lParam = crt_ftol(stored);
          bar->handleEvent(&move);
        }
      }
      break;
    default:
      break;
  }
}

// A raised 3D box in grays over color 0x39.
void ScrollTabPaint(aObject* tab) {
  const int32_t w = tab->width();
  const int32_t h = tab->height();
  PANE* p = tab->port()->frame();
  VFX_pane_wipe(p, 0x39);
  VFX_line_draw(p, 0, h - 1, w, h - 1, 0, 0);
  VFX_line_draw(p, 0, 0, w, 0, 0, 0);
  VFX_line_draw(p, 0, 0, 0, h - 1, 0, 0);
  VFX_line_draw(p, w - 1, 0, w - 1, h - 1, 0, 0);
  VFX_line_draw(p, 1, 1, w - 2, 1, 0, 0x3d);
  VFX_line_draw(p, 2, 2, w - 3, 2, 0, 0x3b);
  VFX_line_draw(p, 1, 1, 1, h - 2, 0, 0x3d);
  VFX_line_draw(p, 2, 2, 2, h - 3, 0, 0x3b);
  VFX_line_draw(p, w - 2, 1, w - 2, h - 2, 0, 0x35);
  VFX_line_draw(p, w - 3, 2, w - 3, h - 3, 0, 0x37);
  VFX_line_draw(p, 1, h - 2, w - 2, h - 2, 0, 0x35);
  VFX_line_draw(p, 2, h - 3, w - 3, h - 3, 0, 0x37);
}

// Always 18 wide. The arrows (art 0x27, 0x28) at the ends, the areas between, the tab (16 by 16) over them; the bar
// at depth 10, its pieces at 11, the tab at -12. -0x1111fffe when an object can't be made.
int32_t aScrollBar::init(int32_t atX, int32_t atY, int32_t, int32_t h, const char* name) {
  int32_t error = aObject::init(atX, atY, 0x12, h, name);
  if (error != 0) return error;

  auto* up = new aScrollButton;
  upButton = up;
  if (!up) return -0x1111fffe;
  if ((error = up->init(0, 0, 0x10, 8, nullptr)) != 0) return error;
  if ((error = up->setBackground(0x27)) != 0) return error;
  addChild(up);
  up->moveTo(1, 1, 0);
  up->message = 0x65;
  up->setEventRoutine(ScrollEventHandler);

  auto* down = new aScrollButton;
  downButton = down;
  if (!down) return -0x1111fffe;
  if ((error = down->init(0, 0, 0x10, 8, nullptr)) != 0) return error;
  if ((error = down->setBackground(0x28)) != 0) return error;
  addChild(down);
  down->moveTo(1, h - 9, 0);
  down->message = 0x66;
  down->setEventRoutine(ScrollEventHandler);

  auto* above = new aScrollArea;
  areaAbove = above;
  if (!above) return -0x1111fffe;
  if ((error = above->init(0, 0, 0x10, 1, nullptr)) != 0) return error;
  addChild(above);
  above->moveTo(1, 9, 0);
  above->message = 0x67;
  above->setEventRoutine(ScrollEventHandler);

  auto* below = new aScrollArea;
  areaBelow = below;
  if (!below) return -0x1111fffe;
  if ((error = below->init(0, 0, 0x10, 1, nullptr)) != 0) return error;
  below->moveTo(1, height() - 1, 0);  // placed before it is added, unlike the others
  addChild(below);
  below->message = 0x68;
  below->setEventRoutine(ScrollEventHandler);

  aObject* t = new aObject;
  tab = t;
  if (!t) return -0x1111fffe;
  if ((error = t->init(0, 0, 0x10, 0x10, nullptr)) != 0) return error;
  addChild(t);
  t->moveTo(1, 8, 0);
  t->setBackColor(6);
  t->setEventRoutine(ScrollTabHandler);
  t->setPaintRoutine(ScrollTabPaint);

  setBackColor(0xb);
  moveTo(atX, atY, 0);
  setDepth(10);
  areaAbove->setDepth(0xb);
  areaBelow->setDepth(0xb);
  upButton->setDepth(0xb);
  downButton->setDepth(0xb);
  tab->setDepth(-12);
  SetScrollMax(0);
  SetScrollPos(0);
  return 0;
}

void aScrollBar::destroy() {
  auto drop = [](auto*& o) {
    if (o) {
      o->destroy();
      delete o;
      o = nullptr;
    }
  };
  drop(areaAbove);
  drop(areaBelow);
  drop(upButton);
  drop(downButton);
  drop(tab);
  aObject::destroy();
}

// Its back color with a box in color 0xf, then aObject's.
void aScrollBar::draw() {
  VFX_pane_wipe(portValue->frame(), backColorValue);
  VFX_line_draw(portValue->frame(), 0, 0, width() - 1, 0, 0, 0xf);
  VFX_line_draw(portValue->frame(), width() - 1, 0, width() - 1, height() - 1, 0, 0xf);
  VFX_line_draw(portValue->frame(), 0, height() - 1, width() - 1, height() - 1, 0, 0xf);
  VFX_line_draw(portValue->frame(), 0, 0, 0, height() - 1, 0, 0xf);
  aObject::draw();
}

// A line, ten, or the place sent: the position moved and the parent told (0x6c). 0x6b: moved, not told.
void aScrollBar::handleEvent(aEvent* e) {
  int16_t pos;
  switch (e->type) {
    case 0x65: pos = int16_t(scrollPos - 1); break;
    case 0x66: pos = int16_t(scrollPos + 1); break;
    case 0x67: pos = int16_t(scrollPos - 10); break;
    case 0x68: pos = int16_t(scrollPos + 10); break;
    case 0x6a: pos = int16_t(e->lParam); break;
    case 0x6b: SetScrollPos(int16_t(e->lParam)); return;
    default: return;
  }
  SetScrollPos(pos);
  if (parent) aPostMessage(parent, 0x6c);
}

// No tab while the maximum is 0.
void aScrollBar::SetScrollMax(int16_t max) {
  scrollMax = max;
  tab->ShowGUIWindow(max != 0);
  ResizeAreas();
}

void aScrollBar::SetScrollPos(int16_t pos) {
  if (pos < 0) pos = 0;
  if (scrollMax < pos) pos = scrollMax;
  scrollPos = pos;
  ResizeAreas();
}

// The tab placed for the position (the track is the height less 34), the areas sized to the space each side of
// it, then drawn.
void aScrollBar::ResizeAreas() {
  if (scrollMax == 0) return;
  const int32_t p = int32_t(scrollPos) * (height() - 0x22) / int32_t(scrollMax);
  tab->moveTo(1, p + 9, 0);
  areaAbove->resize(0x10, p);
  areaBelow->resize(0x10, height() + (-0x11 - (p + 0x10)));
  areaBelow->moveTo(1, p + 0x19, 0);
  draw();
}

// Set up without aObject's init: no port, its frame a pane on the screen. Quirk (kept): the frame runs to x + w
// here, to x + w - 1 after resize.
int32_t aScrollArea::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char*) {
  widthValue = w;
  yValue = atY;
  heightValue = h;
  xValue = atX;
  stateValue = 0;
  showing = 1;
  draggingValue = 0;
  portValue = nullptr;
  if (frameValue) {
    ::operator delete(frameValue);
    frameValue = nullptr;
  }
  auto* f = static_cast<PANE*>(::operator new(sizeof(PANE), std::nothrow));
  frameValue = f;
  if (!f) return -0x1111fffe;
  f->window = screenPort->bitmap();
  f->x0 = atX;
  f->y0 = atY;
  f->x1 = atX + w;
  f->y1 = atY + h;
  paintRoutine = nullptr;
  eventRoutine = nullptr;
  numChildren = 0;
  parent = nullptr;
  depthValue = 0;
  animationValue = nullptr;
  animating = 0;
  iconValue = nullptr;
  return 0;
}

// Its frame freed and itself out of its parent; not aObject's destroy.
void aScrollArea::destroy() {
  if (frameValue) {
    ::operator delete(frameValue);
    frameValue = nullptr;
  }
  numChildren = 0;
  if (parent) parent->removeChild(this);
  parent = nullptr;
  animating = 0;
}

void aScrollArea::handleEvent(aEvent* e) {
  if (eventRoutine) eventRoutine(this, e);
}

void aScrollArea::resize(int32_t w, int32_t h) {
  widthValue = w;
  frameValue->x1 = frameValue->x0 - 1 + w;
  heightValue = h;
  frameValue->y1 = frameValue->y0 - 1 + h;
}
