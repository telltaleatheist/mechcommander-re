#pragma once
// The game's C++ sprite routines (vfx_translatedraw.cpp and the rest, docs/sprites.md) write through a window's
// buffer with their own clipping, which can reach a row or a column past the window. This is the buffer they write
// to, with positions as offsets from its start. FIX (A): a pixel outside the buffer is neither written nor read;
// the original would touch whatever memory lies there (docs/sprites.md).
#include <cstdint>
#include <cstring>

#include "Vfx/vfx.h"

namespace sprites {

struct Canvas {
  uint8_t* buffer;
  int64_t size;  // the window's width times its height, 0 when either is 0 or less
  explicit Canvas(const WINDOW* w) : buffer(w->buffer), size(0) {
    const int64_t width = int64_t(w->x_max) + 1, height = int64_t(w->y_max) + 1;
    if (width > 0 && height > 0) size = width * height;
  }
  bool inside(int64_t p) const { return p >= 0 && p < size; }
  void put(int64_t p, uint8_t v) const {
    if (inside(p)) buffer[p] = v;
  }
  // The pixel there, or 0 outside (where nothing is written either).
  uint8_t get(int64_t p) const { return inside(p) ? buffer[p] : 0; }
};

inline uint32_t u32at(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return v;
}
inline uint16_t u16at(const uint8_t* p) {
  uint16_t v;
  std::memcpy(&v, p, 2);
  return v;
}
// An address the original forms in 32 bits (a buffer plus an offset that may wrap): the offset as a signed number.
inline int64_t off32(uint32_t v) { return int64_t(int32_t(v)); }

// A shape's data in a shape table: the entry's offset added in 32 bits, as the original's are.
inline const uint8_t* shapeData(const void* table, int32_t shape) {
  const auto* t = static_cast<const uint8_t*>(table);
  return t + u32at(t + int32_t(uint32_t(shape) * 8 + 8));
}

}  // namespace sprites
