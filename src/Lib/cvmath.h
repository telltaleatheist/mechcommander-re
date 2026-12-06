#pragma once
#include <cmath>
#include <cstdint>

#include "crt/rand.h"

struct vector_2d {
  float x;
  float y;
};

struct vector_3d {
  float x;
  float y;
  float z;
};

// MCX.EXE 2.99.7.2601 @ 0x00658270 ??U@YAMAAVvector_3d@@0@Z (operator|)
inline double operator|(vector_3d& a, vector_3d& b) {
  double sum = double(a.z) * double(b.z);
  sum += double(a.y) * double(b.y);
  sum += double(a.x) * double(b.x);
  return sum;
}

// MCX.EXE 2.99.7.2601 @ 0x0063de20 ??H@YA?AVvector_3d@@AAV0@0@Z (operator+, emitted in Mactor.obj)
inline vector_3d operator+(const vector_3d& a, const vector_3d& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
// MCX.EXE 2.99.7.2601 @ 0x0063de60 ??G@YA?AVvector_3d@@AAV0@0@Z (operator-, emitted in Mactor.obj)
inline vector_3d operator-(const vector_3d& a, const vector_3d& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
// MCX.EXE 2.99.7.2601 @ 0x0063dea0 ??D@YA?AVvector_3d@@ABV0@AAM@Z (operator*, a vector by a float)
inline vector_3d operator*(const vector_3d& a, const float& s) { return {a.x * s, a.y * s, a.z * s}; }

// MCX.EXE 2.99.7.2601 @ 0x0066ea20 ?normalize@vector_3d@@QAEXXZ (vector_3d::normalize)
inline void normalize(vector_3d& v) {
  const double length = std::sqrt(double(v.x) * double(v.x) + double(v.y) * double(v.y) + double(v.z) * double(v.z));
  if (length != 0.0) {
    v.x = float(double(v.x) / length);
    v.y = float(double(v.y) / length);
    v.z = float(double(v.z) / length);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00664a30 ?magnitude@vector_3d@@QAEMXZ (vector_3d::magnitude)
inline double magnitude(const vector_3d& v) {
  return std::sqrt(double(v.x) * double(v.x) + double(v.y) * double(v.y) + double(v.z) * double(v.z));
}

// UnitX 0x007d8f30
inline vector_3d UnitX{1.0f, 0.0f, 0.0f};
// UnitY 0x007d8f40
inline vector_3d UnitY{0.0f, 1.0f, 0.0f};
// UnitZ 0x007d8f50
inline vector_3d UnitZ{0.0f, 0.0f, 1.0f};

// MCX.EXE 2.99.7.2601 @ 0x00644b60 ?RandomNumber@@YAJJ@Z (RandomNumber): 0 to range-1, from the C runtime's rand.
inline int32_t RandomNumber(int32_t range) { return int32_t(crt_rand() * range) >> 15; }
