#pragma once
// A reference into the probe library, so mcgdifftests really links it (a linker drops a library nothing uses) and
// the test ledger counts the probe's code in mcgdifftests' fingerprint.
extern "C" double probe_cvmath_dot(const float* a, const float* b);
inline void probe_link() {
  static double (*volatile keep)(const float*, const float*) = probe_cvmath_dot;
  (void)keep;
}
