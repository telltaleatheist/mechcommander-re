// lib\lzcomp: LZW compression (docs/fastfile.md).
#include "Lib/lzcomp.h"

#include <cstdlib>
#include <cstring>

LZCState lzcState;

namespace {

inline uint32_t node32(uint32_t code, int field) {
  uint32_t v;
  std::memcpy(&v, lzcState.hashBuf + 9 * code + 4 * field, 4);
  return v;
}
inline void setNode32(uint32_t code, int field, uint32_t v) { std::memcpy(lzcState.hashBuf + 9 * code + 4 * field, &v, 4); }

// A code into the output: shifted up by the bit offset over three bytes, the first OR'd into the partial byte
// there (only when there is one); then on by the width.
void emit(uint8_t* out, uint32_t code) {
  LZCState& s = lzcState;
  uint8_t* p = out + s.outBufferPos;
  uint32_t v = (code & 0xffff) << s.bitOffset;
  p[0] = uint8_t(s.bitOffset ? (v | p[0]) : v);
  p[1] = uint8_t(v >> 8);
  p[2] = uint8_t(v >> 16);
  uint32_t bits = s.bitOffset + s.nBits;
  s.outBufferPos += (bits & 0xff) >> 3;
  s.bitOffset = bits & 7;
}

void resetTable() {
  std::memset(lzcState.hashBuf, 0xff, 0xc00);  // the 256 bytes' first-child links (and a little more)
  lzcState.freeCode = 0x102;
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0064c920 ?LZCompress@@YAJPAE0K@Z (LZCompress)
// Each code's children are a list (first child, then siblings), searched for the next byte. A clear code first, a
// clear when the table fills at 12 bits, an end code last, and the last partial byte counted. It writes up to 2
// bytes past what it returns.
int32_t LZCompress(uint8_t* dest, const uint8_t* src, uint32_t len) {
  LZCState& s = lzcState;
  if (!s.hashBuf) {
    s.hashBuf = static_cast<uint8_t*>(std::calloc(LZC_HASH_SIZE, 1));
    if (!s.hashBuf) return LZC_NO_RAM;
  }
  s.outBufferPos = 0;
  s.inBufferPos = 0;
  s.inBufferUpperLimit = len;
  s.bitOffset = 0;
  s.nBits = 9;
  s.maxCode = 0x200;
  resetTable();
  emit(dest, 0x100);
  // The first byte; with none, what the register held: the step just taken, (0 + 9) >> 3.
  uint32_t c = 1;
  if (s.inBufferPos < s.inBufferUpperLimit) c = src[s.inBufferPos++];
  for (;;) {
    s.prefixCode = c;
    for (;;) {
      if (s.inBufferPos >= s.inBufferUpperLimit) {
        emit(dest, s.prefixCode);
        emit(dest, 0x101);
        if (s.bitOffset) s.outBufferPos++;
        return int32_t(s.outBufferPos);
      }
      s.k = src[s.inBufferPos++];
      // Find prefixCode's child with byte k.
      uint32_t at = s.prefixCode;
      bool hasChildren = node32(at, 0) != 0xffffffff;
      bool found = false;
      if (hasChildren) {
        uint32_t child = node32(at, 0);
        for (;;) {
          at = child;
          if (s.hashBuf[9 * at + 8] == s.k) {
            found = true;
            break;
          }
          if (node32(at, 1) == 0xffffffff) break;
          child = node32(at, 1);
        }
      }
      if (!found) {
        uint32_t code = s.freeCode;
        setNode32(at, hasChildren ? 1 : 0, code);  // as the last sibling, or as the first child
        if (code != 0x1000) {  // at 0x1000 linked but not made: the table clears just below
          setNode32(code, 0, 0xffffffff);
          setNode32(code, 1, 0xffffffff);
          s.hashBuf[9 * code + 8] = s.k;
          s.freeCode = code + 1;
        }
        emit(dest, s.prefixCode);
        c = s.k;
        if (code >= s.maxCode) {
          if (s.nBits < 12) {
            s.nBits++;
            s.maxCode <<= 1;
          } else {
            emit(dest, 0x100);
            s.nBits = 9;
            s.maxCode = 0x200;
            resetTable();
          }
        }
        break;
      }
      s.prefixCode = at;
    }
  }
}
