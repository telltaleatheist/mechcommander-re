// C entry points over ported functions, loaded by tests/differential/*.py to compare them with the original x86
// code running in the emulator (docs/testing.md, Differential tests). Each takes plain C types.
#include "Lib/cvmath.h"

#if defined(_WIN32)
#define PROBE extern "C" __declspec(dllexport)
#else
#define PROBE extern "C" __attribute__((visibility("default")))
#endif

// operator|(vector_3d&, vector_3d&) @ 0x00658270, on two arrays of three floats (x, y, z).
PROBE double probe_cvmath_dot(const float* a, const float* b) {
  vector_3d va{a[0], a[1], a[2]};
  vector_3d vb{b[0], b[1], b[2]};
  return va | vb;
}
