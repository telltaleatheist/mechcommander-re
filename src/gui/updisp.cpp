// The frame on screen (the original's G:\mcx\gui\updisp.cpp): docs/shell.md.
#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "Engine/Writegif.h"
#include "Vfx/sprites.h"
#include "Vfx/vfx3d.h"
#include "crt/ftol.h"
#include "crt/rand.h"
#include "gui/asystem.h"
#include "Lib/Heap.h"

uint8_t* connectShape = nullptr;  // 0x0080943c the network game's "connecting" picture (MC1 multiplayer)

namespace {
WINDOW screenWindowBits{};  // the screen's WINDOW and PANE (aPort's, MC1-40) over OffScreenPointer
PANE screenPane{};
WINDOW tempWINDOW{};        // LockScreen's view of the surface
PANE tempPANE{};
}  // namespace

std::recursive_mutex& mouseCritSec() {
  static std::recursive_mutex m;
  return m;
}

// MCX.EXE 2.99.7.2601 @ 0x00644b80 ?RollDice@@YAHJ@Z (RollDice)
// True `percent` times in a hundred: rand() scaled to 0..99 (rand's 15 bits times 100, shifted).
int32_t RollDice(int32_t percent) { return (crt_rand() * 100 >> 15) < percent; }

PANE* screenFrame() {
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
  // A movie on the whole screen draws its frame (vtable 200) and, once over, ends: MC1-17.
  if (shell.paletteRgb) application->fadeDownCurrentPalette();
  mouseCritSec().lock();
  shell.inMouseCritSec = 1;
  if (!application->smackerWindow) {
    // With the logistics screen up (globalLogPtr, step 5) screenWindow's pane is wiped first; then each of
    // screenWindow's children draws (vtable 200): MC1-40. Until then the game's hook draws.
    if (gameHooks.drawScreen) gameHooks.drawScreen();
  }
  // AG_MouseBuffer = 0: the cursor's, MC1-39.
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
    // "60 f/s" at (32, 7) and "0 f/s" at (32, 187) in whiteFont: aFont, MC1-40. Then two white lines 512 long, the
    // ticks every 15 rows and the last 512 frame rates, oldest first.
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
  // A movie on the whole screen ends once over; a movie in a window draws its frame (vtable +0x128) and is shown, or
  // ends: MC1-17.
  // The cursor: GetCursorPos into AG_mouseX/Y (within the screen), SaveMouseBackBuffer and cursorShapes[cursor]
  // drawn over the frame: MC1-39.
  // On screen: BitBlt of the DIB section in a window; full screen, a copy into the locked back surface (8 bytes at a
  // time with MMX) and a flip, the surfaces restored and the mode set again when lost. FIX (A): the display layer.
  display.present(shell.offScreenPointer, shell.gWidth, shell.gHeight, shell.dibColors);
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
  // The cursor (MC1-39), as in UpdateDisplay.
  display.present(shell.offScreenPointer, shell.gWidth, shell.gHeight, shell.dibColors);
}

// MCX.EXE 2.99.7.2601 @ 0x0061f2f0 ?LockScreen@@YAHXZ (LockScreen)
// For the mouse thread (MouseTimer, DrawMouse, EraseMouse: MC1-39). The primary surface locked, tempWINDOW and tempPANE over it. FIX (A): over the screen
// buffer.
int32_t LockScreen() {
  tempWINDOW.buffer = shell.offScreenPointer;
  tempPANE.window = &tempWINDOW;
  tempWINDOW.x_max = shell.gWidth - 1;
  tempWINDOW.y_max = shell.gHeight - 1;
  tempPANE.x0 = 0;
  tempPANE.y0 = 0;
  tempPANE.x1 = shell.gWidth - 1;
  tempPANE.y1 = shell.gHeight - 1;
  shell.agLocked = 1;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0061f3f0 ?UnLockScreen@@YAXXZ (UnLockScreen)
void UnLockScreen() { shell.agLocked = 0; }
