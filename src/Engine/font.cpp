#include "Engine/font.h"

#include <cmath>
#include <cstdint>

#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Vfx/vfx.h"
#include "crt/ftol.h"

char fontPath[80];

const uint8_t* const Font::NOT_LOOKED_UP = reinterpret_cast<const uint8_t*>(~uintptr_t(0));

namespace {
int32_t add32(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }

int32_t scaledSize(uint8_t v, float scale) { return int16_t(crt_ftol(std::floor(double(v) * double(scale)))); }

const uint8_t* nextLetter(const uint8_t* p) {
  p += 3;
  while (*p) p += 5;
  return p + 1;
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00646960 ?init@Font@@QAEJPAD@Z (Font::init)
int32_t Font::init(const char* fontName) {
  y = 0;
  x = 0;
  color = 0xf;
  scale = 2.0f;
  field14 = 0;
  scaled = 1;
  data = nullptr;
  systemHeap->free(nullptr);
  data = nullptr;
  for (const uint8_t*& l : letters) l = NOT_LOOKED_UP;
  FullPathFileName path;
  path.init(fontPath, fontName, ".bin");
  File file;
  int32_t result = file.open(path, READ, 50);
  if (result != 0) return result;
  data = static_cast<uint8_t*>(systemHeap->malloc(file.fileSize()));
  if (!data) return NO_RAM_FOR_FONT;
  file.read(data, int32_t(file.fileSize()));
  file.close();
  height = getHeight();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00646a70 ?find@Font@@QAEPAEE@Z (Font::find)
const uint8_t* Font::find(uint8_t letter) {
  const uint8_t* p = letters[letter];
  if (p == NOT_LOOKED_UP && (p = data) != nullptr) {
    for (;; p = nextLetter(p)) {
      if (*p == 0) return nullptr;
      if (*p == letter) break;
    }
    letters[letter] = p;
  }
  return p;
}

// MCX.EXE 2.99.7.2601 @ 0x00646ad0 ?findLetter@Font@@QAEPAEE@Z (Font::findLetter)
const uint8_t* Font::findLetter(uint8_t letter) {
  const uint8_t* p = find(letter);
  if (p == nullptr && letter > 0x60 && letter < 0x7b) p = find(letter ^ 0x20);
  return p;
}

// MCX.EXE 2.99.7.2601 @ 0x00646b00 ?printWidth@Font@@QAEJE@Z (Font::printWidth)
int32_t Font::printWidth(uint8_t letter) {
  const uint8_t* p;
  if (letter == 0 || (p = findLetter(letter)) == nullptr) return 0;
  return scaled ? scaledSize(p[1], scale) : p[1];
}

// MCX.EXE 2.99.7.2601 @ 0x00646b60 ?printWidth@Font@@QAEJPADH@Z (Font::printWidth)
int32_t Font::printWidth(const char* text, int32_t multiline) {
  if (text == nullptr) return 0;
  const auto* s = reinterpret_cast<const uint8_t*>(text);
  int32_t width = 0;
  if (!multiline) {
    for (; *s; ++s) width += printWidth(*s);
    return width;
  }
  int32_t widest = 0;
  for (; *s; ++s) {
    if (*s == '\n') {
      if (widest < width) widest = width;
      width = 0;
    } else {
      width += printWidth(*s);
    }
  }
  return widest < width ? width : widest;
}

// MCX.EXE 2.99.7.2601 @ 0x00646bf0 ?getHeight@Font@@IAEEXZ (Font::getHeight)
uint8_t Font::getHeight() {
  uint8_t tallest = 0;
  for (const uint8_t* p = data; *p; p = nextLetter(p))
    if (*p != 0xff && tallest <= p[2]) tallest = p[2];
  return tallest;
}

// MCX.EXE 2.99.7.2601 @ 0x00646c30 ?print@Font@@QAEJEPAU_pane@@@Z (Font::print)
// (0 when the font hasn't it)
int32_t Font::print(uint8_t letter, PANE* pane) {
  const uint8_t* p = findLetter(letter);
  if (p == nullptr) return 0;
  const int32_t w = scaled ? scaledSize(p[1], scale) : p[1];
  const int32_t h = scaled ? scaledSize(p[2], scale) : p[2];
  for (p += 3; *p; p += 5) {
    if (*p == 1) {
      int32_t v[4];
      for (int k = 0; k < 4; ++k) v[k] = scaled ? scaledSize(p[1 + k], scale) : p[1 + k];
      VFX_line_draw(pane, add32(x, v[0]), add32(y, v[1]), add32(x, v[2]), add32(y, v[3]), LD_DRAW, intptr_t(color));
    } else if (*p == 2) {
      VFX_line_draw(pane, add32(p[1] * w >> 8, x), add32(p[2] * h >> 8, y), add32(p[3] * w >> 8, x),
                    add32(p[4] * h >> 8, y), LD_DRAW, intptr_t(color));
    }
  }
  return w;
}

// MCX.EXE 2.99.7.2601 @ 0x00646e30 ?print@Font@@QAEXPADJPAU_pane@@@Z (Font::print)
void Font::print(const char* text, int32_t newColor, PANE* pane) {
  if (newColor != -1) color = uint32_t(newColor);
  if (text == nullptr) return;
  for (const auto* s = reinterpret_cast<const uint8_t*>(text); *s; ++s) x = add32(x, print(*s, pane));
}

// MCX.EXE 2.99.7.2601 @ 0x00646e70 ?print@Font@@QAEXJJPADJPAU_pane@@@Z (Font::print)
void Font::print(int32_t atX, int32_t atY, const char* text, int32_t newColor, PANE* pane) {
  x = atX;
  y = atY;
  if (pane != nullptr) print(text, newColor, pane);
}

// MCX.EXE 2.99.7.2601 @ 0x00646ea0 ?printToNewline@Font@@QAEJPADJPAU_pane@@@Z (Font::printToNewline)
int32_t Font::printToNewline(const char* text, int32_t newColor, PANE* pane) {
  int32_t count = 0;
  if (newColor != -1) color = uint32_t(newColor);
  if (text == nullptr) return 0;
  for (const auto* s = reinterpret_cast<const uint8_t*>(text); *s && *s != '\n'; ++s, ++count)
    x = add32(x, print(*s, pane));
  return count;
}

// MCX.EXE 2.99.7.2601 @ 0x00646ef0 ?printToNewline@Font@@QAEJJJPADJPAU_pane@@@Z (Font::printToNewline)
int32_t Font::printToNewline(int32_t atX, int32_t atY, const char* text, int32_t newColor, PANE* pane) {
  x = atX;
  y = atY;
  return pane != nullptr ? printToNewline(text, newColor, pane) : 0;
}
