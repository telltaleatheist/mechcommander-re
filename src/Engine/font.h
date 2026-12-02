#pragma once
// The game's line font (the original's L:\mcx\Engine\font.cpp): letters drawn as lines, from data\fonts\<name>.bin.
// docs/fonts.md.
#include <cstdint>

struct PANE;

class Font {
 public:
  int32_t x = 0;                  // +0x00 where the next letter goes
  int32_t y = 0;                  // +0x04
  uint32_t color = 0;             // +0x08
  uint8_t height = 0;             // +0x0c the tallest letter's
  float scale = 0.0f;             // +0x10
  int32_t field14 = 0;            // +0x14 set to 0, never read
  int32_t scaled = 0;             // +0x18 the sizes are multiplied by scale
  uint8_t* data = nullptr;        // +0x1c the file, from systemHeap
  const uint8_t* letters[256] = {};  // +0x20 each letter's place in it once found; NOT_LOOKED_UP until then

  // MCX.EXE 2.99.7.2601 @ 0x00646960 ?init@Font@@QAEJPAD@Z (Font::init)
  int32_t init(const char* fontName);
  // MCX.EXE 2.99.7.2601 @ 0x00646a70 ?find@Font@@QAEPAEE@Z (Font::find)
  const uint8_t* find(uint8_t letter);
  // MCX.EXE 2.99.7.2601 @ 0x00646ad0 ?findLetter@Font@@QAEPAEE@Z (Font::findLetter)
  const uint8_t* findLetter(uint8_t letter);
  // MCX.EXE 2.99.7.2601 @ 0x00646b00 ?printWidth@Font@@QAEJE@Z (Font::printWidth)
  int32_t printWidth(uint8_t letter);
  // MCX.EXE 2.99.7.2601 @ 0x00646b60 ?printWidth@Font@@QAEJPADH@Z (Font::printWidth)
  int32_t printWidth(const char* text, int32_t multiline);
  // MCX.EXE 2.99.7.2601 @ 0x00646c30 ?print@Font@@QAEJEPAU_pane@@@Z (Font::print)
  int32_t print(uint8_t letter, PANE* pane);
  // MCX.EXE 2.99.7.2601 @ 0x00646e30 ?print@Font@@QAEXPADJPAU_pane@@@Z (Font::print)
  void print(const char* text, int32_t newColor, PANE* pane);
  // MCX.EXE 2.99.7.2601 @ 0x00646e70 ?print@Font@@QAEXJJPADJPAU_pane@@@Z (Font::print)
  void print(int32_t atX, int32_t atY, const char* text, int32_t newColor, PANE* pane);
  // MCX.EXE 2.99.7.2601 @ 0x00646ea0 ?printToNewline@Font@@QAEJPADJPAU_pane@@@Z (Font::printToNewline)
  int32_t printToNewline(const char* text, int32_t newColor, PANE* pane);
  // MCX.EXE 2.99.7.2601 @ 0x00646ef0 ?printToNewline@Font@@QAEJJJPADJPAU_pane@@@Z (Font::printToNewline)
  int32_t printToNewline(int32_t atX, int32_t atY, const char* text, int32_t newColor, PANE* pane);

  // The marker for a letter not looked up yet (the original's -1).
  static const uint8_t* const NOT_LOOKED_UP;

 protected:
  // MCX.EXE 2.99.7.2601 @ 0x00646bf0 ?getHeight@Font@@IAEEXZ (Font::getHeight)
  uint8_t getHeight();
};

constexpr int32_t NO_RAM_FOR_FONT = -0x33340000;

extern char fontPath[80];  // 0x007aaeec
