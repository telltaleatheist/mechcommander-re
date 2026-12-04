#include "gui/display.h"

#include <chrono>
#include <thread>

#include "gui/winput.h"

namespace {
// The headless display's messages are winput's: what the tests feed it, and WM_QUIT from postQuit.
// A new window starts with no input waiting and nothing held.
bool hOpen(const char*, int32_t, int32_t, bool) {
  winput::reset();
  return true;
}
void hSetFullScreen(bool) {}
void hClose() {}
void hPresent(const uint8_t*, int32_t, int32_t, const uint8_t*) {}
bool hPeek(DisplayMessage* m) { return winput::peek(m); }
void hWait() {}
void hPostQuit() { winput::post(WM_QUIT, 0, 0); }
intptr_t hDefWindowProc(uint32_t, uintptr_t, intptr_t) { return 0; }
uint64_t hCounter() {
  return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                      std::chrono::steady_clock::now().time_since_epoch())
                      .count());
}
uint64_t hFrequency() { return 1000000000ull; }
void hSleep(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
void hBeep() {}
void hCursorVisible(bool) {}
void hCapture(bool) {}
void hShowPrimaryLater() {}
void hWarpCursor(int32_t, int32_t) {}
uint32_t hTickCount() {
  return uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now().time_since_epoch())
                      .count());
}
}  // namespace

Display headlessDisplay() {
  return Display{hOpen, hSetFullScreen, hClose, hPresent, hPeek, hWait, hPostQuit, hDefWindowProc,
                 hCounter, hFrequency, hSleep, hBeep, hCursorVisible, hCapture, hShowPrimaryLater,
                 hTickCount, hWarpCursor};
}

Display display = headlessDisplay();
