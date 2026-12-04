// The original's G:\mcx\gui\Awindow.cpp: title bars and windows, menus, button bars (docs/gui.md), and a Smacker
// movie on the screen (docs/movies.md).
#include "gui/awindow.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "Camera/camera.h"
#include "Engine/font.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Packet.h"
#include "Lib/aError.h"
#include "Lib/cvmath.h"
#include "Smacker/smacker.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "Vfx/canvas.h"
#include "Vfx/sprites.h"
#include "Vfx/vfx.h"
#include "crt/ftol.h"
#include "crt/rand.h"
#include "gui/afont.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "sprite/mactor.h"

aObject* smackWindowPointer = nullptr;

namespace {
// The screen's buffer wiped: the original's loops, 640 by 480 at a byte a pixel (0x12c00 dwords), or at two
// (0x25800, the 16-bit mode of a full-screen movie). FIX (A): the port's screen is always a byte a pixel, so the
// 16-bit wipe wipes the one.
void wipeScreen() {
  uint8_t* p = screenPort->frame()->window->buffer;
  std::memset(p, 0, 640 * 480);
}

// The movie the screen shows alone, full screen: the original's DirectDraw way (fullScreen && gFullScreen), the
// screen in 16 bits and the movie drawn straight onto it in true colors. Otherwise the window's way: drawn into a
// buffer of its own with its colors remapped to the screen's, then copied. FIX (A): the port's screen is the same
// 8-bit screen in a window and full screen, so that movie takes the full-screen way in both, drawn in its own
// colors (the original's window mode remapped it to the colors before it, then put its own up a frame early:
// docs/movies.md).
bool directDraw(const aSmackerWindow* w) { return w->fullScreen != 0; }
}  // namespace

int32_t aSmackerWindow::init(const GuiRect* r, const GuiPoint* at) {
  int32_t left = r->left, top = r->top;
  if (at) {
    left += at->x;
    top += at->y;
  }
  return aObject::init(left, top, r->right, r->bottom, nullptr);
}

// The movie taken on. In a window: a pane like the window's frame, over a window of its own as big as the screen up
// to the frame's far corner (the movie is drawn there, then copied), and the movie's colors remapped to the
// screen's. -0x2b2c0000 when there was no memory for it.
int32_t aSmackerWindow::startSmackerMovie(Smack* movie, int32_t full) {
  fullScreen = full;
  smack = movie;
  shell.movieOver = 0;
  if (!directDraw(this)) {
    auto* pane = guiHeapNew<PANE>();
    moviePane = pane;
    if (!pane) return -0x2b2c0000;
    *pane = *frame();
    auto* window = guiHeapNew<WINDOW>();
    pane->window = window;
    if (!window) return -0x2b2c0000;
    if (pane->x1 < 0 || pane->y1 < 0) {
      window->buffer = nullptr;
    } else {
      window->x_max = pane->x1;
      window->y_max = pane->y1;
      window->stencil = nullptr;
      window->shadow = nullptr;
      window->buffer = static_cast<uint8_t*>(guiHeap->malloc(uint32_t((window->y_max + 1) * (window->x_max + 1))));
      if (!window->buffer) return -0x2b2c0000;
    }
  }
  if (!directDraw(this)) {
    uint8_t colors[768];
    std::memcpy(colors, application->palette, 768);
    SmackColorRemap(smack, colors, 0x100, 0);
  } else {
    // FIX (A): the original's field4c8 = 0, resetDirectDraw(width, height, 16) and SmackDDSurfaceType of the
    // primary surface (-1, a surface it can't draw on: the movie ends). The port's screen stays 8 bits: the movie
    // draws its own color numbers onto it (surface type 0) and its colors go on the screen (checkSmackerPalette).
    application->field4c8 = 0;
    surfaceType = 0;
  }
  return 0;
}

// The movie closed and the window let go: its pane, its window and its pixels (in a window), then aObject's and off
// the screen. Quirk (kept): Escape ends a movie (endSmackerMovie destroys it) and UpdateDisplay then ends and
// destroys it again; everything let go is cleared, so the second time does nothing more.
void aSmackerWindow::destroy() {
  SmackClose(smack);
  smack = nullptr;
  if (!directDraw(this)) {
    PANE* pane = moviePane;
    if (pane && pane->window) {
      guiHeap->free(pane->window->buffer);
      guiHeapDelete(pane->window);
    }
    guiHeapDelete(pane);
    moviePane = nullptr;
  }
  aObject::destroy();
  events.screenWindow->removeChild(this);
}

// Over: the movie closed, movieOver set (UpdateDisplay lets the window go), the window destroyed.
void aSmackerWindow::endSmackerMovie() {
  SmackClose(smack);
  smack = nullptr;
  shell.movieOver = 1;
  destroy();
}

// At a frame with new colors: in a window, the movie's remapped to the screen's; the movie the screen shows alone,
// when the game isn't full screen, puts its own on the screen (activateSmackerPalette). FIX (A): that movie always
// takes the original's full-screen way (directDraw), where the colors were the library's business: display puts
// them up.
void aSmackerWindow::checkSmackerPalette() {
  if (smack->NewPalette == 0) return;
  if (fullScreen == 0) {
    uint8_t colors[768];
    std::memcpy(colors, application->palette, 768);
    SmackColorRemap(smack, colors, 0x100, 0);
  } else if (!directDraw(this)) {
    application->activateSmackerPalette(smack->Palette);
  }
}

// Each frame: the movie drawn into its window's buffer (the first time over a wipe), the frame advanced when its time
// has come (movieOver after the last), and the buffer copied to the screen. Hidden, nothing; with no movie, the
// buffer (or the screen, for the movie the screen shows alone) wiped.
void aSmackerWindow::display() {
  if (showing == 0) return;
  if (IsHidden() != 0 && slide == 0) return;
  Smack* s = smack;
  if (!s) {
    if (fullScreen != 0) {
      wipeScreen();  // full screen 16 bits (0x25800 dwords), in a window 8 (0x12c00): FIX (A), the one
      return;
    }
    VFX_pane_wipe(moviePane, 0);
    return;
  }
  if (uint32_t(width()) < s->Width || uint32_t(height()) < s->Height)
    Fatal(0, "Movie is too big for its window", nullptr);
  uint8_t* buffer;
  uint32_t left, top, pitch, flags = 0;
  if (!directDraw(this)) {
    PANE* pane = moviePane;
    buffer = pane->window->buffer;
    pitch = uint32_t(pane->window->x_max + 1);
    top = uint32_t(pane->y0);
    left = uint32_t(pane->x0);
  } else {
    // Straight onto the screen (the original's locked primary surface, in the surface's format).
    flags = uint32_t(surfaceType);
    buffer = frame()->window->buffer;
    pitch = uint32_t(frame()->window->x_max + 1);
    top = uint32_t(frame()->y0);
    left = uint32_t(frame()->x0);
  }
  SmackToBuffer(s, left, top, pitch, s->Height, buffer, flags);
  if (firstFrame != 0) {
    if (fullScreen == 0)
      VFX_pane_wipe(moviePane, 0);
    else
      wipeScreen();  // 16 bits full screen, 8 in a window: FIX (A), as above
    firstFrame = 0;
  }
  if (SmackWait(smack) == 0) {
    // FIX (A): in its 16-bit mode the library drew each frame in its own colors; on the 8-bit screen they go up as
    // the frame is drawn (checkSmackerPalette, after it, would put up the next frame's: SmackNextFrame reads them).
    if (directDraw(this) && smack->NewPalette) application->activateSmackerPalette(smack->Palette);
    if (doAdvance() == 0) shell.movieOver = 1;
  }
  if (!directDraw(this) && moviePane) VFX_pane_copy(moviePane, 0, 0, frame(), 0, 0, -1);
}

void aSmackerWindow::draw() {
  if (smack) aObject::draw();
}

// The frame read last decoded, then the next read; 0 at the last (it isn't read past).
int32_t aSmackerWindow::doAdvance() {
  Smack* s = smack;
  SmackDoFrame(s);
  SmackToBufferRect(s, 0);
  if (s->FrameNum == s->Frames - 1) return 0;
  SmackNextFrame(s);
  return 1;
}

void endMovie(aSmackerWindow*& movie) {
  movie->endSmackerMovie();
  movie->destroy();
  delete movie;
  movie = nullptr;
}

// ---- The title bar and the window it tops ----

namespace {
// The original's `if (p) { p->destroy(); delete p; } p = 0` on each child it made.
template <typename T>
void dropChild(T*& slot) {
  if (T* o = slot) {
    o->destroy();
    delete o;
    slot = nullptr;
  }
}

// After a drag (and while one goes on): a title bar wholly off the scroll rect brings its window back to the edge it
// left by (as far as the bar's left, right, top or bottom).
void keepTitleOnScreen(aTitleBar* bar, const GuiRect& r) {
  aObject* w = bar->parent;
  if (bar->frame()->x0 > r.right) w->moveTo(r.right, w->frame()->y0, 0);
  if (bar->frame()->x0 + bar->width() < r.left) w->moveTo(r.left - bar->width(), w->frame()->y0, 0);
  if (bar->frame()->y0 > r.bottom) w->moveTo(bar->frame()->x0, r.bottom + 0xd, 0);
  if (bar->frame()->y0 + bar->height() < r.top) w->moveTo(bar->frame()->x0, r.top, 0);
}

GuiRect scrollRect() {
  return GuiRect{application->scrollLeft, application->scrollTop, application->scrollRight,
                 application->scrollBottom};
}
}  // namespace

// The button's parent's parent is the window. Held: the window sized so its bottom right is under the cursor, and
// drawn. FIX (A): the original's SetCapture and ReleaseCapture are the grab's and the release's.
void handleResizeButtonEvent(aObject* button, aEvent* e) {
  if (!button->parent) return;
  aObject* window = button->parent->parent;
  if (!window) return;
  switch (e->type) {
    case EVENT_LEFT_DOWN:
      application->grab(button);
      break;
    case EVENT_LEFT_UP:
      application->release();
      window->draw();
      break;
    case EVENT_MOUSE_MOVE:
      if (application->grabbedObject() == button) {
        const int32_t h = e->y - window->globalY();
        window->resize(e->x - window->globalX(), h);
        window->draw();
      }
      break;
    default:
      break;
  }
}

// Left down: the button takes the mouse. Up, holding it, in a window with a camera: the camera's swoopy flag
// flipped, the mouse let go. Quirk (kept): with no window or camera the button keeps the mouse.
void handleSwoopyButtonEvent(aObject* button, aEvent* e) {
  if (e->type == EVENT_LEFT_DOWN) {
    application->grab(button);
    button->draw();
    return;
  }
  if (e->type != EVENT_LEFT_UP || application->grabbedObject() != button) return;
  if (!button->parent) return;
  aObject* window = button->parent->parent;
  if (!window || !window->GetCamera()) return;
  window->GetCamera()->swoopy ^= 1;
  application->release();
  button->draw();
}

void titleBarPaint(aObject* o) {
  VFX_pane_wipe(o->port()->frame(), 0x1b);
  VFX_line_draw(o->port()->frame(), 0, 6, o->width() - 1, 6, 0, 0x10);
  VFX_line_draw(o->port()->frame(), 0, 7, o->width() - 1, 7, 0, 0x10);
}

void cameraBottomBarPaint(aObject* o) {
  VFX_pane_wipe(o->port()->frame(), 0x10);
  VFX_line_draw(o->port()->frame(), 0, 0, 0, 1, 0, 0x15);
  VFX_line_draw(o->port()->frame(), 1, 0, 1, 1, 0, 0x10);
}

void cameraLeftBarPaint(aObject* o) {
  VFX_line_draw(o->port()->frame(), 0, 0, 0, o->height(), 0, 0x15);
  VFX_line_draw(o->port()->frame(), 1, 0, 1, o->height(), 0, 0x10);
}

void cameraRightBarPaint(aObject* o) { VFX_pane_wipe(o->port()->frame(), 0x10); }

void bottomBarPaint(aObject* o) {
  o->SetBit(0, 0, 0xe);
  o->SetBit(o->width(), 0, 0xe);
  VFX_line_draw(o->port()->frame(), 1, 0, o->width(), 0, 0, 3);
  VFX_line_draw(o->port()->frame(), 0, 1, o->width(), 1, 0, 0xe);
}

void leftBarPaint(aObject* o) {
  o->SetBit(o->width(), o->height(), 0xe);
  VFX_line_draw(o->port()->frame(), 0, 0, 0, o->height(), 0, 0xe);
  VFX_line_draw(o->port()->frame(), 1, 0, 1, o->height() - 1, 0, 3);
}

void rightBarPaint(aObject* o) {
  o->SetBit(0, o->height(), 0xe);
  VFX_pane_wipe(o->port()->frame(), 8);
  VFX_line_draw(o->port()->frame(), 0, 0, 0, o->height() - 2, 0, 3);
  VFX_line_draw(o->port()->frame(), 1, 0, 1, o->height() - 1, 0, 0xe);
}

// Gray (8), its title in blackFont (" " for none). The buttons, each 4 by 4 until its picture sizes it: close at
// the right (art 0x12/0x13), the zooms at the left (0x14/0x15, 0x16/0x17) and the camera button left of close
// (0x18/0x19), those three hidden. 0, or the first error (the buttons aren't checked for memory).
int32_t aTitleBar::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  int32_t error = aObject::init(atX, atY, w, h, name);
  if (error != 0) return error;
  setBackColor(8);
  font = guiFonts.blackFont;
  setTitle(name ? name : " ");

  auto* close = new aCloseButton;
  closeButton = close;
  if ((error = close->init(0, 0, 4, 4, nullptr)) != 0) return error;
  close->setUpPicture(0x12);
  close->setDownPicture(0x13);
  addChild(close);
  close->moveTo(widthValue - closeButton->width(), 0, 0);

  auto* zoom1 = new aButton;
  zoomButton1 = zoom1;
  if ((error = zoom1->init(0, 0, 4, 4, nullptr)) != 0) return error;
  zoom1->setUpPicture(0x14);
  zoom1->setDownPicture(0x15);
  addChild(zoom1);
  zoomButton1->moveTo(0, 0, 0);

  auto* zoom2 = new aButton;
  zoomButton2 = zoom2;
  if ((error = zoom2->init(0, 0, 4, 4, nullptr)) != 0) return error;
  zoom2->setUpPicture(0x16);
  zoom2->setDownPicture(0x17);
  addChild(zoom2);
  zoomButton2->moveTo(zoomButton1->x() + zoomButton1->width(), 0, 0);
  showZoomButtons(0);

  auto* swoopy = new aTitleButton;
  swoopyButton = swoopy;
  if ((error = swoopy->init(0, 0, 4, 4, nullptr)) != 0) return error;
  swoopy->setUpPicture(0x18);
  swoopy->setDownPicture(0x19);
  addChild(swoopy);
  swoopy->moveTo(widthValue - closeButton->width() - swoopy->width(), 0, 0);
  swoopy->setEventRoutine(handleSwoopyButtonEvent);
  showSwoopyButton(0);
  return 0;
}

void aTitleBar::destroy() {
  dropChild(closeButton);
  dropChild(zoomButton1);
  dropChild(zoomButton2);
  dropChild(swoopyButton);
  aObject::destroy();
}

// The zoom buttons post 0x1a and 0x1b to the window.
void aTitleBar::SetZoomCallbacks() {
  if (aObject* window = parent) {
    zoomButton1->callback()->setMessage(window, 0x1a);
    zoomButton2->callback()->setMessage(window, 0x1b);
  }
}

// FIX (A): the original's strcpy has no bound; a title past 127 characters is cut there instead of running over
// the buttons' pointers.
void aTitleBar::setTitle(const char* text) {
  std::strncpy(title, text, sizeof(title) - 1);
  title[sizeof(title) - 1] = '\0';
}

// Shown, its callback posts 0xd (close) to the window.
void aTitleBar::showCloseButton(int32_t show) {
  if (!closeButton) return;
  closeButton->ShowGUIWindow(show);
  if (show != 0) closeButton->callback()->setMessage(parent, 0xd);
}

void aTitleBar::showZoomButton(int32_t show) {
  if (zoomButton1) zoomButton1->ShowGUIWindow(show);
}

void aTitleBar::showZoomButtons(int32_t show) {
  if (zoomButton1) zoomButton1->ShowGUIWindow(show);
  if (zoomButton2) zoomButton2->ShowGUIWindow(show);
}

void aTitleBar::showSwoopyButton(int32_t show) {
  if (swoopyButton) swoopyButton->ShowGUIWindow(show);
}

// The close and camera buttons kept at the right.
void aTitleBar::resize(int32_t w, int32_t h) {
  aObject::resize(w, h);
  closeButton->moveTo(widthValue - closeButton->width(), 0, 0);
  swoopyButton->moveTo(widthValue - closeButton->width() - swoopyButton->width(), 0, 0);
}

// Wide enough for the buttons shown: 4, or close's width and 5, and each zoom's width and 1.
int32_t aTitleBar::ResizeOK(int32_t w) {
  int32_t need = 4;
  if (closeButton && closeButton->IsShowing()) need = closeButton->width() + 5;
  if (zoomButton1 && zoomButton1->IsShowing()) need += zoomButton1->width() + 1;
  if (zoomButton2 && zoomButton2->IsShowing()) need += zoomButton2->width() + 1;
  return w >= need;
}

// Its back color, a light line along the top and down the left (0xe), a dark one (3) along the bottom as wide as
// the window and 2; the title 3 in (past the zoom buttons when they show), 3 down.
void aTitleBar::draw() {
  VFX_pane_wipe(portValue->frame(), backColor());
  VFX_line_draw(portValue->frame(), 0, 0, width(), 0, 0, 0xe);
  VFX_line_draw(portValue->frame(), 0, 0, 0, 0xd, 0, 0xe);
  if (aObject* window = parent) {
    const int32_t y1 = height() - 1;
    const int32_t x1 = window->width() + 2;
    VFX_line_draw(portValue->frame(), 1, height() - 1, x1, y1, 0, 3);
  }
  int32_t textX = 3;
  if (zoomButton1 && zoomButton1->IsShowing())
    textX = zoomButton1->x() + zoomButton1->width() + zoomButton2->width() + 3;
  aFont::writeString(font, portValue->frame(), textX, 3, reinterpret_cast<uint8_t*>(title), -1);
  aObject::draw();
}

// Left down: the window brought to the front (the screen redrawn) if it isn't, the mouse taken, the window's drag
// started. Moved, holding it: the window follows the cursor (unless over an object at depth 100), kept partly on
// the screen. Up: the same, the window's children from the tenth shown, the object under the cursor entered.
void aTitleBar::handleEvent(aEvent* e) {
  aObject* window = parent;
  // FIX (A): a bar with no window reads its window through null in the original (a crash); here only its paint.
  if (!window && e->type != EVENT_PAINT) return;
  switch (e->type) {
    case EVENT_LEFT_DOWN: {
      objectDrag.lastX = e->x - window->x();
      objectDrag.lastY = e->y - window->y();
      if (window && window->parent && window->parent->foremostChild(window->depth()) != window) {
        window->bringToFront(0);
        aRedrawScreen();
      }
      application->grab(this);
      window->startDrag(window->x(), window->y());
      window->draw();
      break;
    }
    case EVENT_LEFT_UP: {
      if (application->grabbedObject() != this) break;
      const GuiRect r = scrollRect();
      window->stopDrag();
      int16_t i = 9;
      if (window->numberOfChildren() > 9) {
        do {
          window->child(i)->ShowGUIWindow(1);
          i = int16_t(i + 1);
        } while (i < window->numberOfChildren());
      }
      window->moveTo(e->x - objectDrag.lastX, e->y - objectDrag.lastY, 0);
      if (rectIntersect(r) == 0) keepTitleOnScreen(this, r);
      window->draw();
      application->release();
      if (aObject* under = events.screenWindow->findObject(e->x, e->y)) under->enter();
      break;
    }
    case EVENT_MOUSE_MOVE: {
      if (application->grabbedObject() != this) break;
      const GuiRect r = scrollRect();
      aObject* under = events.screenWindow->findObject(e->x, e->y);
      if (under && under->depth() == 100) break;
      window->moveTo(e->x - objectDrag.lastX, e->y - objectDrag.lastY, 0);
      if (rectIntersect(r) == 0) keepTitleOnScreen(this, r);
      break;
    }
    case EVENT_PAINT:
      draw();
      break;
    default:
      break;
  }
}

// Clear (not transparent). The bar 13 high over it, 12 wider (from 2 left of it), its edges: the left 2 wide, the
// bottom 2 high and 4 wider, the right 10 wide and 2 taller with the resize corner (art 0x29, 8 by 8) at its foot.
// Then the window moved 13 down, under its bar. Fatal when a piece can't be made.
int32_t aTitleWindow::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  int32_t error = aObject::init(atX, atY, w, h, name);
  if (error != 0) return error;
  SetTransparent(0);

  auto* bar = new aTitleBar;
  titleBar = bar;
  if (!bar) Fatal(0, "Not enough memory to allocate titlebar", nullptr);
  if ((error = bar->init(0, 0, w + 0xc, 0xd, name)) != 0) return error;
  addChild(bar);
  titleBar->showCloseButton(1);
  titleBar->moveTo(-2, -0xd, 0);
  titleBar->SetZoomCallbacks();

  aObject* left = new aObject;
  leftBar = left;
  if (!left) Fatal(0, "Not enough memory to allocate left bar", nullptr);
  left->init(0, 0, 2, h, nullptr);
  left->setPaintRoutine(leftBarPaint);
  addChild(left);
  leftBar->moveTo(-2, 0, 0);

  aObject* bottom = new aObject;
  bottomBar = bottom;
  if (!bottom) Fatal(0, "Not enough memory to allocate bottom bar", nullptr);
  if ((error = bottom->init(0, 0, w + 4, 2, nullptr)) != 0) return error;
  bottom->setPaintRoutine(bottomBarPaint);
  addChild(bottom);
  bottomBar->moveTo(-2, h, 0);

  aObject* right = new aObject;
  rightBar = right;
  if (!right) Fatal(0, "Not enough memory to allocate right bar", nullptr);
  if ((error = right->init(0, 0, 10, h + 2, nullptr)) != 0) return error;
  right->setPaintRoutine(rightBarPaint);
  addChild(right);
  right = rightBar;
  right->moveTo(w, 0, 0);

  aObject* corner = new aObject;
  resizeButton = corner;
  if (!corner) Fatal(0, "Not enough memory to allocate resize area", nullptr);
  if ((error = corner->init(0, 0, 8, 8, nullptr)) != 0) return error;
  corner->setBackground(0x29);
  corner->draw();
  right->addChild(corner);
  const int32_t rightH = right->height();
  corner->moveTo(2, rightH - corner->height(), 0);
  corner->setEventRoutine(handleResizeButtonEvent);
  moveTo(atX, atY + 0xd, 0);
  return 0;
}

void aTitleWindow::destroy() {
  dropChild(titleBar);
  dropChild(leftBar);
  dropChild(resizeButton);
  dropChild(rightBar);
  dropChild(bottomBar);
  aObject::destroy();
}

// Its back color; while it is dragged (and not iconized) only its bar and edges, else everything.
void aTitleWindow::draw() {
  VFX_pane_wipe(portValue->frame(), backColor());
  if (dragging() == 0 || stateValue == 2) {
    aObject::draw();
    return;
  }
  titleBar->draw();
  leftBar->draw();
  rightBar->draw();
  rightBar->draw();
  bottomBar->draw();
  if (resizeButton) resizeButton->draw();
}

// Not below 0 or narrower than the bar's buttons; on the grid, to the nearer 40 (at least 40 wide). The bar and
// edges sized and placed to fit.
void aTitleWindow::resize(int32_t w, int32_t h) {
  if (w < 0 || h < 0 || titleBar->ResizeOK(w) == 0) return;
  if (gridSnap != 0) {
    if (w % 0x28 > 0x13) w += 0x28;
    w -= w % 0x28;
    if (w == 0) w = 0x28;
    if (h % 0x28 > 0x13) h += 0x28;
    h -= h % 0x28;
  }
  aObject::resize(w, h);
  titleBar->resize(w + 0xc, titleBar->height());
  leftBar->resize(leftBar->width(), h);
  rightBar->resize(rightBar->width(), h);
  rightBar->moveTo(w, 0, 0);
  bottomBar->resize(w + 4, bottomBar->height());
  bottomBar->moveTo(-2, h, 0);
  const int32_t cornerH = resizeButton->height();
  resizeButton->moveTo(2, rightBar->height() - cornerH, 0);
}

void aTitleWindow::setTitle(const char* text) {
  if (titleBar) titleBar->setTitle(text);
}

// ---- The menu ----

namespace {
const char kSeparator[] = "::::";

// The original cuts the caller's own string at 39 when it is longer (kept: the caller's buffer is written).
void copyItem(char* slot, char* text) {
  if (std::strlen(text) >= 0x28) text[0x27] = '\0';
  std::strcpy(slot, text);
}

// _strcmpi: the two strings compared as lowercase.
int32_t compareNoCase(const char* a, const char* b) {
  for (;; ++a, ++b) {
    int32_t ca = static_cast<unsigned char>(*a), cb = static_cast<unsigned char>(*b);
    if (ca >= 'A' && ca <= 'Z') ca += 0x20;
    if (cb >= 'A' && cb <= 'Z') cb += 0x20;
    if (ca != cb || ca == 0) return ca - cb;
  }
}
}  // namespace

// Black (0), at x, y; whiteFont, an item the font's height and 8 high. 1,000 bytes of item text from guiHeap
// (0xbadd0001 when there isn't room); every item's number -1.
int32_t aMenu::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  font = nullptr;
  count = 0;
  selected = -1;
  items = nullptr;
  int32_t error = aObject::init(atX, atY, w, h, name);
  if (error != 0) return error;
  font = guiFonts.whiteFont;
  items = static_cast<char*>(guiHeap->malloc(1000));
  if (!items) return -0x4522ffff;
  for (int32_t i = 0; i < 25; ++i) {
    callbacks[i] = nullptr;
    itemData[i] = -1;
    letters[i] = 0;
  }
  std::memset(items, 0, 1000);
  setBackColor(0);
  moveTo(atX, atY, 0);
  const int32_t fontH = font->height();
  hasLetters = 0;
  itemHeight = fontH + 8;
  rightAlign = 0;
  return 0;
}

void aMenu::destroy() {
  if (items) {
    guiHeap->free(items);
    items = nullptr;
  }
  for (int16_t i = 0; i < count; i = int16_t(i + 1)) {
    if (callbacks[i]) {
      freeCallback(callbacks[i]);
      callbacks[i] = nullptr;
    }
  }
  count = 0;
  selected = -1;
  aObject::destroy();
}

// Up: the item under the cursor chosen; over the menu, its callback; the menu hidden and the mouse let go either
// way. Moved: the item under the cursor lit. aObject's handling after.
void aMenu::handleEvent(aEvent* e) {
  if (e->type == EVENT_LEFT_UP) {
    const int32_t atY = e->y;
    selected = (atY - globalY()) / itemHeight;
    if (pointInside(e->x, atY) != 0 && selected > -1 && selected < count && callbacks[selected])
      callbacks[selected]->exec();
    ShowGUIWindow(0);
    application->release();
  } else if (e->type == EVENT_MOUSE_MOVE) {
    const int32_t item = (e->y - globalY()) / itemHeight;
    if (item != selected) {
      selected = item;
      draw();
    }
  }
  aObject::handleEvent(e);
}

// Its back color and aObject's drawing, then (unless dragged) a box in 0xf; each item's text 2 in (or against the
// right, 6 in), 4 down, its letter 3 from the right, the lit one on 0xb, a line (0xf) over each, a separator a line
// (9) across its middle.
void aMenu::draw() {
  const int32_t half = itemHeight / 2;
  int32_t top = 0;
  char* text = items;
  VFX_pane_wipe(portValue->frame(), backColorValue);
  aObject::draw();
  if (dragging() != 0) return;
  VFX_line_draw(portValue->frame(), 0, 0, width() - 1, 0, 0, 0xf);
  {
    const int32_t y1 = height() - 1;
    const int32_t x1 = width() - 1;
    VFX_line_draw(portValue->frame(), width() - 1, 0, x1, y1, 0, 0xf);
  }
  {
    const int32_t y1 = height() - 1;
    const int32_t x1 = width() - 1;
    VFX_line_draw(portValue->frame(), 0, height() - 1, x1, y1, 0, 0xf);
  }
  VFX_line_draw(portValue->frame(), 0, 0, 0, height() - 1, 0, 0xf);
  for (int16_t i = 0; i < count; i = int16_t(i + 1)) {
    if (std::strcmp(text, kSeparator) == 0) {
      const int32_t mid = half + top;
      VFX_line_draw(portValue->frame(), 4, mid, width() - 8, mid, 0, 9);
    } else {
      if (i == selected) FillBox(1, int16_t(top + 1), int16_t(width() - 1), int16_t(top + itemHeight), 0xb);
      int32_t textX = 2;
      if (rightAlign != 0) {
        const int32_t textW = font->width(reinterpret_cast<uint8_t*>(text));
        textX = width() + (-6 - textW);
      }
      aFont::writeString(font, portValue->frame(), textX, top + 4, reinterpret_cast<uint8_t*>(text), -1);
      if (letters[i] != 0) {
        const int32_t letterW = font->width(uint8_t(letters[i]));
        const int32_t letterX = width() + (-3 - letterW);
        aFont::writeChar(font, portValue->frame(), letterX, top + 4, uint8_t(letters[i]));
      }
    }
    VFX_line_draw(portValue->frame(), 1, top, width() - 2, top, 0, 0xf);
    text += 0x28;
    top += itemHeight;
  }
}

// As wide as the widest item's text and 4, times 1.25 (and a "W" and 6 more with letters), as high as the items;
// resized only when that changes.
void aMenu::ResizeMenu() {
  const int32_t h = (font->height() + 8) * count;
  int32_t w = 0;
  uint8_t* text = reinterpret_cast<uint8_t*>(items);
  for (int16_t i = 0; i < count; i = int16_t(i + 1)) {
    if (double(w) < double(font->width(text) + 4) * 1.25) w = crt_ftol(double(font->width(text) + 4) * 1.25);
    text += 0x28;
  }
  if (hasLetters != 0) w = w + font->width(reinterpret_cast<const uint8_t*>("W")) + 6;
  if (width() == w && height() == h) return;
  resize(w, h);
}

// Its index, -0x1111ffff when full (25), -0x1111fffe with no room for its callback.
int32_t aMenu::AddItem(char* text) {
  width();  // read and dropped, as the original
  const int32_t n = count;
  if (n >= 25) return -0x1111ffff;
  auto* c = new aCallback;
  if (!c) return -0x1111fffe;
  callbacks[n] = c;
  itemData[count] = 0;
  copyItem(items + count * 0x28, text);
  ++count;
  ResizeMenu();
  return count - 1;
}

// The first item with that text, in any case (none: 0).
int32_t aMenu::RemoveItem(const char* text) {
  int16_t i = 0;
  while (i < count && compareNoCase(items + i * 0x28, text) != 0) i = int16_t(i + 1);
  return RemoveItem(i);
}

// The items after it moved up: their callbacks, numbers and text. Quirk (kept): their letters stay where they were.
int32_t aMenu::RemoveItem(int16_t index) {
  const int32_t at = index;
  if (at >= count) return 0;
  if (at < 0) return 0;  // FIX (A): the original reads and writes before its lists
  if (callbacks[at]) freeCallback(callbacks[at]);
  int16_t j = index;
  while (j < count - 1) {
    callbacks[j] = callbacks[j + 1];
    itemData[j] = itemData[j + 1];
    j = int16_t(j + 1);
  }
  callbacks[j] = nullptr;
  itemData[j] = 0;
  char* slot = items + at * 0x28;
  std::memmove(slot, slot + 0x28, size_t(int16_t((0x18 - index) * 0x28)));
  --count;
  ResizeMenu();
  return 1;
}

// Quirk (kept): returns the new count (AddItem the index), and the menu isn't resized.
int32_t aMenu::AddSeparator() {
  const int32_t n = count;
  if (n >= 25) return -0x1111ffff;
  std::strcpy(items + n * 0x28, kSeparator);
  count = n + 1;
  return n + 1;
}

// FIX (A): a separator has no callback, which the original writes through (a crash), and a negative index reads
// before the list; here both do nothing.
void aMenu::SetCallback(int16_t index, void (*routine)()) {
  if (index < count && index >= 0 && callbacks[index]) callbacks[index]->setExec(routine);
}

void aMenu::SetMessage(int16_t index, aObject* target, int32_t type) {
  if (index < count && index >= 0 && callbacks[index]) callbacks[index]->setMessage(target, type);
}

int32_t aMenu::ChangeItemString(int16_t index, char* text) {
  if (index >= count || index < 0) return -0x1111fffd;  // FIX (A): negative, as SetCallback's
  copyItem(items + index * 0x28, text);
  ResizeMenu();
  return 0;
}

// Moved onto the scroll rect: its left and top edges to the rect's, its right and bottom 10 inside.
void aMenu::KeepOnScreen() {
  const int32_t l = application->scrollLeft, t = application->scrollTop;
  const int32_t r = application->scrollRight, b = application->scrollBottom;
  if (x() < l) moveTo(l, y(), 0);
  if (y() < t) moveTo(x(), t, 0);
  if (x() + width() > r) {
    const int32_t atY = y();
    moveTo(r - width() - 10, atY, 0);
  }
  if (y() + height() > b) {
    const int32_t atY = b - height() - 10;
    moveTo(x(), atY, 0);
  }
}

// FIX (A): a negative index as past the count (the original reads and writes before the lists).
void aMenu::SetItemData(int16_t index, int32_t data) {
  if (index < count && index >= 0) itemData[index] = data;
}

int32_t aMenu::GetItemData(int16_t index) { return index >= count || index < 0 ? -0x1111fffd : itemData[index]; }

void aMenu::SetItemLetter(int16_t index, char letter) {
  if (index < count && index >= 0) {
    letters[index] = letter;
    hasLetters = 1;
    ResizeMenu();
  }
}

char aMenu::GetItemLetter(int16_t index) { return index >= count || index < 0 ? '\x03' : letters[index]; }

// ---- The button bars ----

namespace {
// Both bars' PlaceButtons: sized to the rows (or columns) of maxLength, the buttons placed in order along them.
template <typename Button>
void placeButtons(aObject* bar, int16_t maxLength, int32_t count, Button* const* buttons, int32_t horizontal,
                  int32_t buttonW, int32_t buttonH) {
  const int32_t perLine = maxLength;
  if (perLine == 0) return;  // FIX (A): the original divides by zero (a crash); here nothing is laid out
  const int32_t along = perLine < count ? perLine : count;
  int16_t lines = int16_t(count / perLine);
  if (count % perLine != 0) lines = int16_t(lines + 1);
  if (horizontal != 0)
    bar->resize(int16_t(along) * buttonW, lines * buttonH);
  else
    bar->resize(lines * buttonW, int16_t(along) * buttonH);
  int16_t col = 0, row = 0;
  for (int16_t i = 0; i < count; i = int16_t(i + 1)) {
    buttons[i]->moveTo(col * buttonW, row * buttonH, 0);
    if (horizontal != 0) {
      col = int16_t(col + 1);
      if (col == maxLength) {
        col = 0;
        row = int16_t(row + 1);
      }
    } else {
      row = int16_t(row + 1);
      if (row == maxLength) {
        row = 0;
        col = int16_t(col + 1);
      }
    }
  }
}
}  // namespace

// A title window, black, with no close button; 8 buttons to a row.
int32_t aToolBar::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  const int32_t error = aTitleWindow::init(atX, atY, w, h, name);
  setBackColor(0);
  if (titleBar) titleBar->showCloseButton(0);
  maxLength = 8;
  return error;
}

void aToolBar::destroy() {
  for (int16_t i = 0; i < count; i = int16_t(i + 1)) dropChild(buttons[i]);
  aTitleWindow::destroy();
}

int32_t aToolBar::AddButton(aToolButton* button) {
  if (count >= 25) return -0x1111ffff;
  buttons[count] = button;
  ++count;
  addChild(button);
  PlaceButtons();
  return 0;
}

// Taken out (not freed) and the rest moved up. Quirk (kept): the slot past the last is cleared, not the last, so
// the last stays in it twice; with 25 that slot is `horizontal`.
int32_t aToolBar::RemoveButton(int32_t index) {
  if (index >= count || index < 0) return -0x1111fffd;  // FIX (A): negative, read before the list there
  removeChild(GetButton(index));
  for (int32_t i = index; i < count - 1; ++i) buttons[i] = buttons[i + 1];
  if (count < 25)
    buttons[count] = nullptr;
  else
    horizontal = 0;
  --count;
  PlaceButtons();
  return 0;
}

aToolButton* aToolBar::GetButton(int32_t index) { return index > 0x18 || index < 0 ? nullptr : buttons[index]; }

int32_t aToolBar::IsPushed(int32_t index) { return GetButton(index) ? GetButton(index)->pushed : 0; }

void aToolBar::SetHorizontal(int32_t on) {
  horizontal = on;
  PlaceButtons();
}

void aToolBar::SetMaxLength(int16_t length) {
  maxLength = length;
  PlaceButtons();
}

void aToolBar::PlaceButtons() { placeButtons(this, maxLength, count, buttons, horizontal, buttonW, buttonH); }

int32_t aWindowBar::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  const int32_t error = aObject::init(atX, atY, w, h, name);
  setBackColor(0);
  maxLength = 8;
  return error;
}

void aWindowBar::destroy() {
  for (int16_t i = 0; i < count; i = int16_t(i + 1)) dropChild(buttons[i]);
  aObject::destroy();
}

// Put in at the index (up to the count), the ones from there moved down.
int32_t aWindowBar::InsertButton(aButton* button, int32_t index) {
  if (count >= 25 || index > count || index < 0) return -0x1111ffff;  // FIX (A): negative, written before the list
  for (int32_t i = count; i > index; --i) buttons[i] = buttons[i - 1];
  buttons[index] = button;
  ++count;
  addChild(button);
  PlaceButtons();
  return 0;
}

int32_t aWindowBar::AddButton(aButton* button) {
  if (count >= 25) return -0x1111ffff;
  buttons[count] = button;
  ++count;
  addChild(button);
  PlaceButtons();
  return 0;
}

// As aToolBar's, the quirk too.
int32_t aWindowBar::RemoveButton(int32_t index) {
  if (index >= count || index < 0) return -0x1111fffd;  // FIX (A): as aToolBar's
  removeChild(GetButton(index));
  for (int32_t i = index; i < count - 1; ++i) buttons[i] = buttons[i + 1];
  if (count < 25)
    buttons[count] = nullptr;
  else
    horizontal = 0;
  --count;
  PlaceButtons();
  return 0;
}

void aWindowBar::SetHorizontal(int32_t on) {
  horizontal = on;
  PlaceButtons();
}

void aWindowBar::SetMaxLength(int16_t length) {
  maxLength = length;
  PlaceButtons();
}

void aWindowBar::PlaceButtons() { placeButtons(this, maxLength, count, buttons, horizontal, buttonW, buttonH); }

// MCX.EXE 2.99.7.2601 @ 0x0061b920 (the file's static initializer, Awindow.cpp line 1552), which jumps to
// MCX.EXE 2.99.7.2601 @ 0x0061b930 (FUN_0061b930): a bare ret, a file-scope object with nothing to construct.
// Nothing to port.

// The start-up animation (never made; preserved). docs/gui.md, "The start-up animation".

int32_t satPos[12][2];
int32_t noiseSample = 0;

aStartupWindow::aStartupWindow() {
  bunkerShapes = nullptr;
  step = 0;
  static const int32_t points[12][2] = {{0x12f, 0x196}, {0x14e, 0x17f}, {0x17e, 0x150}, {0x1eb, 0x71},
                                        {0x14e, 0x17f}, {0x17e, 0x150}, {0x193, 0x138}, {0x1a3, 0x125},
                                        {0x1ec, 0x8a},  {0x1e6, 0xa9},  {0x1ec, 0x8a},  {0x1eb, 0x71}};
  std::memcpy(satPos, points, sizeof satPos);
}

// Its three shape tables freed (malloc's), aObject's destroy, then taken off the screen.
void aStartupWindow::destroy() {
  for (uint8_t* table : {bunkerShapes, uplinkShapes, staticShapes})
    if (table) sprites::forgetTable(table);
  std::free(bunkerShapes);
  bunkerShapes = nullptr;
  std::free(uplinkShapes);
  uplinkShapes = nullptr;
  std::free(staticShapes);
  staticShapes = nullptr;
  aObject::destroy();
  if (events.screenWindow) events.screenWindow->removeChild(this);  // FIX (A): no screen, nothing to leave
}

namespace {
// An art.pak packet read whole into a malloc block: 0 and the block; -1 with no memory (the block nullptr); else
// seekPacket's or open's error.
int32_t readArtPacket(File& file, int32_t packet, uint8_t*& into) {
  int32_t result = artFile->seekPacket(packet);
  if (result != 0) return result;
  result = file.open(artFile, artFile->getPacketSize(), 0x32);
  if (result != 0) return result;
  into = static_cast<uint8_t*>(std::malloc(file.fileSize()));
  if (!into) return -1;
  file.read(into, file.fileSize());
  sprites::registerTable(into, file.fileSize());  // the shape draws' bounds (Vfx/canvas.h)
  file.close();
  return 0;
}
}  // namespace

// The three shape tables, art.pak's packets 0x2d, 0x2e and 0x2f, and the satellite (0 to 11). 0; -1 with no memory
// for one, else the packet file's error (the tables read before it kept).
int32_t aStartupWindow::setup() {
  File file;
  int32_t result = readArtPacket(file, 0x2d, bunkerShapes);
  if (result != 0) return result;
  if ((result = readArtPacket(file, 0x2e, uplinkShapes)) != 0) return result;
  if ((result = readArtPacket(file, 0x2f, staticShapes)) != 0) return result;
  field4bc = 0;
  satellite = RandomNumber(12);
  return 0;
}

// Each row of its frame's window, from the top: 30 in 100 random dark pixels (0 to 31) across its width; else half
// of those left a copy of a random row. Quirk (kept): the rows are the window's (the screen's, from its top left),
// a row the object's width long, so it lands right only on a window of the screen's width at 0, 0.
void aStartupWindow::doStatic() {
  for (int32_t row = 0; row < height(); ++row) {
    if (RollDice(0x1e) != 0) {
      for (int32_t x = 0; x < width(); ++x) {
        const uint32_t color = uint32_t(crt_rand()) & 0x1f;
        AG_pixel_write(frame(), x, row, color);
      }
    } else if (RollDice(0x32) != 0) {
      WINDOW* window = frame()->window;
      uint8_t* to = window->buffer + width() * row;
      const int32_t from = RandomNumber(height());
      const int32_t w = width();
      // FIX (A): only within the window's pixels (an object bigger than its window copied past them).
      const int64_t size = int64_t(window->x_max + 1) * (window->y_max + 1);
      if (int64_t(w) * (std::max(row, from) + 1) <= size) std::memmove(to, window->buffer + from * w, size_t(w));
    }
  }
}

// The static wiped (the frame to color 0).
void aStartupWindow::endStatic() { VFX_pane_wipe(frame(), 0); }

// One step of the script (step, then counted on), only while it shows and, hidden, still sliding, and with a sound
// system. The steps' sounds: 0x10 a click (each piece of text and line), 0x0f a dot, 0x11 the first and "GO", 0x20
// the static's start, 0x21 the static's hiss. From step 0xaa: static (1 in 10), or 3 in 10 of the rest the static
// under the second static picture. A table setup never read (null) draws nothing: the shape draws read only
// registered tables (Vfx/canvas.h; the original read through null).
void aStartupWindow::display() {
  if (showing == 0) return;
  if (IsHidden() != 0 && slide == 0) return;
  const int32_t now = step++;
  SoundSystem* sounds = soundSystem;
  Font* font = lineFont;
  if (!sounds) return;
  int32_t sample = 0x10;
  // lineFont plain (scale 1) or big (1.6, its sizes scaled).
  auto plain = [&] {
    font->scale = 1.0f;
    font->scaled = 0;
  };
  auto big = [&] {
    font->scale = 1.6f;
    font->scaled = 1;
  };
  const int32_t satX = satPos[satellite][0], satY = satPos[satellite][1];
  // A piece of text at the pen's place past x (the pen then past it); first: at x, the pen its width.
  auto first = [&](int32_t x, int32_t y, const char* text) {
    plain();
    font->print(x, y, text, 0xfd, frame());
    pen = font->printWidth(text, 0);
  };
  auto next = [&](int32_t x, int32_t y, const char* text, const char* measured) {
    plain();
    const int32_t at = pen;
    font->print(at + x, y, text, 0xfd, frame());
    pen = font->printWidth(measured, 0) + at;
  };
  auto last = [&](int32_t x, int32_t y, const char* text) {  // the pen left where it was
    plain();
    font->print(pen + x, y, text, 0xfd, frame());
  };
  // The bunker, its antenna's dot and the line to its name, the name and "Uplinking...", the link to the satellite
  // and on along its height to the left.
  auto bunker = [&] {
    AG_shape_draw(frame(), bunkerShapes, 0, 0x140, 0xf0);
    AG_ellipse_fill(frame(), 0x10a, 0xe5, 3, 3, 0xfd);
    VFX_line_draw(frame(), 0x10a, 0xe5, 0x1c1, 400, 0, 0xfd);
    plain();
    font->print(0x1c2, 0x18b, "Forward Command Bunker", 0xfd, frame());
    big();
    font->print(0x1c2, 0x19f, "Uplinking...", 0xfc, frame());
    VFX_line_draw(frame(), 0x10a, 0xe5, satX, satY, 0, 0xfe);
    VFX_line_draw(frame(), satX, satY, 10, satY, 0, 0xfd);
  };
  if (now + 1 >= 0xab) {
    // Case 0xae of the step's switch is this one's tail (doStatic, the second picture), reached only from here.
    if (RollDice(10) != 0) {
      doStatic();
      AG_shape_draw(frame(), staticShapes, 0, 0x140, 0xf0);
    } else if (RollDice(0x1e) != 0) {
      sounds->update();
      doStatic();
      AG_shape_draw(frame(), staticShapes, 1, 0x140, 0xf0);
    }
    return;
  }
  switch (now) {
    case 0x00:
      AG_shape_draw(frame(), bunkerShapes, 0, 0x140, 0xf0);
      sample = 0x11;
      break;
    case 0x09:
      AG_ellipse_fill(frame(), 0x10a, 0xe5, 3, 3, 0xfd);
      sample = 0x0f;
      break;
    case 0x13: VFX_line_draw(frame(), 0x10a, 0xe5, 0x1c1, 400, 0, 0xfd); break;
    // "Forward Command Bunker", two letters a step.
    case 0x1d:
      pen = 0;
      first(0x1c7, 0x18b, "Fo");
      break;
    case 0x1e: next(0x1c7, 0x18b, "rw", "rw"); break;
    case 0x1f: next(0x1c7, 0x18b, "ar", "ar"); break;
    case 0x20:
    case 0x24: next(0x1c7, 0x18b, "d ", "d "); break;
    case 0x21: next(0x1c7, 0x18b, "Co", "Co"); break;
    case 0x22: next(0x1c7, 0x18b, "mm", "mm"); break;
    case 0x23: next(0x1c7, 0x18b, "an", "an"); break;
    case 0x25: next(0x1c7, 0x18b, "Bu", "Bu"); break;
    case 0x26: last(0x1c7, 0x18b, "nker"); break;
    case 0x27:
      big();
      font->print(0x1c2, 0x19f, "Uplinking...", 0xfc, frame());
      break;
    case 0x31: VFX_line_draw(frame(), 0x10a, 0xe5, satX, satY, 0, 0xfe); break;
    case 0x3b:
      sounds->playDigitalSample(0x20, 1, nullptr, 0, 0);
      sounds->update();
      doStatic();
      return;
    case 0x3c:
    case 0x3d:
    case 0x3e:
    case 0x3f:
    case 0x40:
    case 0x41:
    case 0x42:
    case 0x43:
    case 0x44:
      VFX_pane_wipe(frame(), 0);
      bunker();
      sounds->update();
      doStatic();
      AG_shape_draw(frame(), uplinkShapes, 0, 0x140, 0xf0);
      return;
    case 0x45:
      endStatic();
      bunker();
      sounds->playDigitalSample(0x10, 1, nullptr, 0, 0);
      sounds->update();
      AG_ellipse_fill(frame(), satX, satY, 2, 2, 0xfc);
      return;
    // "CommSat CSM-43a" under the satellite's line. Quirk (kept): "mS" measured as "Ms".
    case 0x4f: first(10, satY + 10, "Co"); break;
    case 0x50: next(10, satY + 10, "mS", "Ms"); break;
    case 0x51: next(10, satY + 10, "at", "at"); break;
    case 0x52: next(10, satY + 10, " C", " C"); break;
    case 0x53: next(10, satY + 10, "SM", "SM"); break;
    case 0x54: next(10, satY + 10, "-4", "-4"); break;
    case 0x55: next(10, satY + 10, "3a", "3a"); break;
    // "Establishing Protocols" below it.
    case 0x59: first(10, satY + 0x19, "Es"); break;
    case 0x5a: next(10, satY + 0x19, "ta", "ta"); break;
    case 0x5b: next(10, satY + 0x19, "bl", "bl"); break;
    case 0x5c: next(10, satY + 0x19, "is", "is"); break;
    case 0x5d: next(10, satY + 0x19, "hi", "hi"); break;
    case 0x5e: next(10, satY + 0x19, "ng", "ng"); break;
    case 0x5f: next(10, satY + 0x19, " P", " P"); break;
    case 0x60: next(10, satY + 0x19, "ro", "ro"); break;
    case 0x61: next(10, satY + 0x19, "to", "to"); break;
    case 0x62: last(10, satY + 0x19, "cols"); break;
    case 0x63:
      sounds->playDigitalSample(0x10, 1, nullptr, 0, 0);
      sounds->update();
      return;
    // "Establishing Downlink" below that.
    case 0x6d: first(10, satY + 0x2d, "Es"); break;
    case 0x6e: next(10, satY + 0x2d, "ta", "ta"); break;
    case 0x6f: next(10, satY + 0x2d, "bl", "bl"); break;
    case 0x70: next(10, satY + 0x2d, "is", "is"); break;
    case 0x71: next(10, satY + 0x2d, "hi", "hi"); break;
    case 0x72: next(10, satY + 0x2d, "ng", "ng"); break;
    case 0x73: next(10, satY + 0x2d, " D", " D"); break;
    case 0x74: next(10, satY + 0x2d, "ow", "ow"); break;
    case 0x75: next(10, satY + 0x2d, "nl", "nl"); break;
    case 0x76: last(10, satY + 0x2d, "ink"); break;
    // The downlink: from the satellite down to the field site's dot, and a line on to its name.
    case 0x77: VFX_line_draw(frame(), satX, satY, 0xf3, 0x101, 0, 0xfd); break;
    case 0x81:
      AG_ellipse_fill(frame(), 0xf3, 0x101, 5, 5, 0xfb);
      sample = 0x0f;
      break;
    case 0x8b: VFX_line_draw(frame(), 0xf3, 0x101, 0x1b, 0x101, 0, 0xfd); break;
    // "Field Site Linking..." over that line, then "GO" below it.
    case 0x95: first(0x1b, 0x104, "Fi"); break;
    case 0x96: next(0x1b, 0x104, "el", "el"); break;
    case 0x97: next(0x1b, 0x104, "d ", "d "); break;
    case 0x98: next(0x1b, 0x104, "Si", "Si"); break;
    case 0x99: next(0x1b, 0x104, "te", "te"); break;
    case 0x9a: next(0x1b, 0x104, " L", " L"); break;
    case 0x9b: next(0x1b, 0x104, "in", "in"); break;
    case 0x9c: next(0x1b, 0x104, "ki", "ki"); break;
    case 0x9d: next(0x1b, 0x104, "ng", "ng"); break;
    case 0x9e: last(0x1b, 0x104, "..."); break;
    case 0x9f:
      big();
      font->print(0x1b, 0x113, "GO", 0xfd, frame());
      sample = 0x11;
      break;
    case 0xa9:
      noiseSample = sounds->playDigitalSample(0x21, 0, nullptr, 0, 0);
      sounds->update();
      doStatic();
      AG_shape_draw(frame(), staticShapes, 0, 0x140, 0xf0);
      return;
    default: return;
  }
  soundSystem->playDigitalSample(uint32_t(sample), 1, nullptr, 0, 0);
  soundSystem->update();
}

// The holder 8 below where it's asked for, under its title bar (w+4 by 8, 2 to the left), between its side bars and
// above its bottom bar, the resize corner 2 past its bottom right. Quirk (kept): the left bar's init isn't checked.
int32_t aEmptyTitleWindow::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  int32_t error = aHolderObject::init(atX, atY, w, h, name);
  if (error != 0) return error;
  auto* bar = new aTitleBar;
  titleBar = bar;
  if (bar == nullptr) Fatal(0, "Not enough memory to allocate titlebar");
  if ((error = bar->init(0, 0, w + 4, 8, name)) != 0) return error;
  addChild(bar);
  titleBar->setDepth(1);
  titleBar->showCloseButton(0);
  titleBar->moveTo(-2, -8, 0);
  titleBar->SetZoomCallbacks();
  aObject* left = new aObject;
  leftBar = left;
  if (left == nullptr) Fatal(0, "Not enough memory to allocate left bar");
  left->init(0, 0, 2, h, nullptr);
  left->setPaintRoutine(cameraLeftBarPaint);
  addChild(left);
  leftBar->moveTo(-2, 0, 0);
  aObject* bottom = new aObject;
  bottomBar = bottom;
  if (bottom == nullptr) Fatal(0, "Not enough memory to allocate bottom bar");
  if ((error = bottom->init(0, 0, w + 4, 2, nullptr)) != 0) return error;
  bottom->setPaintRoutine(cameraBottomBarPaint);
  addChild(bottom);
  bottomBar->moveTo(-2, h, 0);
  aObject* right = new aObject;
  rightBar = right;
  if (right == nullptr) Fatal(0, "Not enough memory to allocate right bar");
  if ((error = right->init(0, 0, 2, h, nullptr)) != 0) return error;
  right->setPaintRoutine(cameraRightBarPaint);
  addChild(right);
  rightBar->moveTo(w, 0, 0);
  aObject* corner = new aObject;
  resizeArea = corner;
  if (corner == nullptr) Fatal(0, "Not enough memory to allocate resize area");
  if ((error = corner->init(0, 0, 8, 8, nullptr)) != 0) return error;
  corner->setBackground(0x29);
  corner->draw();
  addChild(corner);
  aObject* r = resizeArea;
  r->moveTo(2 - r->width() + width(), 2 - r->height() + height(), 0);
  r->setEventRoutine(handleResizeButtonEvent);
  r->setDepth(1);
  moveTo(atX, atY + 8, 0);
  return 0;
}

// Its title bar, side bars, bottom bar and resize corner destroyed and deleted, then the holder's destroy.
void aEmptyTitleWindow::destroy() {
  aObject** parts[] = {reinterpret_cast<aObject**>(&titleBar), &leftBar, &rightBar, &bottomBar, &resizeArea};
  for (aObject** part : parts) {
    if (aObject* o = *part) {
      o->destroy();
      delete o;
      *part = nullptr;
    }
  }
  aHolderObject::destroy();
}

// Only a size the title bar takes (ResizeOK), on the grid when it snaps; the bars and the corner follow.
void aEmptyTitleWindow::resize(int32_t w, int32_t h) {
  if (w < 0 || h < 0) return;
  if (titleBar->ResizeOK(w) == 0) return;
  if (gridSnap != 0) {
    if (w % 0x28 > 0x13) w += 0x28;
    w -= w % 0x28;
    if (w == 0) w = 0x28;
    if (h % 0x28 > 0x13) h += 0x28;
    h -= h % 0x28;
  }
  aHolderObject::resize(w, h);
  titleBar->resize(w + 4, titleBar->height());
  leftBar->resize(leftBar->width(), h);
  rightBar->resize(rightBar->width(), h);
  rightBar->moveTo(w, 0, 0);
  bottomBar->resize(w + 4, bottomBar->height());
  bottomBar->moveTo(-2, h, 0);
  aObject* r = resizeArea;
  r->moveTo(2 - r->width() + width(), 2 - r->height() + height(), 0);
}

// With a camera in its first pane: 0xd (closed) turns the camera off and takes the window off the screen; 0x1a
// (zoom) toggles the camera between full size and zoomed out (only zoomed out while paused, in a network game, or
// with only45Pixel), the view drawn again; 0x1c drops the camera's target. Then aObject's handling, except on 0xd.
void aEmptyTitleWindow::handleEvent(aEvent* e) {
  if (aObject* pane = panes[0]) {
    if (e->type == 0xd) {
      if (pane->GetCamera() != nullptr) pane->GetCamera()->deactivate();
      events.screenWindow->removeChild(this);
      return;
    }
    if (e->type == 0x1a) {
      if (Camera* camera = pane->GetCamera()) {
        if (only45Pixel == 0 && events.gamePaused == 0 && events.gameAsked == 0 && events.MPlayer == nullptr)
          camera->cameraScale = camera->cameraScale != 100 ? 100 : 1;
        else
          camera->cameraScale = 1;
        camera->fieldB0 = 1;
        Terrain::forceRedraw = 1;
      }
    } else if (e->type == 0x1c) {
      if (Camera* camera = pane->GetCamera()) camera->changeTarget(static_cast<void*>(nullptr), 0);
    }
  }
  aObject::handleEvent(e);
}

void aEmptyTitleWindow::setTitle(const char* text) {
  if (titleBar != nullptr) titleBar->setTitle(text);
}

void aEmptyTitleWindow::setBackColor(int32_t color) {
  if (titleBar != nullptr) titleBar->setBackColor(color);
}

// Only what lands inside it, and only to its button.
void aMessageBox::handleEvent(aEvent* e) {
  if (pointInside(e->x, e->y) != 0) button->handleEvent(e);
}
