// The interface's buttons (the original's L:\mcx\gui\aButton.cpp): docs/gui.md.
#include "gui/abutton.h"

#include "Lib/aError.h"
#include "Vfx/vfx.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/events.h"

namespace {
// The old picture thrown away (destroy, then delete) and a new port made from the art packet or the file. Null
// when it can't be read.
template <typename Source>
aPort* newPicture(aPort*& slot, Source source) {
  if (aPort* old = slot) {
    old->destroy();
    delete old;
    slot = nullptr;
  }
  aPort* p = new aPort;
  slot = p;
  if (p->init(source) == 0) return p;
  delete p;
  slot = nullptr;
  return nullptr;
}

void freePort(aPort*& slot) {
  if (aPort* p = slot) {
    p->destroy();
    delete p;
    slot = nullptr;
  }
}

void freeCallbackSlot(aCallback*& slot) {
  if (aCallback* c = slot) {
    c->destroy();
    freeCallback(c);
    slot = nullptr;
  }
}

// PtInRect: the left and top edges in, the right and bottom out.
bool ptInRect(const GuiRect& r, int32_t x, int32_t y) {
  return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}
}  // namespace

int32_t aButton::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  const int32_t error = aObject::init(atX, atY, w, h, name);
  if (error != 0) return error;
  upPort = nullptr;
  downPort = nullptr;
  grayPort = nullptr;
  leftCallback = new aCallback;
  rightCallbackValue = new aCallback;
  disabled = 0;
  framed = -1;
  backColorValue = 0;
  VFX_pane_wipe(portValue->frame(), 0);
  return 0;
}

void aButton::destroy() {
  freePort(upPort);
  freePort(downPort);
  freePort(grayPort);
  freeCallbackSlot(leftCallback);
  freeCallbackSlot(rightCallbackValue);
  aObject::destroy();
}

void aButton::setUpPicture(const char* fileName) {
  if (aPort* p = newPicture(upPort, fileName)) {
    backColorValue = 0xff;
    resize(p->width(), p->height());
  }
}

void aButton::setGrayPicture(const char* fileName) {
  if (aPort* p = newPicture(grayPort, fileName)) {
    backColorValue = 0xff;
    resize(p->width(), p->height());
  }
}

void aButton::setDownPicture(const char* fileName) { newPicture(downPort, fileName); }

void aButton::setUpPicture(int32_t artPacket) {
  if (aPort* p = newPicture(upPort, artPacket)) {
    backColorValue = 0xff;
    resize(p->width(), p->height());
  }
}

void aButton::setGrayPicture(int32_t artPacket) {
  if (aPort* p = newPicture(grayPort, artPacket)) {
    backColorValue = 0xff;
    resize(p->width(), p->height());
  }
}

void aButton::setDownPicture(int32_t artPacket) { newPicture(downPort, artPacket); }

// Its rectangle in its parent's, the cursor taken into the parent's; the button drawn up again first when asked.
bool aButton::releasedOver(aEvent* e, bool redraw) {
  application->release();
  // FIX (A): with no parent the original reads its place through null (a crash); here the release isn't over it
  // (let go and drawn, no callback).
  if (!parent) {
    if (redraw) draw();
    return false;
  }
  GuiRect r;
  r.left = x();
  r.top = y();
  r.right = x() + width();
  r.bottom = y() + height();
  const int32_t px = e->x - parent->globalX();
  const int32_t py = e->y - parent->globalY();
  if (redraw) draw();
  return ptInRect(r, px, py);
}

// Disabled: nothing at all. Left down: it takes the mouse and is drawn down; right down: it takes it. Up over it,
// having it: the callback (the left's, the right's). Then its event routine (not aObject's handling).
void aButton::handleEvent(aEvent* e) {
  if (disabled != 0) return;
  switch (e->type) {
    case EVENT_LEFT_DOWN:
      application->grab(this);
      draw();
      break;
    case EVENT_RIGHT_DOWN:
      application->grab(this);
      break;
    case EVENT_LEFT_UP:
      if (application->grabbedObject() == this && releasedOver(e, true)) leftCallback->exec();
      break;
    case EVENT_RIGHT_UP:
      if (application->grabbedObject() == this && releasedOver(e, false)) rightCallbackValue->exec();
      break;
    default:
      break;
  }
  if (eventRoutine) eventRoutine(this, e);
}

// Its frame (sunken while it has the mouse) and the picture for its state, or its back color where there is none.
void aButton::draw() {
  aPort* picture;
  if (disabled == 0) {
    if (application->grabbedObject() == this) {
      if (framed != 0) drawFramed(-1, -1);
      picture = downPort;
    } else {
      if (framed != 0) drawFramed(0, -1);
      picture = upPort;
    }
  } else {
    if (framed != 0) drawFramed(0, -1);
    picture = grayPort;
  }
  if (picture)
    picture->copyTo(portValue->frame(), 0, 0, 0);
  else
    VFX_pane_wipe(portValue->frame(), backColorValue);
  aObject::draw();
}

// The left button's up first: over it, the callback and nothing more (no event routine).
void aCloseButton::handleEvent(aEvent* e) {
  if (disabled != 0) return;
  if (e->type == EVENT_LEFT_UP && application->grabbedObject() == this && releasedOver(e, true)) {
    leftCallback->exec();
    return;
  }
  switch (e->type) {
    case EVENT_LEFT_DOWN:
      application->grab(this);
      draw();
      break;
    case EVENT_RIGHT_DOWN:
      application->grab(this);
      break;
    case EVENT_RIGHT_UP:
      if (application->grabbedObject() == this && releasedOver(e, false)) rightCallbackValue->exec();
      break;
    default:
      break;
  }
  if (eventRoutine) eventRoutine(this, e);
}

int32_t aToolButton::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  pushed = 0;
  return aButton::init(atX, atY, w, h, name);
}

// Left down: pushed in or out, drawn, the callback, then aObject's handling. Anything else is a button's.
void aToolButton::handleEvent(aEvent* e) {
  if (e->type == EVENT_LEFT_DOWN && disabled == 0) {
    pushed = pushed == 0;
    draw();
    leftCallback->exec();
    aObject::handleEvent(e);
    return;
  }
  aButton::handleEvent(e);
}

// Its picture with color 0 left out, then its frame over it (raised or sunken). With no picture: the frame alone
// (filled), and none when up and unframed. Disabled: as a button's, but the gray picture transparent.
void aToolButton::draw() {
  if (disabled == 0) {
    if (pushed == 0) {
      if (upPort) {
        upPort->copyTo(portValue->frame(), 0, 0, -1);
        if (framed != 0) drawFramed(0, 0);
      } else if (framed != 0) {
        drawFramed(0, -1);
      }
    } else {
      if (downPort) {
        downPort->copyTo(portValue->frame(), 0, 0, -1);
        if (framed != 0) drawFramed(-1, 0);
      } else if (framed != 0) {
        drawFramed(-1, -1);
      }
    }
    aObject::draw();
    return;
  }
  if (framed != 0) drawFramed(0, -1);
  if (grayPort)
    grayPort->copyTo(portValue->frame(), 0, 0, -1);
  else
    VFX_pane_wipe(portValue->frame(), backColorValue);
  aObject::draw();
}

// Left down: pushed, drawn, the mouse taken, timer 1 (a second) started, the callback. Left up: all undone. Timer
// 1 gives way to timer 2 (a quarter second), which runs the callback each time. aObject's handling after each.
void aSpinnerButton::handleEvent(aEvent* e) {
  switch (e->type) {
    case EVENT_LEFT_DOWN:
      pushed = -1;
      draw();
      application->grab(this);
      application->AddTimer(this, 1, 1000, 0, 0, 0);
      leftCallback->exec();
      break;
    case EVENT_LEFT_UP:
      pushed = 0;
      draw();
      application->release();
      application->RemoveTimer(this, 1);
      application->RemoveTimer(this, 2);
      break;
    case EVENT_TIMER:
      if (e->wParam == 1) {
        application->RemoveTimer(this, 1);
        application->AddTimer(this, 2, 250, 0, 0, 0);
      }
      if (e->wParam == 2) leftCallback->exec();
      break;
    default:
      break;
  }
  aObject::handleEvent(e);
}

// The down picture while pushed, else the up one, color 0 left out.
void aSpinnerButton::draw() {
  aPort* picture = pushed != 0 ? downPort : upPort;
  if (picture) picture->copyTo(portValue->frame(), 0, 0, -1);
  aObject::draw();
}

// It must have a parent before init (aObject::init clears it; put back after). The two arrows made, their
// pictures set (art 0xc/0xd up, 0x25/0x26 down), stacked, and their callbacks posting 0x15 and 0x16 to the parent.
// Quirk (kept): -1 when made, the init's error otherwise (3 for no memory).
int32_t aSpinner::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char*) {
  aObject* const owner = parent;
  if (!owner) Fatal(0, "Hey Scott! You have to set the parent before the init! Remember?", nullptr);
  int32_t error = aObject::init(atX, atY, w, h, nullptr);
  if (error != 0) return error;
  setParent(owner);
  aSpinnerButton* up = new aSpinnerButton;
  upButton = up;
  if (!up) return 3;
  if ((error = up->init(1, 1, 10, 10, nullptr)) != 0) return error;
  aSpinnerButton* down = new aSpinnerButton;
  downButton = down;
  if (!down) return 3;
  if ((error = down->init(1, 1, 10, 10, nullptr)) != 0) return error;
  up->setUpPicture(0xc);
  up->setDownPicture(0xd);
  down->setUpPicture(0x25);
  down->setDownPicture(0x26);
  up->draw();
  down->draw();
  const int32_t newW = up->width() > down->width() ? up->width() : down->width();
  resize(newW, up->height() + down->height());
  addChild(upButton);
  addChild(downButton);
  up->moveTo(0, 0, 0);
  down->moveTo(0, up->height(), 0);
  up->callback()->setMessage(parent, 0x15);
  down->callback()->setMessage(parent, 0x16);
  return -1;
}

void aSpinner::destroy() {
  if (aSpinnerButton* b = upButton) {
    b->destroy();
    delete b;
    upButton = nullptr;
  }
  if (aSpinnerButton* b = downButton) {
    b->destroy();
    delete b;
    downButton = nullptr;
  }
  aObject::destroy();
}
