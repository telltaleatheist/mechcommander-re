// The frame on screen (the original's G:\mcx\gui\updisp.cpp): docs/shell.md.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

#include "Engine/Writegif.h"
#include "Vfx/sprites.h"
#include "Vfx/vfx3d.h"
#include "crt/ftol.h"
#include "crt/rand.h"
#include "Lib/Heap.h"
#include "gui/asystem.h"
#include "gui/awindow.h"

#include "gui/afont.h"
#include "gui/aobject.h"
#include "gui/aport.h"
#include "GameOS/soundrenderer.h"
#include "gui/events.h"
#include "gui/mouse.h"
#include "gui/winput.h"

uint8_t* connectShape = nullptr;  // 0x0080943c the network game's "connecting" picture (MC1 multiplayer)
MouseState mouse;
uint8_t MouseBuffer[MOUSE_BUFFER_SIZE];
void (*serviceSoundChannels)() = serviceStreams;

namespace {
WINDOW screenWindowBits{};  // the screen's WINDOW and PANE before screenPort is made (screenFrame) over OffScreenPointer
PANE screenPane{};
WINDOW tempWINDOW{};        // LockScreen's view of the surface
PANE tempPANE{};
}  // namespace

std::recursive_mutex& mouseCritSec() {
  static std::recursive_mutex m;
  return m;
}

std::recursive_mutex& soundCritSec() {
  static std::recursive_mutex m;
  return m;
}

namespace {
// The cursor drawn into the frame, as UpdateDisplay and blankScreen each do: GetCursorPos (in a window through
// MapWindowPoints: FIX (A), one coordinate space, gui/winput.h) kept below the screen's right and bottom edges, what
// it covers saved, then its shape drawn (frame 0).
void cursorIntoFrame(PANE* frame) {
  int32_t x, y;
  winput::cursorPos(&x, &y);
  mouse.AG_mouseX = x;
  mouse.AG_mouseY = y;
  if (shell.gWidth <= x) mouse.AG_mouseX = shell.gWidth - 1;
  if (shell.gHeight <= y) mouse.AG_mouseY = shell.gHeight - 1;
  if (application->cursor != -1) {
    SaveMouseBackBuffer();
    AG_shape_draw(frame, mouse.cursorShapes[application->cursor], 0, mouse.AG_mouseX, mouse.AG_mouseY);
  }
}

// On screen: in a window BitBlt of the DIB section; full screen the frame copied into the back surface and flipped
// (FIX (A): copied onto the primary surface, which the display shows).
void showFrame() {
  if (shell.gFullScreen != 0 && shell.primaryPointer) {
    std::memcpy(shell.primaryPointer, shell.offScreenPointer, size_t(shell.gWidth) * size_t(shell.gHeight));
    display.present(shell.primaryPointer, shell.gWidth, shell.gHeight, shell.dibColors);
  } else {
    display.present(shell.offScreenPointer, shell.gWidth, shell.gHeight, shell.dibColors);
  }
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00644b80 ?RollDice@@YAHJ@Z (RollDice)
// True `percent` times in a hundred: rand() scaled to 0..99 (rand's 15 bits times 100, shifted).
int32_t RollDice(int32_t percent) { return (crt_rand() * 100 >> 15) < percent; }

PANE* screenFrame() {
  if (screenPort && screenPort->frame()) return screenPort->frame();
  screenWindowBits.buffer = shell.offScreenPointer;
  screenWindowBits.x_max = shell.gWidth - 1;
  screenWindowBits.y_max = shell.gHeight - 1;
  screenPane = PANE{&screenWindowBits, 0, 0, shell.gWidth - 1, shell.gHeight - 1};
  return &screenPane;
}

// MCX.EXE 2.99.7.2601 @ 0x0061e2e0 ?UpdateDisplay@@YAJHHJHJ@Z (UpdateDisplay)
// One frame: the game's screens drawn into the screen buffer, then the extras (a screenshot, static, the network
// "connecting" bar, the frame-rate graph), the cursor, and the buffer on screen. A palette held by activatePalette
// goes up after it, the old one faded down first.
int32_t UpdateDisplay(int32_t screenShot, int32_t noise, int32_t noiseOdds, int32_t connecting, int32_t connectTime) {
  int32_t row = 0;
  // +0xaf0's movie (never set in this exe) draws its frame and, once over, ends; nothing more.
  if (application->smackerMovie) {
    application->smackerMovie->display();
    if (shell.movieOver == 0) return 0;
    endMovie(application->smackerMovie);
    return 0;
  }
  if (shell.inMouseCritSec != 0) return 0;
  if (shell.paletteRgb) application->fadeDownCurrentPalette();
  mouseCritSec().lock();
  shell.inMouseCritSec = 1;
  if (!application->smackerWindow) {
    // With the logistics screen up (globalLogPtr 0x00808634, step 5) screenWindow's pane is wiped first, when it
    // has pixels.
    if (gameHooks.logisticsUp && gameHooks.logisticsUp() && events.screenWindow->frame()->window->buffer)
      VFX_pane_wipe(events.screenWindow->frame(), 0);
    for (int32_t i = 0; i < events.screenWindow->numberOfChildren(); ++i) events.screenWindow->child(i)->display();
  } else {
    // The movie the screen shows alone, alone (full screen with back buffers, the back surface first blitted from
    // the primary: FIX (A), one buffer).
    aLockScreen();
    application->smackerWindow->display();
    aUnlockScreen();
  }
  mouse.AG_MouseBuffer = 0;
  aLockScreen();
  PANE* frame = screenFrame();
  if (screenShot != 0) {
    ++shell.shotNum;
    std::snprintf(shell.gifName, sizeof shell.gifName, "scrn%04d.tga", shell.shotNum);
    writeTGA8Bit(shell.gifName, frame->window->buffer, uint32_t(application->width()),
                 uint32_t(application->height()));
  }
  if (noise != 0 && noiseOdds != 0 && application->height() > 0) {
    do {
      if (RollDice(noiseOdds) != 0) {
        uint8_t* p = frame->window->buffer + (frame->window->x_max + 1) * row;
        if ((application->width() & ~1) > 0) {
          int32_t pair = 0;
          do {
            const int r = crt_rand();
            p[0] = uint8_t(r) & 0x1f;
            p[1] = uint8_t(r >> 5) & 0x1f;
            p += 2;
            ++pair;
          } while (pair < application->width() >> 1);
        }
      }
      ++row;
    } while (row < application->height());
  }
  if (connectShape && connecting != 0) {
    const int32_t cy = application->height() >> 1;
    const int32_t cx = application->width() >> 1;
    AG_shape_draw(frame, connectShape, 0, cx, cy);
    // The bar's length: connectTime hundredths of 188 pixels.
    const int32_t left = cx - 0x5f;
    const int32_t right = crt_ftol(double(connectTime) * 0.01 * 188.0 + double(left));
    SCRNVERTEX v[4] = {};
    v[0] = SCRNVERTEX{uint32_t(left), uint32_t(cy + 3), 0xe40000, 0, 0, 0};
    v[1] = SCRNVERTEX{uint32_t(right), uint32_t(cy + 3), 0xe40000, 0, 0, 0};
    v[2] = SCRNVERTEX{uint32_t(right), uint32_t(cy + 10), 0xe40000, 0, 0, 0};
    v[3] = SCRNVERTEX{uint32_t(left), uint32_t(cy + 10), 0xe40000, 0, 0, 0};
    VFX_flat_polygon(frame, 4, v);
  }
  shell.frameRateArray[shell.frPointer] = shell.frameRate > 60.0f ? 60.0f : shell.frameRate;
  shell.frPointer = (shell.frPointer + 1) & 0x1ff;
  if (shell.andyFramerate != 0) {
    // "60+ f/s" and "0   f/s" in whiteFont on screenWindow's pane, then two white lines 512 long, the ticks every 15
    // rows and the last 512 frame rates, oldest first.
    static uint8_t top[] = "60+ f/s", bottom[] = "0   f/s";
    aFont::writeString(guiFonts.whiteFont, events.screenWindow->frame(), 0x20, 7, top, -1);
    aFont::writeString(guiFonts.whiteFont, events.screenWindow->frame(), 0x20, 0xbb, bottom, -1);
    std::fill_n(frame->window->buffer + frame->window->x_max * 9 + 0x49, 0x200, uint8_t(0xff));
    std::fill_n(frame->window->buffer + frame->window->x_max * 0xbf + 0xff, 0x200, uint8_t(0xff));
    for (int32_t y = 0xaf; y > 10; y -= 0xf) AG_pixel_write(frame, 0x240, y, 0xff);
    uint32_t at = shell.frPointer;
    for (int32_t x = 0; x < 0x200; ++x) {
      AG_pixel_write(frame, x + 0x40, 0xbe - crt_ftol(double(shell.frameRateArray[at]) * 3.0), 0xf9);
      at = (at + 1) & 0x1ff;
    }
  }
  if (shell.keepScreenBlack != 0) VFX_pane_wipe(frame, 0);
  aUnlockScreen();
  if (application->smackerMovie) {
    if (shell.movieOver != 0) endMovie(application->smackerMovie);
    mouseCritSec().unlock();
    shell.inMouseCritSec = 0;
    return 0;
  }
  if (application->smackerWindow) {
    // The movie: its colors when it brings new ones, and the frame shown without the cursor (BitBlt in a window,
    // the flip full screen, the surfaces restored when lost: FIX (A), the display layer's); over, it ends.
    if (shell.movieOver == 0) {
      application->smackerWindow->checkSmackerPalette();
      showFrame();
    } else {
      endMovie(application->smackerWindow);
    }
    mouseCritSec().unlock();
    shell.inMouseCritSec = 0;
    return 0;
  }
  cursorIntoFrame(screenFrame());
  // On screen: BitBlt of the DIB section in a window; full screen, a copy into the locked back surface (8 bytes at a
  // time with MMX) and a flip, the surfaces restored and the mode set again when lost. FIX (A): the display layer.
  showFrame();
  application->flipToGDI();
  if (shell.paletteRgb) {
    display.sleep(0x11);
    if (shell.gBitDepth != 0x10)
      application->tweakDDPalette(shell.globalFirst, shell.globalEntries, shell.paletteRgb, 1);
    shell.globalFirst = 0;
    shell.globalEntries = 0;
    guiHeap->free(shell.paletteRgb);
    shell.paletteRgb = nullptr;
  }
  mouseCritSec().unlock();
  shell.inMouseCritSec = 0;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0061e080 ?blankScreen@@YAXXZ (blankScreen)
// The screen wiped to color 0 and shown at once (with the cursor), as a movie ends.
void blankScreen() {
  aLockScreen();
  VFX_pane_wipe(screenFrame(), 0);
  aUnlockScreen();
  cursorIntoFrame(screenFrame());
  showFrame();
}

// MCX.EXE 2.99.7.2601 @ 0x0061f2f0 ?LockScreen@@YAHXZ (LockScreen)
// For the mouse thread (MouseTimer, DrawMouse, EraseMouse): the primary surface locked, tempWINDOW and tempPANE over
// it. 1 when locked (or already). FIX (A): the primary surface is a buffer (none in a window: 0, as a failed lock).
int32_t LockScreen() {
  if (shell.agLocked != 0) return 1;
  tempWINDOW.buffer = shell.primaryPointer;
  tempPANE.window = &tempWINDOW;
  tempWINDOW.x_max = shell.gWidth - 1;  // the surface's pitch less 1
  tempWINDOW.y_max = shell.gHeight - 1;
  tempPANE.x0 = 0;
  tempPANE.y0 = 0;
  tempPANE.x1 = shell.gWidth - 1;
  tempPANE.y1 = shell.gHeight - 1;
  if (shell.primaryPointer) {
    shell.agLocked = 1;
    return 1;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0061f3f0 ?UnLockScreen@@YAXXZ (UnLockScreen)
// The surface unlocked: what was drawn on it shows (FIX (A): the display shows it from the main thread).
void UnLockScreen() {
  if (application && application->primarySurface && shell.gFullScreen != 0 && shell.gBackbuffers != 0 &&
      shell.agLocked != 0 && display.showPrimaryLater)
    display.showPrimaryLater();
  shell.agLocked = 0;
}

namespace {

// The box under the cursor's shape, placed at the cursor and cut to the screen's left and top edges.
void cursorBox() {
  const uint32_t size = VFX_shape_resolution(mouse.cursorShapes[application->cursor], 0);
  mouse.AG_oldMouseW = int32_t(size) >> 16;
  mouse.AG_oldMouseH = int32_t(size & 0xffff);
  const uint32_t min = VFX_shape_minxy(mouse.cursorShapes[application->cursor], 0);
  mouse.AG_oldMouse = application->cursor;
  mouse.AG_oldMouseXh = mouse.AG_mouseX;
  mouse.AG_oldMouseX = (int32_t(min) >> 16) + mouse.AG_mouseX;
  mouse.AG_oldMouseY = int32_t(int16_t(min)) + mouse.AG_mouseY;
  mouse.AG_oldMouseYh = mouse.AG_mouseY;
  if (mouse.AG_oldMouseX < 0) {
    mouse.AG_oldMouseW += mouse.AG_oldMouseX;
    mouse.AG_oldMouseX = 0;
  }
  if (mouse.AG_oldMouseY < 0) {
    mouse.AG_oldMouseH += mouse.AG_oldMouseY;
    mouse.AG_oldMouseY = 0;
  }
}

// MouseBuffer's rows copied from or to a surface, as the original's loops (4 bytes then the rest). FIX (A): a box of
// no width or height, or more than MouseBuffer holds, copies nothing (the original's loops would run on with a
// negative size; a cursor's box never comes near 64 KB).
bool boxFits() {
  return mouse.AG_oldMouseW > 0 && mouse.AG_oldMouseH > 0 &&
         int64_t(mouse.AG_oldMouseW) * mouse.AG_oldMouseH <= MOUSE_BUFFER_SIZE;
}

void boxToBuffer(const uint8_t* surface, int32_t pitch) {
  if (!boxFits()) return;
  const uint8_t* src = surface + mouse.AG_oldMouseX + pitch * mouse.AG_oldMouseY;
  uint8_t* dst = MouseBuffer;
  for (int32_t row = 0; row < mouse.AG_oldMouseH; ++row) {
    std::memcpy(dst, src, size_t(mouse.AG_oldMouseW));
    dst += mouse.AG_oldMouseW;
    src += pitch;
  }
}

void bufferToBox(uint8_t* surface, int32_t pitch) {
  if (!boxFits()) return;
  uint8_t* dst = surface + mouse.AG_oldMouseX + pitch * mouse.AG_oldMouseY;
  const uint8_t* src = MouseBuffer;
  for (int32_t row = 0; row < mouse.AG_oldMouseH; ++row) {
    std::memcpy(dst, src, size_t(mouse.AG_oldMouseW));
    src += mouse.AG_oldMouseW;
    dst += pitch;
  }
}

// timeSetEvent's periodic timer (FIX (A)): a thread of our own, ticking every 1000 / MOUSE_REFRESH_RATE ms.
std::thread timerThread;
std::atomic<bool> timerRunning{false};
bool timerMade = false;  // HTimer (0x007abaa8)

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0061df00 ?SaveMouseBackBuffer@@YAXXZ (SaveMouseBackBuffer)
// What the cursor is about to cover in the frame, saved (and its box cut to the screen).
void SaveMouseBackBuffer() {
  mouse.AG_MouseBuffer = 1;
  cursorBox();
  if (shell.gWidth < mouse.AG_oldMouseX + mouse.AG_oldMouseW) mouse.AG_oldMouseW = shell.gWidth - mouse.AG_oldMouseX;
  if (shell.gHeight < mouse.AG_oldMouseY + mouse.AG_oldMouseH)
    mouse.AG_oldMouseH = shell.gHeight - mouse.AG_oldMouseY;
  const int32_t rows = mouse.AG_oldMouseH;
  if (mouse.AG_oldMouseW < 0) mouse.AG_oldMouseW = 0;
  if (mouse.AG_oldMouseH < 0) mouse.AG_oldMouseH = 0;
  if (rows > 0) boxToBuffer(shell.offScreenPointer, shell.gWidth);
}

// MCX.EXE 2.99.7.2601 @ 0x0061eff0 ?EraseMouse@@YAXXZ (EraseMouse)
// The primary surface under the cursor put back.
void EraseMouse() {
  if (LockScreen() == 0) return;
  if (mouse.AG_oldMouseH != 0) bufferToBox(tempWINDOW.buffer, tempWINDOW.x_max + 1);
  mouse.AG_MouseBuffer = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0061f080 ?EraseMouseInBuffer@@YAXXZ (EraseMouseInBuffer)
// The frame under the cursor put back. Never called by the game (preserved); the debug start uses it.
void EraseMouseInBuffer() {
  if (mouse.AG_MouseBuffer == 0) return;
  if (mouse.AG_oldMouseH != 0) bufferToBox(shell.offScreenPointer, shell.gWidth);
  mouse.AG_MouseBuffer = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0061f100 ?DrawMouse@@YAXXZ (DrawMouse)
// The cursor on the primary surface: what it covers saved, then its shape (shape 0x12 animates, a frame a tick).
void DrawMouse() {
  if (LockScreen() == 0) return;
  if (application->cursor < 0 || application->cursor > 0x7f) return;
  cursorBox();
  // Cut to the pane's right and bottom (no floor at 0 here, unlike SaveMouseBackBuffer).
  if (tempPANE.x1 + 1 < mouse.AG_oldMouseX + mouse.AG_oldMouseW)
    mouse.AG_oldMouseW = tempPANE.x1 - mouse.AG_oldMouseX + 1;
  if (tempPANE.y1 + 1 < mouse.AG_oldMouseY + mouse.AG_oldMouseH)
    mouse.AG_oldMouseH = tempPANE.y1 - mouse.AG_oldMouseY + 1;
  if (mouse.AG_oldMouseH != 0) boxToBuffer(tempWINDOW.buffer, tempWINDOW.x_max + 1);
  if (application->cursor == 0x12) {
    ++mouse.AG_mouseFrame;
    if (mouse.AG_mouseFrame >= VFX_shape_count(mouse.cursorShapes[0x12])) mouse.AG_mouseFrame = 0;
  } else {
    mouse.AG_mouseFrame = 0;
  }
  VFX_shape_draw(&tempPANE, mouse.cursorShapes[application->cursor], mouse.AG_mouseFrame, mouse.AG_mouseX,
                 mouse.AG_mouseY);
  mouse.AG_MouseBuffer = 1;
}

// MCX.EXE 2.99.7.2601 @ 0x0061ee80 ?MouseTimer@@YGXIIKKK@Z (MouseTimer)
// One tick (on the timer's thread): full screen, the cursor redrawn on the primary surface when it moved or changed
// (or erased when hidden); unless a movie plays on the whole screen. Every 11th tick the sound's streams refilled.
void MouseTimer() {
  mouse.inTimerThread = 1;
  mouseCritSec().lock();
  bool unlock = true;
  if (!application->smackerMovie) {
    if (shell.gFullScreen == 0 || shell.gBackbuffers == 0 || shell.gBitDepth != 8) {
      unlock = false;
    } else if (application->cursor == -1) {
      if (mouse.AG_MouseBuffer != 0) EraseMouse();
    } else {
      int32_t x, y;
      winput::cursorPos(&x, &y);  // GetCursorPos: full screen, the screen's pixels
      mouse.AG_mouseX = x;
      mouse.AG_mouseY = y;
      bool draw = true;
      if (mouse.AG_MouseBuffer != 0) {
        if (application->cursor == mouse.AG_oldMouse && x == mouse.AG_oldMouseXh && y == mouse.AG_oldMouseYh)
          draw = false;
        else
          EraseMouse();
      }
      if (draw) DrawMouse();
    }
  }
  if (unlock) UnLockScreen();
  ++mouse.MouseTicks;
  mouseCritSec().unlock();
  ++mouse.gSoundTimer;
  if (MOUSE_REFRESH_RATE / 2 < mouse.gSoundTimer) {
    mouse.gSoundTimer = 0;
    std::lock_guard<std::recursive_mutex> g(soundCritSec());
    if (serviceSoundChannels) serviceSoundChannels();
  }
  mouse.inTimerThread = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0061ed30 ?MouseTimerInit@@YAXXZ (MouseTimerInit)
// The sound's channel table cleared, the timer started (FIX (A): timeGetDevCaps and timeBeginPeriod go; a thread
// of our own), the frame-rate record cleared.
void MouseTimerInit() {
  g_SRData = SRData{};
  shell.inMouseCritSec = 0;
  timerRunning = true;
  timerThread = std::thread([] {
    auto next = std::chrono::steady_clock::now();
    while (timerRunning) {
      next += std::chrono::milliseconds(1000 / MOUSE_REFRESH_RATE);
      std::this_thread::sleep_until(next);
      if (!timerRunning) break;
      MouseTimer();
    }
  });
  timerMade = true;
  for (float& f : shell.frameRateArray) f = 0.0f;
  mouse.mouseThreadStarted = 1;
}

// MCX.EXE 2.99.7.2601 @ 0x0061edd0 ?MouseTimerKill@@YAXXZ (MouseTimerKill)
// The timer stopped once its tick is over (timeKillEvent: the thread joined).
void MouseTimerKill() {
  mouse.mouseThreadStarted = 0;
  if (!timerMade) return;
  if (shell.inMouseCritSec != 0) {
    mouseCritSec().unlock();
    shell.inMouseCritSec = 0;
  }
  while (mouse.inTimerThread != 0) std::this_thread::yield();
  timerRunning = false;
  if (timerThread.joinable()) timerThread.join();
  while (mouse.inTimerThread != 0) std::this_thread::yield();
  timerMade = false;
}
