#pragma once
// lib\cvmath.h: the vector math (the original's L:\mcx\Lib\cvmath.*). Only what has been ported so far.
#include <cmath>
#include <cstdint>

#include "crt/rand.h"

// The original's 2-vector of floats (x at +0, y at +4).
struct vector_2d {
  float x;
  float y;
};

// The original's 3-vector of floats. The fields' order is the original's (x at +0, y at +4, z at +8); their names
// are the usual ones, not recovered.
struct vector_3d {
  float x;
  float y;
  float z;
};

// MCX.EXE 2.99.7.2601 @ 0x00658270 ??U@YAMAAVvector_3d@@0@Z (operator|)
// The dot product, operator| (emitted in Collsn.obj). On the x87 at 53 bits (docs/testing.md, The FPU): each
// product is exact, each sum rounds to double, adding z first, then y, then x. The original returns the sum in
// ST(0) unrounded, though declared float, so the port returns the double: a caller that stores it to a float gets
// what fstp would store, and one that computes on with it gets the same 53-bit value.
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
// Each part over the length (x*x + y*y + z*z, its root kept at 53 bits), unless the length is 0.
inline void normalize(vector_3d& v) {
  const double length = std::sqrt(double(v.x) * double(v.x) + double(v.y) * double(v.y) + double(v.z) * double(v.z));
  if (length != 0.0) {
    v.x = float(double(v.x) / length);
    v.y = float(double(v.y) / length);
    v.z = float(double(v.z) / length);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00664a30 ?magnitude@vector_3d@@QAEMXZ (vector_3d::magnitude)
// sqrt((x*x + y*y) + z*z), returned unrounded in ST(0) though declared float: the double here.
inline double magnitude(const vector_3d& v) {
  return std::sqrt(double(v.x) * double(v.x) + double(v.y) * double(v.y) + double(v.z) * double(v.z));
}

// The unit vectors (0x007d8f30, 0x007d8f40, 0x007d8f50; cvmath.obj's, set when the program starts).
inline vector_3d UnitX{1.0f, 0.0f, 0.0f};
inline vector_3d UnitY{0.0f, 1.0f, 0.0f};
inline vector_3d UnitZ{0.0f, 0.0f, 1.0f};

// MCX.EXE 2.99.7.2601 @ 0x00644b60 ?RandomNumber@@YAJJ@Z (RandomNumber): 0 to range-1, from the C runtime's rand.
inline int32_t RandomNumber(int32_t range) { return int32_t(crt_rand() * range) >> 15; }
