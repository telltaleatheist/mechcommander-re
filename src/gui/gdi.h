#pragma once
// FIX (A): docs/fixes.md (GDI).
#include <cstddef>
#include <cstdint>
#include <vector>

namespace gdi {

struct LogPalette {
  uint16_t palVersion;
  uint16_t palNumEntries;
  uint8_t palPalEntry[256 * 4];
};
static_assert(sizeof(LogPalette) == 0x404 && offsetof(LogPalette, palPalEntry) == 4);

struct Palette {
  uint16_t count = 0;
  std::vector<uint8_t> entries;
};
Palette* CreatePalette(const LogPalette* logical);
void DeleteObject(Palette* palette);

struct BitmapInfoHeader {
  uint32_t biSize;
  int32_t biWidth;
  int32_t biHeight;
  uint16_t biPlanes;
  uint16_t biBitCount;
  uint32_t biCompression;
  uint32_t biSizeImage;
  int32_t biXPelsPerMeter;
  int32_t biYPelsPerMeter;
  uint32_t biClrUsed;
  uint32_t biClrImportant;
};
struct BitmapInfo {
  BitmapInfoHeader bmiHeader;
  uint8_t bmiColors[256 * 4];
};
static_assert(sizeof(BitmapInfoHeader) == 0x28 && sizeof(BitmapInfo) == 0x428);

struct Bitmap {
  int32_t width = 0, height = 0;
  std::vector<uint8_t> pixels;
};
Bitmap* CreateDIBSection(const BitmapInfo* info, uint8_t** bits);
void DeleteObject(Bitmap* bitmap);

}  // namespace gdi
