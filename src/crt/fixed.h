#pragma once
// "%.<precision>f" as VC6's printf writes it (_cftof): the number's first 17 significant digits, rounded half up
// on those digits (not on its exact value, as the C library here does), and a negative zero with no sign
// (docs/fit.md). Infinity and NaN are the digits "1#INF", "1#IND" (the x87's indefinite, negative) or "1#QNAN",
// rounded as digits are: "%.4f" of a quiet NaN is "1.#QNB", "%.2f" of infinity "1.#J" (docs/discoveries.md).
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

inline std::string crtFixed(double x, int precision) {
  std::string digits;
  int decpt;
  if (!std::isfinite(x)) {
    uint64_t u;
    std::memcpy(&u, &x, 8);
    bool indefinite = std::isnan(x) && u == 0xfff8000000000000ull;
    digits = std::isinf(x) ? "1#INF" : indefinite ? "1#IND" : "1#QNAN";
    decpt = 1;
  } else {
    char e[40];
    std::snprintf(e, sizeof e, "%.16e", std::fabs(x));  // d.dddddddddddddddde[+-]xx
    digits = std::string(1, e[0]) + std::string(e + 2, 16);
    decpt = std::atoi(std::strchr(e, 'e') + 1) + 1;
    if (x == 0) decpt = 1;
  }
  int n = decpt + precision;  // the digits kept
  if (n < 0) {
    digits.clear();
  } else if (n < int(digits.size())) {
    bool up = digits[size_t(n)] >= '5';
    digits.resize(size_t(n));
    if (up) {
      int i = n - 1;
      for (; i >= 0 && digits[size_t(i)] == '9'; --i) digits[size_t(i)] = '0';
      if (i >= 0) {
        digits[size_t(i)]++;
      } else {
        digits.insert(digits.begin(), '1');
        decpt++;
        digits.pop_back();
        if (n == 0) digits = "1";
      }
    }
  }
  auto digit = [&](int i) { return i >= 0 && i < int(digits.size()) ? digits[size_t(i)] : '0'; };
  std::string out = std::signbit(x) && x != 0 ? "-" : "";
  if (decpt <= 0) out += '0';
  for (int i = 0; i < decpt; ++i) out += digit(i);
  if (precision > 0) {
    out += '.';
    for (int i = 0; i < precision; ++i) out += digit(decpt + i);
  }
  return out;
}
