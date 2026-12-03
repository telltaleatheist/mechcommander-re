#pragma once
// An appearance: one object's look on the map, using its type's frames (the original's L:\mcx\Appear\Appear.cpp
// and appear\appear.h). MC1-44 ports the types; the appearances themselves (placing, animating, drawing) are
// MC1-48's, so these classes hold only what the types' functions reach. docs/appearance.md.
#include <cstdint>

class Shape;

class Appearance {
 public:
  virtual ~Appearance() = default;
};
