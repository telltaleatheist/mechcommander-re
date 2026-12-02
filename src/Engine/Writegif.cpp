// The screenshot writers (docs/pictures.md): the screen's pixels as a TGA through the game's File, its colors from
// gamePalette (6 bits each, taken to 8 by a shift).
#include "Engine/Writegif.h"

#include <string>

#include "Color/Color.h"
#include "Lib/File.h"
#include "Lib/writefolder.h"

namespace {

// A byte of gamePalette's colors. FIX (A): past its colors (or with no palette) 0; the original reads what follows.
uint8_t color(uint32_t i) {
  if (!gamePalette || !gamePalette->rgb || gamePalette->numColors <= 0 || i >= uint32_t(gamePalette->numColors) * 3)
    return 0;
  return gamePalette->rgb[i];
}

void header(uint8_t* h, uint8_t colorMapped, uint32_t width, uint32_t height) {
  h[0] = 0;                                     // no image ID
  h[1] = colorMapped;                           // a color map
  h[2] = colorMapped ? 1 : 2;                   // color-mapped or true-color, not packed
  h[3] = h[4] = 0;                              // the map's first entry
  h[5] = 0;                                     // its length: 256 or none
  h[6] = colorMapped;
  h[7] = colorMapped ? 0x18 : 0;                // its entries' bits
  h[8] = h[9] = h[10] = h[11] = 0;              // the origin
  h[12] = uint8_t(width), h[13] = uint8_t(width >> 8);
  h[14] = uint8_t(height), h[15] = uint8_t(height >> 8);
  h[16] = colorMapped ? 8 : 0x18;               // bits a pixel
  h[17] = 0x20;                                 // rows top first
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006b4fe0 ?writeTGA8Bit@@YAXPADPAEKK@Z (writeTGA8Bit)
// A color-mapped TGA: the 18-byte head, gamePalette's 256 colors (blue, green, red), then the pixels a row at a
// time. FIX (A): the file goes in the player's write folder (Lib/writefolder.h), not the game's.
void writeTGA8Bit(const char* fname, const uint8_t* image, uint32_t width, uint32_t height) {
  File file;
  const std::string name = inWriteFolder(fname);
  if (file.create(name.c_str()) != 0) return;
  uint8_t h[18];
  header(h, 1, width, height);
  file.write(h, 18);
  for (uint32_t i = 0; i < 0x100; ++i) {
    file.writeByte(uint8_t(color(i * 3 + 2) << 2));
    file.writeByte(uint8_t(color(i * 3 + 1) << 2));
    file.writeByte(uint8_t(color(i * 3) << 2));
  }
  for (int32_t y = int32_t(height); y > 0; --y)
    for (int32_t x = int32_t(width); x > 0; --x) file.writeByte(*image++);
  file.close();
}

// MCX.EXE 2.99.7.2601 @ 0x006b50d0 ?writeTGA@@YAXPADPAEKK@Z (writeTGA)
// Never called; preserved. A true-color TGA: the head, then each pixel's color from gamePalette (blue, green, red).
// FIX (A): the file goes in the player's write folder.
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
