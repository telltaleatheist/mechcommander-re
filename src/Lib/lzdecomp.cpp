// lib\lzdecomp: the LZW decompression of the packed data files. The format: docs/fastfile.md.
#include "Lib/lzdecomp.h"

#include <cstring>

LZState lzState;

namespace {

// The next code: a little-endian dword read at the current byte, shifted by the bit offset and masked to the width.
// At the last place a code may start, that dword's fourth byte lies past the input; a code never reaches it (7 bits
// of shift and 12 of code), so it reads as 0 here rather than being read.
inline uint32_t nextCode(const uint8_t*& p, const uint8_t* end, unsigned& bit, unsigned width) {
  uint32_t v = uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16;
  if (p < end) v |= uint32_t(p[3]) << 24;
  uint32_t code = (v >> bit) & lzState.codeMask;
  bit += width;
  p += bit >> 3;
  bit &= 7;
  return code;
}

// FIX (bug): the original has neither bound; only a damaged stream reaches them (docs/fixes.md).
constexpr unsigned kCodes = sizeof(lzState.hashBuffer) / 3;  // where the original would run into its other globals
constexpr unsigned kLongest = 0x1001;                         // a longer string loops: codes are 12 bits at most

inline void define(uint32_t code, uint32_t prev, uint8_t suffix) {
  if (code >= kCodes) return;
  uint8_t* e = lzState.hashBuffer + 3 * code;
  e[0] = uint8_t(prev);
  e[1] = uint8_t(prev >> 8);
  e[2] = suffix;
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0064cc80 ?LZDecomp@@YAJPAE0K@Z (LZDecomp)
// Codes start at 9 bits and widen to 12; 0x100 clears the table and is followed by a literal, 0x101 ends the stream.
// The original builds each string backwards on the machine stack; here, in a buffer.
long LZDecomp(uint8_t* dest, const uint8_t* src, unsigned long srcLen, unsigned long destLen) {
  LZState& s = lzState;
  const uint8_t* p = src;
  uint8_t* out = dest;
  // FIX (A): no byte past the output's room (docs/fixes.md); what fits is written as the original writes it.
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
  // The source end is compared unsigned (ja): an input under 3 bytes, whose end lies before its start, gives nothing.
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
      code = nextCode(p, s.srcBufEnd, bit, width);  // a literal, whatever its value: only its low byte is written
      s.oldChain = code;
      s.oldSuffix = uint8_t(code);
      if (room() == 0) return full();
      *out++ = uint8_t(code);
      continue;
    }
    s.chain = code;
    unsigned top = kLongest;
    if (int32_t(code) >= int32_t(s.freeIndex)) {  // the code being defined now (KwKwK): the previous string + its first
      stack[--top] = s.oldSuffix;
      define(code, s.oldChain, s.oldSuffix);
      code = s.oldChain;
    }
    while (code & 0xff00) {  // test ah, ah: a code of 0x100 and up is a previous code and a byte
      if (top == 1 || code >= kCodes) return long(out - dest);  // FIX (bug): a loop in a damaged table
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
