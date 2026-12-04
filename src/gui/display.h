#pragma once
// FIX (A): what Windows and DirectDraw did for the shell (the window, its messages, the 8-bit screen and its colors,
// the clock), done by the front end (docs/shell.md). The SDL front end fills it; without one, the defaults run
// headless: no window, no messages, the steady clock.
#include <cstdint>

// The window messages the shell handles, with Windows' numbers (the ported WndProc switches on them).
enum : uint32_t {
  WM_DESTROY = 0x0002,
  WM_MOVE = 0x0003,
  WM_SIZE = 0x0005,
  WM_PAINT = 0x000f,
  WM_CLOSE = 0x0010,
  WM_QUIT = 0x0012,
  WM_ERASEBKGND = 0x0014,
  WM_ACTIVATEAPP = 0x001c,
  WM_KEYDOWN = 0x0100,
  WM_SYSKEYDOWN = 0x0104,
  WM_SYSCHAR = 0x0106,
  WM_SYSCOMMAND = 0x0112,
  WM_QUERYNEWPALETTE = 0x030f,
  WM_PALETTECHANGED = 0x0311,
};
enum : uint32_t { SC_MINIMIZE = 0xf020, SC_MAXIMIZE = 0xf030, SC_KEYMENU = 0xf100 };

struct DisplayMessage {
  uint32_t message = 0;
  uintptr_t wParam = 0;
  intptr_t lParam = 0;
};

struct Display {
  // CreateWindowEx and DirectDraw's setup: a window showing a w by h screen, or the whole display. False: none.
  bool (*open)(const char* title, int32_t width, int32_t height, bool fullScreen);
  // Switches between a window and the whole display (InitWindowMode, InitFullScreen).
  void (*setFullScreen)(bool fullScreen);
  // shutdownDirectDraw and DestroyWindow.
  void (*close)();
  // BitBlt or Flip: the 8-bit screen (width by height bytes, the top row first) through its 256 colors, each blue,
  // green, red and an unused byte (the DIB section's color table).
  void (*present)(const uint8_t* pixels, int32_t width, int32_t height, const uint8_t* colors);
  // PeekMessage (PM_REMOVE): the next message, false when none waits. WM_QUIT comes after PostQuitMessage. The
  // messages wait in winput's queue (gui/winput.h), which the front end fills.
  bool (*peekMessage)(DisplayMessage* message);
  // WaitMessage: until a message comes.
  void (*waitMessage)();
  // PostQuitMessage.
  void (*postQuit)();
  // DefWindowProc: what Windows does with a message the game passes on (WM_CLOSE destroys the window).
  intptr_t (*defWindowProc)(uint32_t message, uintptr_t wParam, intptr_t lParam);
  // QueryPerformanceCounter and QueryPerformanceFrequency.
  uint64_t (*counter)();
  uint64_t (*frequency)();
  // Sleep.
  void (*sleep)(uint32_t milliseconds);
  // MessageBeep.
  void (*beep)();
  // ShowCursor: the system's cursor over the window shown or hidden (the game draws its own).
  void (*setCursorVisible)(bool visible);
  // SetCapture / ReleaseCapture: the mouse kept by the window while the game holds it.
  void (*captureMouse)(bool on);
  // FIX (A): a change MouseTimer made on the primary surface (shell.primaryPointer) from its own thread, which
  // DirectDraw showed at once: shown from the main thread at its next chance.
  void (*showPrimaryLater)();
  // GetTickCount: milliseconds, wrapping at 2^32 (the timers', and clock()'s through crt_clock).
  uint32_t (*tickCount)();
  // SetCursorPos: the system's cursor put on a pixel of the game's screen (ClientToScreen first: the screen and
  // the window are one here).
  void (*warpCursor)(int32_t x, int32_t y);
};
extern Display display;

// The defaults (headless): what `display` holds until a front end sets it.
Display headlessDisplay();
