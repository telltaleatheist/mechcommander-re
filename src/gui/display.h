#pragma once
// FIX (A): docs/fixes.md (display).
#include <cstdint>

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
  bool (*open)(const char* title, int32_t width, int32_t height, bool fullScreen);
  void (*setFullScreen)(bool fullScreen);
  void (*close)();
  void (*present)(const uint8_t* pixels, int32_t width, int32_t height, const uint8_t* colors);
  bool (*peekMessage)(DisplayMessage* message);
  void (*waitMessage)();
  void (*postQuit)();
  intptr_t (*defWindowProc)(uint32_t message, uintptr_t wParam, intptr_t lParam);
  uint64_t (*counter)();
  uint64_t (*frequency)();
  void (*sleep)(uint32_t milliseconds);
  void (*beep)();
  void (*setCursorVisible)(bool visible);
  void (*captureMouse)(bool on);
  // FIX (A): docs/fixes.md (Display).
  void (*showPrimaryLater)();
  uint32_t (*tickCount)();
  void (*warpCursor)(int32_t x, int32_t y);
  void (*setTitle)(const char* title);
};
extern Display display;

Display headlessDisplay();
