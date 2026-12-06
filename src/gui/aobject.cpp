#include "gui/aobject.h"

#include <cstring>
#include <new>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Vfx/vfx.h"
#include "gui/aanim.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "gui/winput.h"

ObjectDrag objectDrag;

void* aObject::newBlock(size_t size, uint32_t originalSize) noexcept {
  return heapObjectNew(guiHeap, size, originalSize);
}
void aObject::operator delete(void* p) { heapObjectDelete(guiHeap, p); }

aObject::~aObject() { aObject::destroy(); }

int32_t aObject::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char*) {
  heightValue = h;
  maxH = h;
  normalH = h;
  iconH = h;
  widthValue = w;
  xValue = atX;
  yValue = atY;
  maxW = w;
  maxX = atX;
  maxY = atY;
  normalW = w;
  normalX = atX;
  normalY = atY;
  iconW = w;
  iconX = atX;
  iconY = atY;
  slide = 0;
  savedX = atX;
  savedY = atY;
  stateValue = 0;
  showing = -1;
  draggingValue = 0;
  transparent = 0;
  backColorValue = 0xff;
  dropTargetCount = 0;
  if (portValue) {
    portValue->destroy();
    delete portValue;
    portValue = nullptr;
  }
  portValue = new aPort;
  if (const int32_t error = portValue->init(w, h)) return error;
  if (frameValue) {
    ::operator delete(frameValue);
    frameValue = nullptr;
  }
  frameValue = static_cast<PANE*>(::operator new(sizeof(PANE), std::nothrow));
  if (!frameValue) return 3;
  frameValue->window = screenPort->bitmap();
  frameValue->x0 = atX;
  frameValue->y0 = atY;
  frameValue->x1 = atX + w;
  frameValue->y1 = atY + h;
  hidden = 0;
  hideDirection = 3;
  if (paintRoutine) paintRoutine = nullptr;
  if (eventRoutine) eventRoutine = nullptr;
  numChildren = 0;
  parent = nullptr;
  depthValue = 0;
  animationValue = nullptr;
  animating = 0;
  iconValue = nullptr;
  field58 = -1;
  return 0;
}

void aObject::destroy() {
  application->RemoveTimers(this);
  if (aPort* p = portValue) {
    p->destroy();
    delete p;
    portValue = nullptr;
  }
  if (frameValue) {
    ::operator delete(frameValue);
    frameValue = nullptr;
  }
  if (aPort* p = backgroundPort) {
    p->destroy();
    delete p;
    backgroundPort = nullptr;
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
  if (dropTargets) {
    ::operator delete(dropTargets);
    dropTargets = nullptr;
  }
  Assert(numChildren == 0, 0, " Number of Children NOT Zero ", nullptr);
  if (parent) parent->removeChild(this);
  parent = nullptr;
  animating = 0;
  if (application->grabbedObject() == this) application->release();
  if (application->textObject() == this) application->releaseText();
  if (application->modalObject() == this) application->clearModal();
  if (application->currentObject() == this) {
    // FIX (A): docs/fixes.md (aObject).
    int32_t cx, cy;
    winput::cursorPos(&cx, &cy);
    application->setCurrentObject(events.screenWindow->findObject(cx, cy));
  }
}

void aObject::setDisplayPort(aPort* displayPort) {
  frameValue->window = displayPort->bitmap();
  for (int32_t i = 0, n = numChildren; i < n; ++i) childList[i]->setDisplayPort(displayPort);
}

int32_t aObject::pointInside(int32_t atX, int32_t atY) {
  const PANE* f = frameValue;
  if (f->x0 <= atX && atX <= f->x1 && f->y0 <= atY && atY <= f->y1) return -1;
  return 0;
}

int32_t aObject::rectIntersect(int32_t l, int32_t t, int32_t r, int32_t b) {
  const PANE* f = frameValue;
  if (f->x0 < r && l < f->x1 && f->y0 < b && t < f->y1) return -1;
  return 0;
}

int32_t aObject::rectIntersect(GuiRect r) {
  const PANE* f = frameValue;
  if (f->x0 < r.right && r.left < f->x1 && f->y0 < r.bottom && r.top < f->y1) return -1;
  return 0;
}

aObject* aObject::findObject(int32_t atX, int32_t atY) {
  if (stateValue != 2) {
    if (showing == 0) return nullptr;
    for (int32_t i = numChildren; i > 0; --i)
      if (aObject* o = childList[i - 1]->findObject(atX, atY)) return o;
  }
  if (showing != 0 && frameValue && pointInside(atX, atY) != 0) return this;
  return nullptr;
}

void aObject::setDepth(int32_t d) {
  aObject* p = parent;
  if (p) p->removeChild(this);
  depthValue = d;
  if (p) p->addChild(this);
}

void aObject::startModal() { application->setModalObject(this); }
void aObject::stopModal() { application->clearModal(); }

void aObject::drawBox(uint8_t color, int32_t l, int32_t t, int32_t r, int32_t b) {
  if (l == -1) l = 0;
  if (t == -1) t = 0;
  if (r == -1) r = width() - 1;
  if (b == -1) b = height() - 1;
  aPort* p = portValue;
  VFX_line_draw(p->frame(), l, t, r, t, 0, color);
  VFX_line_draw(p->frame(), l, t, l, b, 0, color);
  VFX_line_draw(p->frame(), l, b, r, b, 0, color);
  VFX_line_draw(p->frame(), r, t, r, b, 0, color);
}

void aObject::drawFramed(int32_t sunken, int32_t fill) {
  int32_t outer = 0xc, inner = 0xa, outerShade = 4, innerShade = 6;
  if (sunken != 0) {
    inner = 6;
    outer = 4;
    innerShade = 0xa;
    outerShade = 0xc;
  }
  if (fill != 0 && backColorValue != 0xff) VFX_pane_wipe(portValue->frame(), backColor());
  VFX_line_draw(portValue->frame(), 0, height() - 1, width(), height() - 1, 0, 0x10);
  VFX_line_draw(portValue->frame(), 0, 0, width(), 0, 0, 0x10);
  VFX_line_draw(portValue->frame(), 0, 0, 0, height() - 1, 0, 0x10);
  VFX_line_draw(portValue->frame(), width() - 1, 0, width() - 1, height() - 1, 0, 0x10);
  VFX_line_draw(portValue->frame(), 1, 1, width() - 2, 1, 0, outer);
  VFX_line_draw(portValue->frame(), 2, 2, width() - 3, 2, 0, inner);
  VFX_line_draw(portValue->frame(), 1, 1, 1, height() - 2, 0, outer);
  VFX_line_draw(portValue->frame(), 2, 2, 2, height() - 3, 0, inner);
  VFX_line_draw(portValue->frame(), width() - 2, 1, width() - 2, height() - 2, 0, outerShade);
  VFX_line_draw(portValue->frame(), width() - 3, 2, width() - 3, height() - 3, 0, innerShade);
  VFX_line_draw(portValue->frame(), 1, height() - 2, width() - 2, height() - 2, 0, outerShade);
  VFX_line_draw(portValue->frame(), 2, height() - 3, width() - 3, height() - 3, 0, innerShade);
}

void aObject::FillBox(int16_t l, int16_t t, int16_t r, int16_t b, uint8_t color) {
  PANE pane = *portValue->frame();
  pane.x0 = l;
  pane.y0 = t;
  pane.x1 = r;
  pane.y1 = b;
  VFX_pane_wipe(&pane, color);
}

void aObject::bringToFront(int32_t noGridSnap) {
  aObject* p = parent;
  if (!p) return;
  int32_t placed = 0, from = 0;
  p->bringToFront(noGridSnap);
  if (p->numberOfChildren() < 2) return;
  aObject* old[255];
  std::memcpy(old, p->childList, sizeof old);
  if (p->numberOfChildren() > 0) {
    do {
      aObject* c = old[from];
      if (c->depth() >= depthValue) break;
      parent->childList[placed++] = c;
      ++from;
    } while (from < parent->numberOfChildren());
  }
  while (from < parent->numberOfChildren()) {
    aObject* c = old[from];
    if (c->depth() != depthValue) break;
    if (c != this) parent->childList[placed++] = c;
    ++from;
  }
  parent->childList[placed++] = this;
  while (placed < parent->numberOfChildren()) parent->childList[placed++] = old[from++];
  if (gridSnap == 0 || noGridSnap != 0) return;
  for (int32_t i = parent->numberOfChildren() - 1; i >= 0; --i) {
    aObject* c = parent->child(i);
    if (c->IsShowing() == 0 || c == this || c->gridSnap == 0) continue;
    if (c->x() / 40 != x() / 40) continue;
    if (c->y() / 40 != y() / 40) continue;
    c->gridSnap = 0;
    const int32_t newY = 5 - c->y() % 40 + c->y();
    const int32_t newX = 5 - c->x() % 40 + c->x();
    c->moveTo(newX, newY, 0);
    c->gridSnap = -1;
  }
}

void aObject::addChild(aObject* c) {
  Assert(numChildren < 0xff, uint32_t(numChildren + 1), "Too many children!", nullptr);
  // FIX (A): docs/fixes.md (aObject::addChild).
  Assert(!c || c->parent == nullptr || c->parent == this, 0, " Adding child that's someone else's ", nullptr);
  if (!c) return;
  removeChild(c);
  c->setParent(this);
  // FIX (A): docs/fixes.md (aObject::addChild).
  if (numChildren >= 0xff) return;
  childList[numChildren] = c;
  ++numChildren;
  c->bringToFront(-1);
  c->moveTo(c->x(), c->y(), 0);
}

void aObject::removeChild(aObject* c) {
  if (!c) return;
  int32_t i = 0;
  const int32_t n = numChildren;
  if (n < 1) return;
  while (childList[i] != c) {
    if (++i >= n) return;
  }
  for (; i < numChildren - 1; ++i) childList[i] = childList[i + 1];
  if (n == 0xff)
    numChildren = 0;
  else
    childList[n] = nullptr;
  --numChildren;
  if (readable(c)) c->setParent(nullptr);
}

void aObject::startDrag(int32_t atX, int32_t atY) {
  draggingValue = -1;
  dragX = atX;
  dragY = atY;
}

aObject* aObject::foremostChild(int32_t atDepth) {
  for (int32_t i = numChildren; i > 0; --i)
    if (childList[i - 1]->depthValue == atDepth) return childList[i - 1];
  return nullptr;
}

aObject* aObject::child(int32_t which) {
  if (numChildren - 1 < which) return nullptr;
  // FIX (A): docs/fixes.md (aObject::child).
  if (which < 0) return nullptr;
  return childList[which];
}

void* aObject::ptr() {
  if (portValue) return portValue->bits();
  return nullptr;
}

int32_t aObject::globalX() {
  int32_t g = xValue;
  for (aObject* p = parent; p; p = p->parent) g += p->x();
  return g;
}

int32_t aObject::globalY() {
  int32_t g = yValue;
  for (aObject* p = parent; p; p = p->parent) g += p->y();
  return g;
}

void aObject::moveTo(int32_t newX, int32_t newY, int32_t keepPlace) {
  int32_t px = 0, py = 0;
  yValue = newY;
  xValue = newX;
  if (parent) {
    px = parent->globalX();
    py = parent->globalY();
  }
  PANE* f = frameValue;
  f->x0 = px + newX;
  f->y0 = py + newY;
  f->x1 = widthValue - 1 + f->x0;
  f->y1 = heightValue - 1 + f->y0;
  if (keepPlace == 0) {
    savedX = newX;
    savedY = newY;
  }
  for (int32_t i = 0, n = numChildren; i < n; ++i) {
    aObject* c = childList[i];
    c->moveTo(c->x(), c->y(), 0);
  }
}

void aObject::resize(int32_t w, int32_t h) {
  if (w <= 0 || h <= 0 || (w == widthValue && h == heightValue)) return;
  if (gridSnap != 0) {
    if (w % 40 > 19) w += 40;
    w -= w % 40;
    if (w == 0) w = 40;
    if (h % 40 > 19) h += 40;
    h -= h % 40;
  }
  if (portValue) portValue->resize(w, h);
  widthValue = w;
  heightValue = h;
  frameValue->x1 = frameValue->x0 - 1 + w;
  frameValue->y1 = frameValue->y0 - 1 + h;
}

void aObject::draw() {
  const int32_t st = stateValue;
  aAnimation* a;
  PANE* pane;
  if (st == 2) {
    pane = portValue->frame();
    a = iconValue;
  } else {
    if (backgroundPort) backgroundPort->copyTo(portValue->frame(), 0, 0, -1);
    a = animationValue;
    pane = (a && animating != 0) ? portValue->frame() : nullptr;
    if (!pane) a = nullptr;
  }
  // FIX (A): docs/fixes.md (aObject::draw).
  if (a) a->draw(pane, 0, 0);
  if (st != 2) {
    paint();
    for (int32_t i = 0, n = numChildren; i < n; ++i) childList[i]->draw();
  }
}

void aObject::display() {
  if (showing == 0) return;
  if (IsHidden() != 0 && slide == 0) return;
  if (stateValue == 2) {
    if (iconValue) draw();
  } else if (aAnimation* a = animationValue) {
    a->draw(portValue->frame(), 0, 0);
    draw();
  }
  if (slide != 0) {
    if (hideDirection == 0 || hideDirection == 2)
      moveTo(x() + slide, y(), -1);
    else
      moveTo(x(), y() + slide, -1);
    bool done = false;
    if (hidden != 0) {
      const int32_t w = application->width(), h = application->height();
      done = rectIntersect(GuiRect{0, 0, w, h}) == 0;
    } else {
      int32_t backY = 0;
      bool back = false;
      if (slide < 0) {
        if (savedX >= globalX()) {
          backY = savedY;
          back = backY >= globalY();
        }
      }
      if (!back && slide > 0) {
        if (savedX <= globalX()) {
          backY = savedY;
          back = backY <= globalY();
        }
      }
      if (back) {
        moveTo(savedX - parent->globalX(), backY - parent->globalY(), -1);
        done = true;
      }
    }
    if (done) slide = 0;
  }
  if (portValue) portValue->copyTo(frameValue, 0, 0, transparent);
  if (stateValue != 2)
    for (int32_t i = 0, n = numChildren; i < n; ++i) childList[i]->display();
}

void aObject::handleEvent(aEvent* e) {
  if (e->type == EVENT_LEFT_DOWN) {
    if (parent) {
      bringToFront(0);
      aRedrawScreen();
    }
  } else if (e->type == 0x12) {
    for (int32_t i = 0, n = numChildren; i < n; ++i) childList[i]->handleEvent(e);
  }
  if (stateValue == 2) {
    switch (e->type) {
      case EVENT_LEFT_DOWN:
        application->grab(this);
        objectDrag.lastX = e->x;
        objectDrag.lastY = e->y;
        break;
      case EVENT_LEFT_UP:
        if (application->grabbedObject() == this) {
          application->release();
          if (aObject* o = events.screenWindow->findObject(e->x, e->y)) o->enter();
        }
        break;
      case EVENT_MOUSE_MOVE:
        if (application->grabbedObject() == this) {
          const int32_t ey = e->y;
          aObject* o = events.screenWindow->findObject(e->x, ey);
          if (o && o->depth() == 100) return;
          const int32_t newY = y() + (ey - objectDrag.lastY);
          moveTo(x() + (e->x - objectDrag.lastX), newY, 0);
          objectDrag.lastX = e->x;
          objectDrag.lastY = ey;
        }
        break;
      case EVENT_LEFT_DOUBLE:
        if (application->grabbedObject() == this) application->release();
        normalize();
        break;
      default:
        break;
    }
  } else if (e->type == 0xd) {
    destroy();
  }
  if (eventRoutine) eventRoutine(this, e);
}

int32_t aObject::setBackground(int32_t artPacket) {
  if (aPort* p = backgroundPort) {
    p->destroy();
    delete p;
    backgroundPort = nullptr;
  }
  backgroundPort = new aPort;
  if (!backgroundPort) Fatal(0, "Not enough memory to create background port", nullptr);
  return backgroundPort->init(artPacket);
}

int32_t aObject::setBackground(const char* fileName) {
  if (aPort* p = backgroundPort) {
    p->destroy();
    delete p;
    backgroundPort = nullptr;
  }
  backgroundPort = new aPort;
  if (!backgroundPort) Fatal(0, "Not enough memory to create background port", nullptr);
  return backgroundPort->init(fileName);
}

void aObject::setState(int32_t newState) {
  const int32_t st = stateValue;
  bool restore = true;
  if (st == 0) {
    normalY = yValue;
    normalX = xValue;
    normalW = widthValue;
    normalH = heightValue;
    if (newState == 1) {
      xValue = maxX;
      stateValue = 1;
      yValue = maxY;
      widthValue = maxW;
      heightValue = maxH;
    } else if (newState == 2) {
      xValue = iconX;
      stateValue = 2;
      yValue = iconY;
      widthValue = iconW;
      heightValue = iconH;
    }
    restore = false;
  } else if (st == 1) {
    maxY = yValue;
    maxX = xValue;
    maxW = widthValue;
    maxH = heightValue;
    if (newState != 0) {
      if (newState == 2) {
        xValue = iconX;
        stateValue = 2;
        yValue = iconY;
        widthValue = iconW;
        heightValue = iconH;
      }
      restore = false;
    }
  } else if (st == 2) {
    iconX = xValue;
    iconY = yValue;
    stateValue = newState;
    iconW = widthValue;
    iconH = heightValue;
    if (newState != 0) {
      if (newState == 1) {
        xValue = maxX;
        stateValue = 1;
        yValue = maxY;
        widthValue = maxW;
        heightValue = maxH;
      }
      restore = false;
    }
  } else {
    restore = false;
  }
  if (restore) {
    xValue = normalX;
    stateValue = 0;
    yValue = normalY;
    widthValue = normalW;
    heightValue = normalH;
  }
  resize(widthValue, heightValue);
  moveTo(xValue, yValue, 0);
  aRedrawScreen();
}

int32_t aObject::setAnimation(const char* shapeName) {
  if (aAnimation* a = animationValue) {
    a->destroy();
    delete a;
    animationValue = nullptr;
  }
  animationValue = new aAnimation;
  return animationValue->init(shapeName);
}

int32_t aObject::setIcon(const char* shapeName) {
  if (aAnimation* a = iconValue) {
    a->destroy();
    delete a;
    iconValue = nullptr;
  }
  aAnimation* a = new aAnimation;
  iconValue = a;
  const int32_t result = a->init(shapeName);
  if (result == 0) {
    iconW = a->width();
    iconH = a->height();
  }
  return result;
}

// FIX (A): docs/fixes.md (aObject::SetBit).
void aObject::SetBit(int32_t atX, int32_t atY, uint8_t color) {
  if (atX < 0 || atX >= width() || atY < 0 || atY >= height()) return;
  const int32_t w = width();
  aPort* p = portValue;
  if (!p->bits()) return;
  const int64_t at = int64_t(w) * atY + atX;
  if (at >= int64_t(p->width()) * p->height()) return;
  static_cast<uint8_t*>(p->bits())[at] = color;
}

void aObject::HideMe(int32_t hide) {
  if (hidden == hide || slide != 0) return;
  if (hide != 0) {
    savedX = globalX();
    savedY = globalY();
    switch (hideDirection) {
      case 0:
        hidden = hide;
        slide = -(globalX() + width());
        return;
      case 1:
        hidden = hide;
        slide = -(globalY() + height());
        return;
      case 2:
        hidden = hide;
        slide = application->width() - globalX();
        return;
      case 3:
        hidden = hide;
        slide = application->height() - globalY();
        return;
      default:
        hidden = 0;
        slide = 0;
        return;
    }
  }
  if (savedX != globalX()) {
    const int32_t g = globalX();
    hidden = 0;
    slide = savedX - g;
    return;
  }
  const int32_t g = globalY();
  hidden = 0;
  slide = savedY - g;
}

GuiRect* aObject::getDropTarget(int32_t which) {
  if (which < dropTargetCount) return dropTargets + which;
  return nullptr;
}
