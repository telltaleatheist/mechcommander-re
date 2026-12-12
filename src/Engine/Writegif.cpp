#include "Engine/Writegif.h"

#include <string>

#include "Color/Color.h"
#include "Lib/File.h"
#include "Lib/writefolder.h"

const uint8_t* shotScreenColors = nullptr;

namespace {

// FIX (A): docs/fixes.md (color).
uint8_t color(uint32_t i) {
  if (!gamePalette || !gamePalette->rgb || gamePalette->numColors <= 0 || i >= uint32_t(gamePalette->numColors) * 3)
    return 0;
  return gamePalette->rgb[i];
}

void header(uint8_t* h, uint8_t colorMapped, uint32_t width, uint32_t height) {
  h[0] = 0;
  h[1] = colorMapped;
  h[2] = colorMapped ? 1 : 2;
  h[3] = h[4] = 0;
  h[5] = 0;
  h[6] = colorMapped;
  h[7] = colorMapped ? 0x18 : 0;
  h[8] = h[9] = h[10] = h[11] = 0;
  h[12] = uint8_t(width), h[13] = uint8_t(width >> 8);
  h[14] = uint8_t(height), h[15] = uint8_t(height >> 8);
  h[16] = colorMapped ? 8 : 0x18;
  h[17] = 0x20;
}

}

// MCX.EXE 2.99.7.2601 @ 0x006b4fe0 ?writeTGA8Bit@@YAXPADPAEKK@Z (writeTGA8Bit)
// FIX (A): docs/fixes.md (writeTGA8Bit).
void writeTGA8Bit(const char* fname, const uint8_t* image, uint32_t width, uint32_t height) {
  File file;
  const std::string name = inWriteFolder(fname);
  if (file.create(name.c_str()) != 0) return;
  uint8_t h[18];
  header(h, 1, width, height);
  file.write(h, 18);
  for (uint32_t i = 0; i < 0x100; ++i) {
    if (shotScreenColors != nullptr) {
      file.writeByte(shotScreenColors[i * 4 + 2]);
      file.writeByte(shotScreenColors[i * 4 + 1]);
      file.writeByte(shotScreenColors[i * 4]);
      continue;
    }
    file.writeByte(uint8_t(color(i * 3 + 2) << 2));
    file.writeByte(uint8_t(color(i * 3 + 1) << 2));
    file.writeByte(uint8_t(color(i * 3) << 2));
  }
  for (int32_t y = int32_t(height); y > 0; --y)
    for (int32_t x = int32_t(width); x > 0; --x) file.writeByte(*image++);
  file.close();
}

// MCX.EXE 2.99.7.2601 @ 0x006b50d0 ?writeTGA@@YAXPADPAEKK@Z (writeTGA)
// FIX (A): docs/fixes.md (writeTGA).
void writeTGA(const char* fname, const uint8_t* image, uint32_t width, uint32_t height) {
  File file;
  const std::string name = inWriteFolder(fname);
  if (file.create(name.c_str()) != 0) return;
  uint8_t h[18];
  header(h, 0, width, height);
  file.write(h, 18);
  for (int32_t n = int32_t(width * height); n > 0; --n, ++image) {
    const uint32_t c = uint32_t(*image) * 3;
    file.writeByte(uint8_t(color(c + 2) << 2));
    file.writeByte(uint8_t(color(c + 1) << 2));
    file.writeByte(uint8_t(color(c) << 2));
  }
  file.close();
}
