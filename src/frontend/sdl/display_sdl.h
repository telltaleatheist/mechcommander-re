#pragma once
#include <cstdint>

namespace sdlfe {
void useSdlDisplay();

bool windowsKey(int32_t sdlScancode, uint8_t* vk, uint8_t* scan, bool* extended);
}  // namespace sdlfe
