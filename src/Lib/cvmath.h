#pragma once
// lib\cvmath.h: the vector math (the original's L:\mcx\Lib\cvmath.*). Only what has been ported so far.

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
