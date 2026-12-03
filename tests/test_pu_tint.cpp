// A pop-up appearance's recolor table (docs/appearance.md, "A pop-up's tint"): fade table (index + 2 * haze levels), from a
// word nothing writes. A negative index draws with none, and so (FIX (A)) does one whose table would lie past the
// fade tables, a large index wrapping as the original's 32-bit sum does. Under the address sanitizer, every table
// given is read whole from tables made exactly as long as the palette says.
#include <cstdint>
#include <vector>

#include "Color/Color.h"
#include "check.h"
#include "sprite/puactor.h"

TEST(pu_recolor_table_stays_inside_the_fade_tables) {
  Palette* saved = gamePalette;
  alignas(Palette) static unsigned char store[sizeof(Palette)] = {};
  auto* p = reinterpret_cast<Palette*>(store);
  std::vector<uint8_t> tables(12 * 0x100);
  for (size_t i = 0; i < tables.size(); ++i) tables[i] = uint8_t(i >> 8);
  p->numBitmapHazeLevels = 4, p->numFadeTables = 12, p->fadeTables = tables.data();
  gamePalette = p;
  EXPECT(PUAppearance::recolorTable(-1) == nullptr);
  EXPECT(PUAppearance::recolorTable(-2) == nullptr);
  EXPECT(PUAppearance::recolorTable(0) == tables.data() + 8 * 0x100);
  EXPECT(PUAppearance::recolorTable(3) == tables.data() + 11 * 0x100);
  for (int32_t index : {4, 5, 1000, 0x3f800000, 0x00ffffff - 8}) {
    EXPECT(PUAppearance::recolorTable(index) == nullptr);
  }
  // 0x00fffff8 + 8 is 0x01000000, whose offset (times 256) wraps to 0: the first table, as the original's.
  EXPECT(PUAppearance::recolorTable(0x00fffff8) == tables.data());
  // 0x7fffffff + 8 times 256 wraps to 0x700: table 7.
  EXPECT(PUAppearance::recolorTable(0x7fffffff) == tables.data() + 7 * 0x100);
  int sum = 0;
  for (int32_t index = -3; index < 0x40; ++index) {
    if (const uint8_t* t = PUAppearance::recolorTable(index)) {
      for (int k = 0; k < 0x100; ++k) sum += t[k];
    }
  }
  EXPECT(sum > 0);
  gamePalette = saved;
}
