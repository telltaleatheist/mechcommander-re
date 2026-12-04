#pragma once
// FIX (A): GDI's palettes and DIB sections, which the shell's palette helpers (Asystem.cpp, never called) made for
// the window's desktop in 256-color modes: stand-ins holding what Windows would have, so the helpers run as written.
// docs/gui.md, "The shell's palette helpers".
#include <cstddef>
#include <cstdint>
#include <vector>

namespace gdi {

// LOGPALETTE with 256 entries: each entry red, green, blue and its flags (PC_NOCOLLAPSE 4). The helpers take 0x408
// bytes for it (LOGPALETTE's size, with its one entry, and 256 more).
struct LogPalette {
  uint16_t palVersion;
  uint16_t palNumEntries;
  uint8_t palPalEntry[256 * 4];
};
static_assert(sizeof(LogPalette) == 0x404 && offsetof(LogPalette, palPalEntry) == 4);

// CreatePalette's palette: its entries as given.
struct Palette {
  uint16_t count = 0;
  std::vector<uint8_t> entries;  // count * 4 bytes
};
// CreatePalette: a palette of the entries (nullptr when there are none); DeleteObject frees it.
Palette* CreatePalette(const LogPalette* logical);
void DeleteObject(Palette* palette);

// BITMAPINFO with 256 colors (0x428 bytes).
struct BitmapInfoHeader {
  uint32_t biSize;
  int32_t biWidth;
  int32_t biHeight;  // negative: the top row first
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

// CreateDIBSection's bitmap: its 8-bit pixels, width by height bytes, cleared.
struct Bitmap {
  int32_t width = 0, height = 0;
  std::vector<uint8_t> pixels;
};
// CreateDIBSection (8 bits, uncompressed): a bitmap of the header's size, its pixels in bits; nullptr (and bits
// nullptr) for a size it can't make. DeleteObject frees it.
Bitmap* CreateDIBSection(const BitmapInfo* info, uint8_t** bits);
void DeleteObject(Bitmap* bitmap);

}  // namespace gdi
