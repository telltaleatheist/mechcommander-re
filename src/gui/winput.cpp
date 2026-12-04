// FIX (A): Windows' side of the game's input (gui/winput.h, docs/input.md).
#include "gui/winput.h"

#include <deque>
#include <mutex>

namespace winput {

namespace {

struct Queued {
  DisplayMessage message;
  int32_t x, y;  // the cursor when it was posted
};

// The mouse thread (MouseTimer) reads the cursor while the main thread feeds it.
std::mutex lock;
std::deque<Queued> queue;
bool down[256] = {};
bool pressedSince[256] = {};
bool toggled[256] = {};
int32_t cursorX = 0, cursorY = 0;
int32_t lastX = 0, lastY = 0;
bool capture = false;
int32_t cursorCount = 0;

// A key's lParam: the repeat count 1, the scan code, extended, Alt held (context), the key's state before, up.
intptr_t keyParam(uint8_t scan, bool extended, bool wasDown, bool up) {
  uint32_t l = 1u | uint32_t(scan) << 16;
  if (extended) l |= 1u << 24;
  if (down[VK_MENU]) l |= 1u << 29;
  if (wasDown) l |= 1u << 30;
  if (up) l |= 1u << 31;
  return intptr_t(int32_t(l));
}

void postLocked(uint32_t message, uintptr_t wParam, intptr_t lParam) {
  queue.push_back(Queued{DisplayMessage{message, wParam, lParam}, cursorX, cursorY});
}

// Windows' code page 1252 for a Unicode character, 0 for one it doesn't have.
uint8_t cp1252(uint32_t c) {
  if (c < 0x80 || (c >= 0xa0 && c <= 0xff)) return uint8_t(c);
  static const uint16_t high[32] = {0x20ac, 0,      0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021,
                                    0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0,      0x017d, 0,
                                    0,      0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014,
                                    0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0,      0x017e, 0x0178};
  for (int i = 0; i < 32; ++i)
    if (high[i] != 0 && high[i] == c) return uint8_t(0x80 + i);
  return 0;
}

}  // namespace

void reset() {
  std::lock_guard<std::mutex> g(lock);
  queue.clear();
  for (int i = 0; i < 256; ++i) down[i] = pressedSince[i] = toggled[i] = false;
  cursorX = cursorY = lastX = lastY = 0;
  capture = false;
  cursorCount = 0;
}

void post(uint32_t message, uintptr_t wParam, intptr_t lParam) {
  std::lock_guard<std::mutex> g(lock);
  postLocked(message, wParam, lParam);
}

bool peek(DisplayMessage* message) {
  std::lock_guard<std::mutex> g(lock);
  if (queue.empty()) return false;
  *message = queue.front().message;
  lastX = queue.front().x;
  lastY = queue.front().y;
  queue.pop_front();
  return true;
}

bool waiting() {
  std::lock_guard<std::mutex> g(lock);
  return !queue.empty();
}

void key(uint8_t vk, uint8_t scan, bool extended, bool isDown) {
  std::lock_guard<std::mutex> g(lock);
  const bool wasDown = down[vk];
  if (isDown) {
    if (!wasDown) {
      pressedSince[vk] = true;
      toggled[vk] = !toggled[vk];
    }
    down[vk] = true;
  }
  // Alt itself, keys with Alt held (not with Ctrl too) and F10 are the system's keys.
  const bool system = vk == VK_F10 || vk == VK_MENU || (down[VK_MENU] && !down[VK_CONTROL]);
  const intptr_t l = keyParam(scan, extended, wasDown, !isDown);
  if (isDown)
    postLocked(system ? WM_SYSKEYDOWN : WM_KEYDOWN, vk, l);
  else
    postLocked(system ? WM_SYSKEYUP : WM_KEYUP, vk, l);
  if (!isDown) down[vk] = false;
}

void text(const char* utf8) {
  std::lock_guard<std::mutex> g(lock);
  if (down[VK_CONTROL] || down[VK_MENU]) return;
  const auto* s = reinterpret_cast<const uint8_t*>(utf8);
  while (*s) {
    uint32_t c = *s++;
    int more = 0;
    if (c >= 0xf0) {
      c &= 0x07;
      more = 3;
    } else if (c >= 0xe0) {
      c &= 0x0f;
      more = 2;
    } else if (c >= 0xc0) {
      c &= 0x1f;
      more = 1;
    }
    for (; more > 0 && (*s & 0xc0) == 0x80; --more) c = c << 6 | (*s++ & 0x3f);
    const uint8_t ch = cp1252(c);
    if (ch >= 0x20 && ch != 0x7f) postLocked(WM_CHAR, ch, 1);
  }
}

void translate(const DisplayMessage& m) {
  std::lock_guard<std::mutex> g(lock);
  const uint8_t vk = uint8_t(m.wParam);
  uint32_t message = 0;
  uint8_t ch = 0;
  if (m.message == WM_KEYDOWN) {
    message = WM_CHAR;
    if (vk == VK_BACK)
      ch = down[VK_CONTROL] ? 0x7f : 8;
    else if (vk == VK_TAB)
      ch = 9;
    else if (vk == VK_RETURN)
      ch = down[VK_CONTROL] ? 10 : 13;
    else if (vk == VK_ESCAPE)
      ch = 27;
    else if (down[VK_CONTROL] && vk >= 'A' && vk <= 'Z')
      ch = uint8_t(vk - 0x40);
  } else if (m.message == WM_SYSKEYDOWN && down[VK_MENU]) {
    message = WM_SYSCHAR;
    if (vk >= 'A' && vk <= 'Z')
      ch = (down[VK_SHIFT] != toggled[VK_CAPITAL]) ? vk : uint8_t(vk + 0x20);
    else if (vk >= '0' && vk <= '9')
      ch = vk;
  }
  // Posted ahead of what waits, as TranslateMessage's comes next.
  if (ch != 0) queue.push_front(Queued{DisplayMessage{message, ch, m.lParam}, lastX, lastY});
}

void mouseButton(MouseButton button, bool isDown, int32_t clicks) {
  std::lock_guard<std::mutex> g(lock);
  const uint8_t vk = button == MouseButton::left ? VK_LBUTTON : button == MouseButton::right ? VK_RBUTTON : VK_MBUTTON;
  const uint32_t base = button == MouseButton::left ? WM_LBUTTONDOWN
                        : button == MouseButton::right ? WM_RBUTTONDOWN
                                                       : WM_MBUTTONDOWN;
  if (isDown) {
    if (!down[vk]) pressedSince[vk] = true;
    down[vk] = true;
  } else {
    down[vk] = false;
  }
  // wParam: MK_LBUTTON 1, MK_RBUTTON 2, MK_SHIFT 4, MK_CONTROL 8, MK_MBUTTON 0x10.
  uintptr_t keys = (down[VK_LBUTTON] ? 1 : 0) | (down[VK_RBUTTON] ? 2 : 0) | (down[VK_SHIFT] ? 4 : 0) |
                   (down[VK_CONTROL] ? 8 : 0) | (down[VK_MBUTTON] ? 0x10 : 0);
  const uint32_t message = !isDown ? base + 1 : clicks >= 2 ? base + 2 : base;
  const intptr_t l = intptr_t(int32_t((uint32_t(cursorY) & 0xffff) << 16 | (uint32_t(cursorX) & 0xffff)));
  postLocked(message, keys, l);
}

void mouseMove(int32_t x, int32_t y) {
  std::lock_guard<std::mutex> g(lock);
  if (x == cursorX && y == cursorY) return;
  cursorX = x;
  cursorY = y;
  const uintptr_t keys = (down[VK_LBUTTON] ? 1 : 0) | (down[VK_RBUTTON] ? 2 : 0) | (down[VK_SHIFT] ? 4 : 0) |
                         (down[VK_CONTROL] ? 8 : 0) | (down[VK_MBUTTON] ? 0x10 : 0);
  // Windows keeps one WM_MOUSEMOVE waiting, at the latest place.
  for (auto& q : queue)
    if (q.message.message == WM_MOUSEMOVE) {
      q.message.wParam = keys;
      q.message.lParam = intptr_t(int32_t((uint32_t(y) & 0xffff) << 16 | (uint32_t(x) & 0xffff)));
      q.x = x;
      q.y = y;
      return;
    }
  postLocked(WM_MOUSEMOVE, keys, intptr_t(int32_t((uint32_t(y) & 0xffff) << 16 | (uint32_t(x) & 0xffff))));
}

int16_t asyncKeyState(int32_t vk) {
  std::lock_guard<std::mutex> g(lock);
  if (vk < 0 || vk > 255) return 0;
  const int16_t v = int16_t((down[vk] ? 0x8000 : 0) | (pressedSince[vk] ? 1 : 0));
  pressedSince[vk] = false;
  return v;
}

int16_t keyState(int32_t vk) {
  std::lock_guard<std::mutex> g(lock);
  if (vk < 0 || vk > 255) return 0;
  return int16_t((down[vk] ? 0xff80 : 0) | (toggled[vk] ? 1 : 0));
}

void cursorPos(int32_t* x, int32_t* y) {
  std::lock_guard<std::mutex> g(lock);
  *x = cursorX;
  *y = cursorY;
}

void messagePos(int32_t* x, int32_t* y) {
  std::lock_guard<std::mutex> g(lock);
  *x = lastX;
  *y = lastY;
}

void setCapture(bool on) {
  std::lock_guard<std::mutex> g(lock);
  capture = on;
}

void setCursorPos(int32_t x, int32_t y) {
  {
    std::lock_guard<std::mutex> g(lock);
    cursorX = x;
    cursorY = y;
  }
  if (::display.warpCursor) ::display.warpCursor(x, y);
}

bool captured() {
  std::lock_guard<std::mutex> g(lock);
  return capture;
}

int32_t showCursor(bool show) {
  std::lock_guard<std::mutex> g(lock);
  cursorCount += show ? 1 : -1;
  return cursorCount;
}

}  // namespace winput
