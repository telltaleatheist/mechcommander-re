// FIX (A): GDI's palettes and DIB sections, stood in for (gui/gdi.h).
#include "gui/gdi.h"

#include <cstring>
#include <new>

namespace gdi {

Palette* CreatePalette(const LogPalette* logical) {
  if (!logical || logical->palNumEntries == 0 || logical->palNumEntries > 256) return nullptr;
  auto* p = new (std::nothrow) Palette;
  if (!p) return nullptr;
  p->count = logical->palNumEntries;
  p->entries.assign(logical->palPalEntry, logical->palPalEntry + p->count * 4);
  return p;
}

void DeleteObject(Palette* palette) { delete palette; }

Bitmap* CreateDIBSection(const BitmapInfo* info, uint8_t** bits) {
  if (bits) *bits = nullptr;
  if (!info || info->bmiHeader.biBitCount != 8 || info->bmiHeader.biWidth <= 0 || info->bmiHeader.biHeight == 0)
    return nullptr;
  const int64_t w = info->bmiHeader.biWidth;
  const int64_t h = info->bmiHeader.biHeight < 0 ? -int64_t(info->bmiHeader.biHeight) : info->bmiHeader.biHeight;
  if (w * h > 0x10000000) return nullptr;
  auto* b = new (std::nothrow) Bitmap;
  if (!b) return nullptr;
  b->width = int32_t(w);
  b->height = int32_t(h);
  b->pixels.assign(size_t(w) * size_t(h), 0);
  if (bits) *bits = b->pixels.data();
  return b;
}

void DeleteObject(Bitmap* bitmap) { delete bitmap; }

}  // namespace gdi
