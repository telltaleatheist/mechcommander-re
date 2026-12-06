#include "Lib/lzdecomp.h"

#include <cstring>

LZState lzState;

namespace {

inline uint32_t nextCode(const uint8_t*& p, const uint8_t* end, unsigned& bit, unsigned width) {
  uint32_t v = uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16;
  if (p < end) v |= uint32_t(p[3]) << 24;
  uint32_t code = (v >> bit) & lzState.codeMask;
  bit += width;
  p += bit >> 3;
  bit &= 7;
  return code;
}

// FIX (bug): docs/fixes.md (LZDecomp).
constexpr unsigned kCodes = sizeof(lzState.hashBuffer) / 3;
constexpr unsigned kLongest = 0x1001;

inline void define(uint32_t code, uint32_t prev, uint8_t suffix) {
  if (code >= kCodes) return;
  uint8_t* e = lzState.hashBuffer + 3 * code;
  e[0] = uint8_t(prev);
  e[1] = uint8_t(prev >> 8);
  e[2] = suffix;
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0064cc80 ?LZDecomp@@YAJPAE0K@Z (LZDecomp)
long LZDecomp(uint8_t* dest, const uint8_t* src, unsigned long srcLen, unsigned long destLen) {
  LZState& s = lzState;
  const uint8_t* p = src;
  uint8_t* out = dest;
  // FIX (A): docs/fixes.md (LZDecomp).
  auto room = [&] { return destLen - static_cast<unsigned long>(out - dest); };
  auto full = [&] { return long(destLen + 1); };
  unsigned bit = 0;
  unsigned width = 9;
  s.srcBufEnd = reinterpret_cast<const uint8_t*>(uintptr_t(src) + srcLen - 3);
  s.oldChain = 0;
  s.chain = 0;
  s.codeMask = 0x1ff;
  s.maxIndex = 0x200;
  s.freeIndex = 0x102;
  s.oldSuffix = 0;
  uint8_t stack[kLongest];
  auto more = [&] { return uintptr_t(p) <= uintptr_t(s.srcBufEnd) && srcLen >= 3; };
  while (more()) {
    uint32_t code = nextCode(p, s.srcBufEnd, bit, width);
    if (code == 0x101) break;
    if (code == 0x100) {
      width = 9;
      s.codeMask = 0x1ff;
      s.maxIndex = 0x200;
      s.freeIndex = 0x102;
      if (!more()) break;
      code = nextCode(p, s.srcBufEnd, bit, width);
      s.oldChain = code;
      s.oldSuffix = uint8_t(code);
      if (room() == 0) return full();
      *out++ = uint8_t(code);
      continue;
    }
    s.chain = code;
    unsigned top = kLongest;
    if (int32_t(code) >= int32_t(s.freeIndex)) {
      stack[--top] = s.oldSuffix;
      define(code, s.oldChain, s.oldSuffix);
      code = s.oldChain;
    }
    while (code & 0xff00) {
      if (top == 1 || code >= kCodes) return long(out - dest);  // FIX (bug): docs/fixes.md (LZDecomp).
      const uint8_t* e = s.hashBuffer + 3 * code;
      stack[--top] = e[2];
      code = uint32_t(e[0]) | uint32_t(e[1]) << 8;
    }
    s.oldSuffix = uint8_t(code);
    stack[--top] = uint8_t(code);
    if (room() < kLongest - top) {
      std::memcpy(out, stack + top, room());
      return full();
    }
    std::memcpy(out, stack + top, kLongest - top);
    out += kLongest - top;
    define(s.freeIndex, s.oldChain, s.oldSuffix);
    s.freeIndex++;
    s.oldChain = s.chain;
    if (int32_t(s.freeIndex) < int32_t(s.maxIndex) || width == 12) continue;
    width++;
    s.codeMask = s.codeMask * 2 | 1;
    s.maxIndex *= 2;
  }
  return long(out - dest);
}
