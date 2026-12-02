// The game's input and cursor as Windows' side and the timer give them (docs/input.md): winput's messages and key
// state, MouseTimer drawing the cursor on the full-screen primary surface, its thread, and the cursor's guards
// (FIX (A); each buffer is its own allocation of exactly its size, so under the address sanitizer a read or write
// past one fails the run).
#include <chrono>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "Vfx/canvas.h"
#include "check.h"
#include "gui/asystem.h"
#include "gui/display.h"
#include "gui/mouse.h"
#include "gui/winput.h"

namespace {

std::vector<DisplayMessage> drain() {
  std::vector<DisplayMessage> out;
  DisplayMessage m;
  while (winput::peek(&m)) out.push_back(m);
  return out;
}

bool is(const DisplayMessage& m, uint32_t message, uintptr_t wParam, intptr_t lParam) {
  return m.message == message && m.wParam == wParam && m.lParam == lParam;
}

// cursors.pak's packets (all stored raw: docs/packetfile.md), from the game's install.
std::vector<std::vector<uint8_t>> cursorPackets() {
  std::ifstream in(std::string(MCG_GAME_DIR) + "/install/data/sprites/CURSORS.PAK", std::ios::binary);
  const std::vector<uint8_t> d((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::vector<std::vector<uint8_t>> out;
  if (d.size() < 12) return out;
  const auto u32 = [&](size_t at) { return uint32_t(d[at] | d[at + 1] << 8 | d[at + 2] << 16 | uint32_t(d[at + 3]) << 24); };
  const uint32_t count = (u32(4) & 0x1fffffff) / 4 - 2;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t start = u32(8 + 4 * i) & 0x1fffffff;
    const uint32_t end = i + 1 < count ? u32(12 + 4 * i) & 0x1fffffff : uint32_t(d.size());
    out.emplace_back(d.begin() + start, d.begin() + end);
  }
  return out;
}

// A full screen of 640x480 at 8 bits with two back buffers, the primary surface filled with a pattern, and the
// game's cursors registered. Undone on leaving.
struct FullScreen {
  std::vector<std::vector<uint8_t>> shapes = cursorPackets();
  std::vector<uint8_t*> table = std::vector<uint8_t*>(128, nullptr);
  std::vector<uint8_t> background;
  bool madeApp = false;
  int shows = 0;
  static FullScreen* current;

  FullScreen() {
    current = this;
    if (!application) {
      application = new aSystem;
      madeApp = true;
    }
    for (size_t i = 0; i < shapes.size() && i < 128; ++i) {
      table[i] = shapes[i].data();
      sprites::registerTable(shapes[i].data(), uint32_t(shapes[i].size()));
    }
    mouse.cursorShapes = table.data();
    shell.gWidth = 640;
    shell.gHeight = 480;
    shell.gFullScreen = 1;
    shell.gBackbuffers = 2;
    shell.gBitDepth = 8;
    shell.agLocked = 0;
    background.resize(640 * 480);
    for (size_t i = 0; i < background.size(); ++i) background[i] = uint8_t(i * 13 % 251);
    shell.primaryPointer = new uint8_t[640 * 480];
    std::memcpy(shell.primaryPointer, background.data(), background.size());
    application->primarySurface = true;
    application->smackerMovie = nullptr;
    application->cursor = -1;
    mouse.AG_MouseBuffer = 0;
    mouse.AG_mouseFrame = 0;
    mouse.MouseTicks = 0;
    mouse.gSoundTimer = 0;
    display.showPrimaryLater = [] { ++current->shows; };
    winput::reset();
  }
  ~FullScreen() {
    for (size_t i = 0; i < shapes.size() && i < 128; ++i) sprites::forgetTable(shapes[i].data());
    mouse.cursorShapes = nullptr;
    delete[] shell.primaryPointer;
    shell.primaryPointer = nullptr;
    shell.gFullScreen = 0;
    shell.gBackbuffers = 0;
    shell.agLocked = 0;
    display.showPrimaryLater = nullptr;
    serviceSoundChannels = nullptr;
    application->primarySurface = false;
    if (madeApp) {
      delete application;
      application = nullptr;
    }
    winput::reset();
  }
  // How many pixels differ from the background, and whether all of them lie in the box.
  int changed(int32_t x0, int32_t y0, int32_t x1, int32_t y1, bool* inside) const {
    int n = 0;
    *inside = true;
    for (int32_t y = 0; y < 480; ++y)
      for (int32_t x = 0; x < 640; ++x)
        if (shell.primaryPointer[y * 640 + x] != background[size_t(y * 640 + x)]) {
          ++n;
          if (x < x0 || x > x1 || y < y0 || y > y1) *inside = false;
        }
    return n;
  }
};
FullScreen* FullScreen::current = nullptr;

}  // namespace

// The keys as Windows sends them: WM_KEYDOWN and up with the repeat count, scan code, extended bit, Alt's context
// bit, the previous state and the up bit; the system variants for Alt, F10 and keys with Alt (not with Ctrl too); and
// GetKeyState and GetAsyncKeyState after.
TEST(input_winput_keys) {
  winput::reset();
  winput::key(VK_SHIFT, 0x2a, false, true);
  winput::key('A', 0x1e, false, true);
  winput::key('A', 0x1e, false, true);  // held: a repeat
  winput::key('A', 0x1e, false, false);
  winput::key(VK_SHIFT, 0x2a, false, false);
  auto m = drain();
  EXPECT(m.size() == 5);
  if (m.size() == 5) {
    EXPECT(is(m[0], WM_KEYDOWN, VK_SHIFT, 0x002a0001));
    EXPECT(is(m[1], WM_KEYDOWN, 'A', 0x001e0001));
    EXPECT(is(m[2], WM_KEYDOWN, 'A', 0x401e0001));
    EXPECT(is(m[3], WM_KEYUP, 'A', intptr_t(int32_t(0xc01e0001u))));
  }
  // Alt and keys with it: the system's; with Ctrl and Alt both, not. The right Alt is extended.
  winput::key(VK_MENU, 0x38, true, true);
  winput::key('F', 0x21, false, true);
  winput::key('F', 0x21, false, false);
  winput::key(VK_CONTROL, 0x1d, false, true);
  winput::key('D', 0x20, false, true);
  winput::key(VK_CONTROL, 0x1d, false, false);
  winput::key(VK_MENU, 0x38, true, false);
  winput::key(VK_F10, 0x44, false, true);
  m = drain();
  EXPECT(m.size() == 8);
  if (m.size() == 8) {
    EXPECT(is(m[0], WM_SYSKEYDOWN, VK_MENU, 0x21380001));
    EXPECT(is(m[1], WM_SYSKEYDOWN, 'F', 0x20210001));
    EXPECT(is(m[2], WM_SYSKEYUP, 'F', intptr_t(int32_t(0xe0210001u))));
    EXPECT(is(m[3], WM_KEYDOWN, VK_CONTROL, 0x201d0001));  // Ctrl with Alt: not the system's
    EXPECT(is(m[4], WM_KEYDOWN, 'D', 0x20200001));
    EXPECT(is(m[6], WM_SYSKEYUP, VK_MENU, intptr_t(int32_t(0xe1380001u))));
    EXPECT(is(m[7], WM_SYSKEYDOWN, VK_F10, 0x00440001));
  }
  // GetKeyState: down 0xff80, the toggle in the low bit (each press); GetAsyncKeyState: the press seen once.
  EXPECT(uint16_t(winput::keyState(VK_F10)) == 0xff81);
  EXPECT(uint16_t(winput::asyncKeyState(VK_F10)) == 0x8001);
  EXPECT(uint16_t(winput::asyncKeyState(VK_F10)) == 0x8000);
  winput::key(VK_F10, 0x44, false, false);
  EXPECT(winput::keyState(VK_F10) == 1);
  EXPECT(winput::asyncKeyState(VK_F10) == 0);
  winput::key(VK_CAPITAL, 0x3a, false, true);
  winput::key(VK_CAPITAL, 0x3a, false, false);
  EXPECT(winput::keyState(VK_CAPITAL) == 1);
  winput::reset();
}

// TranslateMessage's characters (ahead of what waits), the layout's text (code page 1252, none with Ctrl or Alt).
TEST(input_winput_characters) {
  winput::reset();
  const auto translated = [](uint8_t vk, uint8_t scan) {
    winput::key(vk, scan, false, true);
    DisplayMessage k;
    winput::peek(&k);
    winput::translate(k);
    auto m = drain();
    winput::key(vk, scan, false, false);
    drain();
    return m;
  };
  auto m = translated(VK_BACK, 0x0e);
  EXPECT(m.size() == 1 && is(m[0], WM_CHAR, 8, 0x000e0001));
  m = translated(VK_RETURN, 0x1c);
  EXPECT(m.size() == 1 && is(m[0], WM_CHAR, 13, 0x001c0001));
  m = translated(VK_ESCAPE, 0x01);
  EXPECT(m.size() == 1 && is(m[0], WM_CHAR, 27, 0x00010001));
  m = translated(VK_TAB, 0x0f);
  EXPECT(m.size() == 1 && is(m[0], WM_CHAR, 9, 0x000f0001));
  m = translated('Q', 0x10);  // a letter alone: its character comes as text
  EXPECT(m.empty());
  winput::key(VK_CONTROL, 0x1d, false, true);
  drain();
  m = translated('C', 0x2e);
  EXPECT(m.size() == 1 && is(m[0], WM_CHAR, 3, 0x002e0001));
  m = translated(VK_BACK, 0x0e);
  EXPECT(m.size() == 1 && is(m[0], WM_CHAR, 0x7f, 0x000e0001));
  m = translated(VK_RETURN, 0x1c);
  EXPECT(m.size() == 1 && is(m[0], WM_CHAR, 10, 0x001c0001));
  winput::text("x");  // Ctrl held: no text
  EXPECT(drain().empty());
  winput::key(VK_CONTROL, 0x1d, false, false);
  winput::key(VK_MENU, 0x38, false, true);
  drain();
  m = translated('G', 0x22);
  EXPECT(m.size() == 1 && is(m[0], WM_SYSCHAR, 'g', 0x20220001));
  m = translated('7', 0x08);
  EXPECT(m.size() == 1 && is(m[0], WM_SYSCHAR, '7', 0x20080001));
  winput::key(VK_MENU, 0x38, false, false);
  drain();
  winput::text("a\xc3\xa9\xe2\x82\xac\xe4\xb8\x80\x7f\n");  // a, e acute, the euro sign, one 1252 lacks, DEL, LF
  m = drain();
  EXPECT(m.size() == 3);
  if (m.size() == 3) {
    EXPECT(is(m[0], WM_CHAR, 'a', 1));
    EXPECT(is(m[1], WM_CHAR, 0xe9, 1));
    EXPECT(is(m[2], WM_CHAR, 0x80, 1));
  }
  winput::reset();
}

// The mouse: one WM_MOUSEMOVE waiting at the latest place, the buttons with their keys in wParam, the second click
// of a double a DBLCLK; each message's place (GetMessagePos); the cursor; capture and ShowCursor's count.
TEST(input_winput_mouse) {
  winput::reset();
  winput::mouseMove(10, 20);
  winput::mouseMove(30, 40);
  winput::key(VK_SHIFT, 0x2a, false, true);
  winput::mouseButton(MouseButton::left, true, 1);
  winput::mouseButton(MouseButton::left, false, 1);
  winput::mouseButton(MouseButton::left, true, 2);
  auto m = drain();
  EXPECT(m.size() == 5);
  if (m.size() == 5) {
    EXPECT(is(m[0], WM_MOUSEMOVE, 0, intptr_t(40 << 16 | 30)));  // the latest place; Shift came later
    EXPECT(is(m[1], WM_KEYDOWN, VK_SHIFT, 0x002a0001));
    EXPECT(is(m[2], WM_LBUTTONDOWN, 1 | 4, intptr_t(40 << 16 | 30)));
    EXPECT(is(m[3], WM_LBUTTONUP, 4, intptr_t(40 << 16 | 30)));
    EXPECT(is(m[4], WM_LBUTTONDBLCLK, 1 | 4, intptr_t(40 << 16 | 30)));
  }
  winput::mouseMove(-5, 70000);  // GetMessagePos's 16 bits each
  winput::mouseButton(MouseButton::right, true, 1);
  winput::mouseButton(MouseButton::middle, true, 1);
  m = drain();
  const intptr_t far = intptr_t(int32_t((70000u & 0xffff) << 16 | 0xfffb));
  EXPECT(m.size() == 3);
  if (m.size() == 3) {
    EXPECT(is(m[0], WM_MOUSEMOVE, 1 | 4, far));
    EXPECT(is(m[1], WM_RBUTTONDOWN, 1 | 2 | 4, far));
    EXPECT(is(m[2], WM_MBUTTONDOWN, 1 | 2 | 4 | 0x10, far));
  }
  int32_t x, y;
  winput::messagePos(&x, &y);
  EXPECT(x == -5 && y == 70000);
  winput::cursorPos(&x, &y);
  EXPECT(x == -5 && y == 70000);
  EXPECT(uint16_t(winput::asyncKeyState(VK_LBUTTON)) == 0x8001);
  EXPECT(uint16_t(winput::asyncKeyState(VK_LBUTTON)) == 0x8000);
  winput::mouseButton(MouseButton::left, false, 1);
  winput::mouseButton(MouseButton::left, true, 1);
  winput::mouseButton(MouseButton::left, false, 1);  // pressed and let go between two polls
  EXPECT(winput::asyncKeyState(VK_LBUTTON) == 1);
  EXPECT(winput::asyncKeyState(VK_LBUTTON) == 0);
  winput::setCapture(true);
  EXPECT(winput::captured());
  winput::setCapture(false);
  EXPECT(!winput::captured());
  EXPECT(winput::showCursor(false) == -1);
  EXPECT(winput::showCursor(true) == 0);
  winput::post(WM_QUIT, 0, 0);
  EXPECT(winput::waiting());
  winput::reset();
  EXPECT(!winput::waiting());
}

// MouseTimer's tick, full screen: the cursor drawn on the primary surface where the mouse is (and shown), left alone
// while nothing changes, moved (what it covered put back exactly), erased when hidden; nothing in a window or under a
// movie. The sound's channels serviced every 11th tick.
TEST(input_mouse_timer_tick) {
  FullScreen fs;
  EXPECT(fs.shapes.size() > 1);
  if (fs.shapes.size() < 2) return;
  int serviced = 0;
  static int* servicedAt;
  servicedAt = &serviced;
  serviceSoundChannels = [] { ++*servicedAt; };
  application->cursor = 0;
  winput::mouseMove(100, 100);
  MouseTimer();
  bool inside;
  const int first = fs.changed(80, 80, 140, 140, &inside);
  EXPECT(first > 10 && inside);
  EXPECT(mouse.AG_MouseBuffer == 1);
  EXPECT(fs.shows == 1);
  EXPECT(shell.agLocked == 0);
  std::vector<uint8_t> drawn(shell.primaryPointer, shell.primaryPointer + 640 * 480);
  MouseTimer();  // nothing moved: nothing drawn or shown
  EXPECT(std::memcmp(drawn.data(), shell.primaryPointer, drawn.size()) == 0);
  EXPECT(fs.shows == 1);
  winput::mouseMove(300, 200);
  MouseTimer();
  EXPECT(fs.changed(280, 180, 340, 240, &inside) > 10 && inside);  // the first place put back exactly
  EXPECT(fs.shows == 2);
  application->cursor = 1;  // another shape, same place
  MouseTimer();
  EXPECT(fs.changed(280, 180, 360, 260, &inside) > 0 && inside);
  application->cursor = -1;  // hidden: erased
  MouseTimer();
  EXPECT(fs.changed(0, 0, 639, 479, &inside) == 0);
  EXPECT(mouse.AG_MouseBuffer == 0);
  // In a window, or under a movie on the whole screen: nothing.
  application->cursor = 0;
  shell.gFullScreen = 0;
  MouseTimer();
  EXPECT(fs.changed(0, 0, 639, 479, &inside) == 0);
  shell.gFullScreen = 1;
  application->smackerMovie = reinterpret_cast<aSmackerWindow*>(application);  // only tested for none
  MouseTimer();
  EXPECT(fs.changed(0, 0, 639, 479, &inside) == 0);
  application->smackerMovie = nullptr;
  EXPECT(mouse.MouseTicks == 7);
  EXPECT(serviced == 0);
  for (int i = 0; i < 4; ++i) MouseTimer();
  EXPECT(serviced == 1);  // the 11th tick
  EXPECT(mouse.gSoundTimer == 0);
  // At the screen's corner: the cursor cut there.
  winput::mouseMove(639, 479);
  MouseTimer();
  EXPECT(fs.changed(600, 440, 639, 479, &inside) > 0 && inside);
}

// The timer on its own thread: about 20 ticks a second while it runs, none after MouseTimerKill.
TEST(input_mouse_timer_thread) {
  FullScreen fs;
  MouseTimerInit();
  EXPECT(mouse.mouseThreadStarted == 1);
  std::this_thread::sleep_for(std::chrono::milliseconds(330));
  MouseTimerKill();
  const uint32_t ticks = mouse.MouseTicks;
  EXPECT(ticks >= 3 && ticks <= 8);
  EXPECT(mouse.mouseThreadStarted == 0);
  std::this_thread::sleep_for(std::chrono::milliseconds(120));
  EXPECT(mouse.MouseTicks == ticks);
  MouseTimerKill();  // a second time: nothing
}

// The guards (FIX (A)): a box past MouseBuffer's 64 KB copies nothing, a cursor off the screen saves nothing outside
// it, a shape number past the table draws nothing; LockScreen with no primary surface (a window) fails.
TEST(input_cursor_guards) {
  FullScreen fs;
  std::vector<uint8_t> frame(640 * 480, 7);
  shell.offScreenPointer = frame.data();
  // EraseMouseInBuffer with a box bigger than MouseBuffer (and one of negative width): nothing written.
  mouse.AG_MouseBuffer = 1;
  mouse.AG_oldMouseX = 0;
  mouse.AG_oldMouseY = 0;
  mouse.AG_oldMouseW = 400;
  mouse.AG_oldMouseH = 400;
  EraseMouseInBuffer();
  EXPECT(frame[0] == 7 && frame[399 * 640 + 399] == 7);
  mouse.AG_MouseBuffer = 1;
  mouse.AG_oldMouseW = -3;
  mouse.AG_oldMouseH = 10;
  EraseMouseInBuffer();
  EXPECT(frame[0] == 7);
  // SaveMouseBackBuffer anywhere, off every edge.
  application->cursor = 0;
  for (int32_t y : {-100, -3, 0, 240, 476, 479, 480, 900})
    for (int32_t x : {-100, -3, 0, 320, 636, 639, 640, 900}) {
      mouse.AG_mouseX = x;
      mouse.AG_mouseY = y;
      SaveMouseBackBuffer();
      EXPECT(mouse.AG_oldMouseW >= 0 && mouse.AG_oldMouseH >= 0);
    }
  // DrawMouse past the table: nothing.
  application->cursor = 0x80;
  DrawMouse();
  bool inside;
  EXPECT(fs.changed(0, 0, 639, 479, &inside) == 0);
  shell.agLocked = 0;
  delete[] shell.primaryPointer;
  shell.primaryPointer = nullptr;
  EXPECT(LockScreen() == 0);
  shell.offScreenPointer = nullptr;
}
