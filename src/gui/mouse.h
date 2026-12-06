#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>

struct MouseState {
  std::atomic<int32_t> AG_mouseX{320};  // 0x0078aaf0
  std::atomic<int32_t> AG_mouseY{240};  // 0x0078aaf4
  int32_t AG_oldMouseX = -1;        // 0x0078aaf8
  int32_t AG_oldMouseY = -1;        // 0x0078aafc
  int32_t AG_oldMouseXh = -1;       // 0x0078ab00
  int32_t AG_oldMouseYh = -1;       // 0x0078ab04
  int32_t AG_oldMouse = -1;         // 0x0078ab08
  int32_t AG_oldMouseW = 0;         // 0x007ab2a4
  int32_t AG_oldMouseH = 0;         // 0x007ab2a0
  int32_t AG_MouseBuffer = 0;       // 0x007bbbb4
  int32_t AG_mouseFrame = 0;        // 0x007bbbbc
  uint32_t MouseTicks = 0;          // 0x007bbbac
  int32_t gSoundTimer = 0;          // 0x007bbbc8
  int32_t mouseThreadStarted = 0;   // 0x007bbbc0
  std::atomic<int32_t> inTimerThread{0};  // 0x007bbbd0
  uint8_t** cursorShapes = nullptr; // 0x007ab114
};
extern MouseState mouse;

constexpr int32_t MOUSE_REFRESH_RATE = 20;  // 0x0078ab0c
constexpr int32_t MOUSE_BUFFER_SIZE = 0x10000;
extern uint8_t MouseBuffer[MOUSE_BUFFER_SIZE];  // 0x007abaac

// MCX.EXE 2.99.7.2601 @ 0x0061df00 ?SaveMouseBackBuffer@@YAXXZ (SaveMouseBackBuffer)
void SaveMouseBackBuffer();
// MCX.EXE 2.99.7.2601 @ 0x0061ed30 ?MouseTimerInit@@YAXXZ (MouseTimerInit)
void MouseTimerInit();
// MCX.EXE 2.99.7.2601 @ 0x0061edd0 ?MouseTimerKill@@YAXXZ (MouseTimerKill)
void MouseTimerKill();
// MCX.EXE 2.99.7.2601 @ 0x0061ee80 ?MouseTimer@@YGXIIKKK@Z (MouseTimer): one tick.
void MouseTimer();
// MCX.EXE 2.99.7.2601 @ 0x0061eff0 ?EraseMouse@@YAXXZ (EraseMouse)
void EraseMouse();
// MCX.EXE 2.99.7.2601 @ 0x0061f080 ?EraseMouseInBuffer@@YAXXZ (EraseMouseInBuffer): never called by the game
// (preserved)
void EraseMouseInBuffer();
// MCX.EXE 2.99.7.2601 @ 0x0061f100 ?DrawMouse@@YAXXZ (DrawMouse)
void DrawMouse();

// FIX (A): docs/fixes.md (soundCritSec).
// SoundCritSec 0x007bbac0
std::recursive_mutex& soundCritSec();

extern void (*serviceSoundChannels)();
