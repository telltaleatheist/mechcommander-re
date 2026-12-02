// The blend table for alpha sprites (the original's L:\mcx\Vfx\AlphaPalette.cpp): AlphaPal.ini read into AlphaTable.
// docs/sprites.md.
#include <cstdio>
#include <cstring>

#include "Lib/File.h"
#include "Lib/aError.h"
#include "Vfx/sprites.h"
#include "crt/ftol.h"

// MCX.EXE 2.99.7.2601 @ 0x007f09d0 ?AlphaTable@@3PADA (AlphaTable)
uint8_t AlphaTable[ALPHA_COLORS * 256];
// MCX.EXE 2.99.7.2601 @ 0x008021d0 ?SpecialColor@@3PADA (SpecialColor)
uint8_t SpecialColor[ALPHA_COLORS];

namespace {
// One line of AlphaPal.ini: the source color (R, G, B, 0 to 255) and the source and destination alphas.
struct AlphaEntry {
  float r, g, b, source, destination;
};
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006b51b0 ?InitAlphaLookup@@YAXPAUVFX_RGB@@@Z (InitAlphaLookup)
// Each listed color's row: for each screen color j from 10 to 245, the palette color nearest
// screen * destination + source color * source alpha; or, when both alphas are 0, 255 * screen / (255 - source
// color) (a "light"). Screen colors 0 to 9 and 246 to 255 become 255. Rows 0 and 255 leave the screen as it is; a
// color not listed becomes itself. `palette` is in 6-bit steps.
void InitAlphaLookup(VFX_RGB* palette) {
  AlphaEntry entries[ALPHA_COLORS] = {};
  std::memset(SpecialColor, 0, sizeof SpecialColor);
  File file;  // the original's comes from File's own heap, as Color.cpp's do
  const int32_t result = file.open("AlphaPal.ini", READ, 50);
  Assert(result == 0, uint32_t(result), "Could not open alphapal.ini", nullptr);
  int32_t lineNumber = 0;
  char message[256];
  while (!file.eof()) {
    char line[256];
    file.readLine(reinterpret_cast<uint8_t*>(line), 0x100);
    ++lineNumber;
    if (line[0] == '#' || line[0] == ';' || line[0] == '\n' || line[0] == 0) continue;
    int index;
    if (std::sscanf(line, "%d", &index) == -1) break;
    if (index < 0 || index >= ALPHA_COLORS) {
      std::snprintf(message, sizeof message, "Invalid index field in AlphaPal.ini, line %d", lineNumber);
      Fatal(0, message, nullptr);
      continue;  // FIX (A): the original goes on to write the line's entry outside the tables
    }
    SpecialColor[index] = 1;
    AlphaEntry& e = entries[index];
    int again;
    if (std::sscanf(line, "%d %f %f %f %f %f", &again, &e.r, &e.g, &e.b, &e.source, &e.destination) == -1) {
      std::snprintf(message, sizeof message, "Invalid data in AlphaPal.ini, line %d", lineNumber);
      Fatal(0, message, nullptr);
    }
    if (e.source == 0.0 && e.destination == 0.0 && (e.r == 255.0f || e.g == 255.0f || e.b == 255.0f)) {
      std::snprintf(message, sizeof message, "Source color cannot be 255 in Alphapal.ini!, line %d", lineNumber);
      Fatal(0, message, nullptr);
    }
  }
  file.close();

  uint8_t* out = AlphaTable;
  for (int32_t i = 0; i < ALPHA_COLORS; ++i) {
    const AlphaEntry& e = entries[i];
    for (int32_t j = 0; j < 256; ++j, ++out) {
      if (i == 0xff || i == 0) {
        *out = uint8_t(j);
      } else if (!SpecialColor[i]) {
        *out = uint8_t(i);
      } else if (j < 10 || j > 0xf5) {
        *out = 0xff;
      } else {
        const VFX_RGB& c = palette[j];
        int32_t rgb[3];
        const float source[3] = {e.r, e.g, e.b};
        const uint8_t screen[3] = {c.r, c.g, c.b};
        for (int k = 0; k < 3; ++k) {
          const double s = double(int32_t(screen[k]) * 4);
          // The x87 at the original's 53 bits: the products are exact, the sum and the quotient round to doubles.
          const double v = (e.source == 0.0 && e.destination == 0.0)
                               ? s * 255.0 / (255.0 - double(source[k]))
                               : s * double(e.destination) + double(source[k]) * double(e.source);
          int32_t n = crt_ftol(v);
          n = n < 0 ? 0 : n > 0xff ? 0xff : n;
          rgb[k] = n >> 2;
        }
        *out = FindClosest(palette, rgb[0], rgb[1], rgb[2]);
      }
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006b55d0 ?FindClosest@@YAEPAUVFX_RGB@@HHH@Z (FindClosest)
// The palette color from 10 to 245 nearest (r, g, b), weighing red 39, green 51 and blue 10; the first of equals.
uint8_t FindClosest(VFX_RGB* palette, int r, int g, int b) {
  int32_t best = 0xfd02ff;
  uint8_t found = 10;
  for (int32_t i = 10; i < 0xf6; ++i) {
    const int32_t dr = r - palette[i].r, dg = g - palette[i].g, db = b - palette[i].b;
    const int32_t d = int32_t(uint32_t(dg * dg) * 51u + uint32_t(db * db) * 10u + uint32_t(dr * dr) * 39u);
    if (best > d) {
      best = d;
      found = uint8_t(i);
      if (d == 0) break;
    }
  }
  return found;
}
