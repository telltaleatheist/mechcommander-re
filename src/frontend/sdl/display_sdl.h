#pragma once
// The shell's display layer (gui/display.h) on SDL 3: the window, its messages and the screen, and the keyboard
// and mouse fed into Windows' input (gui/winput.h). docs/shell.md, docs/input.md.
#include <cstdint>

namespace sdlfe {
// Points `display` at SDL.
void useSdlDisplay();

// A key as Windows names it: its virtual-key code, its scan code (set 1) and whether it is one of the extended keys,
// from SDL's scan code (the key's place on a US board). False for a key Windows' game never sees.
bool windowsKey(int32_t sdlScancode, uint8_t* vk, uint8_t* scan, bool* extended);
}  // namespace sdlfe
