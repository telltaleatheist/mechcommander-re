// aSmackerWindow (G:\mcx\gui\Awindow.cpp): a Smacker movie on the screen. docs/movies.md.
#include "gui/awindow.h"

#include <cstring>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Smacker/smacker.h"
#include "Vfx/vfx.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/events.h"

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
    auto* pane = static_cast<PANE*>(guiHeap->malloc(sizeof(PANE)));
    moviePane = pane;
    if (!pane) return -0x2b2c0000;
    *pane = *frame();
    auto* window = static_cast<WINDOW*>(guiHeap->malloc(sizeof(WINDOW)));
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
      guiHeap->free(pane->window);
    }
    guiHeap->free(pane);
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
