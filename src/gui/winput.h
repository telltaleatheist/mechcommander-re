#pragma once
// FIX (A): docs/fixes.md (winput).
#include <cstdint>

#include "gui/display.h"

enum : uint32_t {
  WM_KEYUP = 0x0101,
  WM_CHAR = 0x0102,
  WM_SYSKEYUP = 0x0105,
  WM_TIMER = 0x0113,
  WM_MOUSEMOVE = 0x0200,
  WM_LBUTTONDOWN = 0x0201,
  WM_LBUTTONUP = 0x0202,
  WM_LBUTTONDBLCLK = 0x0203,
  WM_RBUTTONDOWN = 0x0204,
  WM_RBUTTONUP = 0x0205,
  WM_RBUTTONDBLCLK = 0x0206,
  WM_MBUTTONDOWN = 0x0207,
  WM_MBUTTONUP = 0x0208,
  WM_MBUTTONDBLCLK = 0x0209,
};

enum : uint8_t {
  VK_LBUTTON = 0x01,
  VK_RBUTTON = 0x02,
  VK_MBUTTON = 0x04,
  VK_BACK = 0x08,
  VK_TAB = 0x09,
  VK_RETURN = 0x0d,
  VK_SHIFT = 0x10,
  VK_CONTROL = 0x11,
  VK_MENU = 0x12,
  VK_PAUSE = 0x13,
  VK_CAPITAL = 0x14,
  VK_ESCAPE = 0x1b,
  VK_SPACE = 0x20,
  VK_F10 = 0x79,
  VK_F12 = 0x7b,
  VK_NUMLOCK = 0x90,
  VK_SCROLL = 0x91,
};

enum class MouseButton { left, right, middle };

namespace winput {

void reset();

void post(uint32_t message, uintptr_t wParam, intptr_t lParam);
bool peek(DisplayMessage* message);
bool waiting();

void key(uint8_t vk, uint8_t scan, bool extended, bool down);
void text(const char* utf8);
// FIX (A): docs/fixes.md (translate).
void translate(const DisplayMessage& message);

void mouseButton(MouseButton button, bool down, int32_t clicks);
void mouseMove(int32_t x, int32_t y);

// FIX (A): docs/fixes.md (asyncKeyState).
int16_t asyncKeyState(int32_t vk);
int16_t keyState(int32_t vk);
// FIX (A): docs/fixes.md (cursorPos).
void cursorPos(int32_t* x, int32_t* y);
void messagePos(int32_t* x, int32_t* y);
void setCapture(bool on);
void setCursorPos(int32_t x, int32_t y);
bool captured();
int32_t showCursor(bool show);
inline uint32_t caretBlinkTime() { return 530; }

}  // namespace winput
