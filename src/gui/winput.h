#pragma once
// FIX (A): Windows' side of the game's input (docs/input.md). The game reads the keyboard and mouse through window
// messages (WM_KEYDOWN, WM_CHAR, the double clicks), GetAsyncKeyState, GetKeyState, GetCursorPos and
// GetMessagePos. Here they are kept as Windows keeps them: one message queue, each key's state, the cursor. The
// front end feeds it (keys by their Windows virtual-key code and scan code, the mouse in screen pixels), the headless
// tests too; the game reads it.
#include <cstdint>

#include "gui/display.h"

// The input messages, with Windows' numbers.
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

// The virtual-key codes the game names.
enum : uint8_t {
  VK_LBUTTON = 0x01,
  VK_RBUTTON = 0x02,
  VK_MBUTTON = 0x04,
  VK_BACK = 0x08,
  VK_TAB = 0x09,
  VK_RETURN = 0x0d,
  VK_SHIFT = 0x10,
  VK_CONTROL = 0x11,
  VK_MENU = 0x12,  // Alt
  VK_PAUSE = 0x13,
  VK_CAPITAL = 0x14,
  VK_ESCAPE = 0x1b,
  VK_SPACE = 0x20,
  VK_F10 = 0x79,
  VK_F12 = 0x7b,
  VK_NUMLOCK = 0x90,
  VK_SCROLL = 0x91,
};

// The mouse buttons, as the front end names them.
enum class MouseButton { left, right, middle };

namespace winput {

// Everything back to nothing pressed, no messages, the cursor at 0, 0.
void reset();

// The queue (PostMessage, PeekMessage). A message carries the cursor's place when it was posted (GetMessagePos).
void post(uint32_t message, uintptr_t wParam, intptr_t lParam);
bool peek(DisplayMessage* message);
bool waiting();

// A key went down (again, held: a repeat) or up. vk: its virtual-key code (VK_SHIFT, not the left or right one);
// scan: its scan code (set 1), extended for the keys the 101-key board added (the arrows, the right Ctrl and Alt).
// Queues WM_KEYDOWN/WM_KEYUP, or WM_SYSKEYDOWN/WM_SYSKEYUP with Alt held or for F10, as Windows does.
void key(uint8_t vk, uint8_t scan, bool extended, bool down);
// Text typed (UTF-8, from the keyboard's layout): a WM_CHAR for each character Windows' code page 1252 has. None
// while Ctrl or Alt is held (TranslateMessage's own characters, below).
void text(const char* utf8);
// TranslateMessage (FIX (A): the layout's text comes through text(); this adds the characters Windows makes from
// keys alone): Backspace 8, Tab 9, Enter 13, Escape 27, Ctrl with a letter 1 to 26 (WM_CHAR), Alt with a letter
// or digit (WM_SYSCHAR). Called on each message the loop takes, before the window gets it.
void translate(const DisplayMessage& message);

// The mouse: a button down (clicks 2 for the second of a double click: WM_*DBLCLK instead of WM_*DOWN, the window
// class has CS_DBLCLKS) or up; the cursor moved, in the game's screen pixels.
void mouseButton(MouseButton button, bool down, int32_t clicks);
void mouseMove(int32_t x, int32_t y);

// GetAsyncKeyState: the top bit while the key is down, the low bit when it went down since the last call for it
// (cleared by this call). Windows' own is the key now; this is the key as of the last message taken (FIX (A)).
int16_t asyncKeyState(int32_t vk);
// GetKeyState: the top bit while down, the low bit toggled by each press (Caps Lock's light).
int16_t keyState(int32_t vk);
// GetCursorPos (with the window's MapWindowPoints: the screen and the game's screen are one, FIX (A)).
void cursorPos(int32_t* x, int32_t* y);
// GetMessagePos: the cursor's place when the last message taken was posted.
void messagePos(int32_t* x, int32_t* y);
// SetCapture / ReleaseCapture: the mouse kept by the window while a button is held outside it.
void setCapture(bool on);
// SetCursorPos: the cursor put there (the window's own cursor moved too, through the display), no message.
void setCursorPos(int32_t x, int32_t y);
bool captured();
// ShowCursor: Windows' count (shown while 0 or more); returns the new count.
int32_t showCursor(bool show);
// GetCaretBlinkTime: a text cursor's half period in milliseconds, Windows' default (530).
inline uint32_t caretBlinkTime() { return 530; }

}  // namespace winput
