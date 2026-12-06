#pragma once
#include <cstdint>

struct SpriteGesture {
  uint8_t* data = nullptr;
  uint8_t* shapes = nullptr;

  int32_t init(uint8_t* block, int32_t gesture);
  void destroy();
};
