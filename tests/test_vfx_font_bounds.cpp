// Text drawing stays inside the font and the string (docs/fonts.md, FIX (A) and FIX (bug)). Each buffer is its own
// allocation of exactly its size, so under the address sanitizer a read past one fails the run.
#include <climits>
#include <cstdint>
#include <iterator>
#include <cstring>
#include <memory>
#include <vector>

#include "Vfx/vfx.h"
#include "check.h"

namespace {

constexpr int32_t kCount = 140, kWidth = 3, kRows = 4;
constexpr uint32_t kTableEnd = 0x10 + kCount * 4;          // 576, where the characters start
constexpr uint32_t kGlyph = 4 + kWidth * kRows;            // 16 bytes each
constexpr uint32_t kSize = kTableEnd + kCount * kGlyph;   // 2816

void put32(uint8_t* p, uint32_t v) { std::memcpy(p, &v, 4); }

// A font of 140 offsets, as BLUE12 and the DIM fonts are: characters 140 on read their "offsets" from the first
// characters' pixels. Character k is 3 by 4 pixels of color k + 1 (character 0's hold the offsets below).
std::unique_ptr<uint8_t[]> makeFont() {
  std::unique_ptr<uint8_t[]> f(new uint8_t[kSize]);
  std::memset(f.get(), 0, kSize);
  put32(f.get(), 0x2e31);
  put32(f.get() + 4, kCount);
  put32(f.get() + 8, kRows);
  for (uint32_t k = 0; k < uint32_t(kCount); ++k) {
    const uint32_t at = kTableEnd + k * kGlyph;
    put32(f.get() + 0x10 + k * 4, at);
    put32(f.get() + at, kWidth);
    std::memset(f.get() + at + 4, int(k + 1), kWidth * kRows);
  }
  // Character 0's pixels (bytes 580 to 591) are where characters 141 to 143 find their offsets: one before the
  // font (as the shipped fonts' 0xffffffff), one at character 1 (inside: a width, nothing drawn), one far past.
  put32(f.get() + 0x10 + 141 * 4, 0xffffffffu);
  put32(f.get() + 0x10 + 142 * 4, kTableEnd + kGlyph);
  put32(f.get() + 0x10 + 143 * 4, 0x60000);
  return f;
}

struct Screen {
  static constexpr int32_t W = 40, H = 12;
  std::unique_ptr<uint8_t[]> buffer{new uint8_t[W * H]};
  WINDOW window{buffer.get(), W - 1, H - 1, nullptr, nullptr};
  PANE pane{&window, 0, 0, W - 1, H - 1};
  Screen() { std::memset(buffer.get(), 0xee, W * H); }
  bool untouched() const {
    for (int32_t i = 0; i < W * H; ++i)
      if (buffer[i] != 0xee) return false;
    return true;
  }
};

}  // namespace

// Every character number, the table's 140 and the 116 past it, and some far out: those in the table draw; past it
// nothing is drawn, and the width is the one its offset finds inside the font, or 0.
TEST(vfx_font_characters_stay_in_the_font) {
  auto font = makeFont();
  for (int32_t c = 0; c < kCount; ++c) {
    Screen s;
    EXPECT(VFX_character_width(font.get(), c) == kWidth);
    EXPECT(VFX_character_draw(&s.pane, 1, 1, font.get(), c, nullptr) == kWidth);
    EXPECT(s.buffer[1 * Screen::W + 1] == font[kTableEnd + uint32_t(c) * kGlyph + 4]);  // its first pixel
    EXPECT(VFX_character_draw(&s.pane, -2, -3, font.get(), c, nullptr) == kWidth);  // cut at the corner
  }
  const int32_t far[] = {256, 769, 1000, 1 << 20, 0x7fffffff, -1, -140, INT32_MIN};
  std::vector<int32_t> past;
  for (int32_t c = kCount; c < 256; ++c) past.push_back(c);
  past.insert(past.end(), std::begin(far), std::end(far));
  for (int32_t c : past) {
    Screen s;
    const int32_t w = VFX_character_width(font.get(), c);
    EXPECT(VFX_character_draw(&s.pane, 1, 1, font.get(), c, nullptr) == w);
    EXPECT(s.untouched());
  }
  EXPECT(VFX_character_width(font.get(), 141) == 0);       // before the font
  EXPECT(VFX_character_width(font.get(), 142) == kWidth);  // character 1's width, read inside
  EXPECT(VFX_character_width(font.get(), 143) == 0);       // far past
  EXPECT(VFX_character_width(font.get(), 1000) == 0);
  // A string of them: the ones in the table drawn, the others step on by their width or not at all.
  Screen s;
  const char text[] = {'\x01', '\x8e', '\x8f', '\x02', '\xff', '\0'};
  EXPECT(VFX_string_draw(&s.pane, 0, 0, font.get(), text, nullptr) == 0);
  EXPECT(s.buffer[0] == 2 && s.buffer[3] == 0xee && s.buffer[6] == 3);  // 142 stepped on by 3, nothing drawn
}

// An empty string draws character 0 and stops: the byte after its end is never read.
TEST(vfx_font_empty_string_stops) {
  auto font = makeFont();
  Screen s;
  std::unique_ptr<char[]> empty(new char[1]{'\0'});
  EXPECT(VFX_string_draw(&s.pane, 2, 1, font.get(), empty.get(), nullptr) == kWidth);
  EXPECT(s.buffer[1 * Screen::W + 2] == font[kTableEnd + 4]);  // character 0's first pixel
  EXPECT(s.buffer[1 * Screen::W + 2 + kWidth] == 0xee);
  std::unique_ptr<char[]> one(new char[2]{'\x05', '\0'});
  EXPECT(VFX_string_draw(&s.pane, 0, 6, font.get(), one.get(), nullptr) == kWidth);
  EXPECT(s.buffer[6 * Screen::W] == 6);
}
