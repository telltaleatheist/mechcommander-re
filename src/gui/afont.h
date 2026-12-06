#pragma once
#include <cstdint>

struct PANE;

class aFont {
 public:
  uint8_t* data = nullptr;  // +0x00
  uint8_t colors[256] = {};  // +0x04

  // MCX.EXE 2.99.7.2601 @ 0x0060a970 ??0aFont@@QAE@XZ (aFont::aFont)
  aFont() = default;
  // MCX.EXE 2.99.7.2601 @ 0x0060a980 ??1aFont@@QAE@XZ (aFont::~aFont)
  ~aFont() = default;

  // MCX.EXE 2.99.7.2601 @ 0x0060a990 ?init@aFont@@QAEJPAD@Z (aFont::init)
  int32_t init(const char* fontName);
  // MCX.EXE 2.99.7.2601 @ 0x0060aaa0 ?destroy@aFont@@QAEXXZ (aFont::destroy)
  void destroy();
  // MCX.EXE 2.99.7.2601 @ 0x0060aac0 ?load@aFont@@QAEJPAD@Z (aFont::load)
  int32_t load(const char* fontName);
  // MCX.EXE 2.99.7.2601 @ 0x0060aae0 ?height@aFont@@QAEJXZ (aFont::height)
  int32_t height();
  // MCX.EXE 2.99.7.2601 @ 0x0060ab00 ?width@aFont@@QAEJPAE@Z (aFont::width)
  int32_t width(const uint8_t* text);
  // MCX.EXE 2.99.7.2601 @ 0x0060ab70 ?width@aFont@@QAEJE@Z (aFont::width)
  int32_t width(uint8_t character);
  // MCX.EXE 2.99.7.2601 @ 0x0060aba0 ?writeChar@aFont@@QAEJPAU_pane@@JJE@Z (aFont::writeChar)
  static int32_t writeChar(aFont* font, PANE* pane, int32_t x, int32_t y, uint8_t character);
  // MCX.EXE 2.99.7.2601 @ 0x0060abf0 ?writeString@aFont@@QAEJPAU_pane@@JJPAEJ@Z (aFont::writeString)
  static int32_t writeString(aFont* font, PANE* pane, int32_t x, int32_t y, uint8_t* text, int32_t maxWidth = -1);
  // MCX.EXE 2.99.7.2601 @ 0x0060aca0 ?writeStringToNewline@aFont@@QAEJPAU_pane@@JJPAE@Z (aFont::writeStringToNewline)
  static int32_t writeStringToNewline(aFont* font, PANE* pane, int32_t x, int32_t y, uint8_t* text);
  // MCX.EXE 2.99.7.2601 @ 0x0060ad20 ?charactersToWidth@aFont@@QAEJPAEJH@Z (aFont::charactersToWidth)
  int32_t charactersToWidth(uint8_t* text, int32_t maxWidth, int32_t wordWrap);
};

struct GuiFonts {
  aFont* systemFont = nullptr;     // 0x007ab16c
  aFont* blackFont = nullptr;      // 0x007ab170
  aFont* greyFont = nullptr;       // 0x007ab174
  aFont* whiteFont = nullptr;      // 0x007ab178
  aFont* redFont = nullptr;        // 0x007ab17c
  aFont* greenFont = nullptr;      // 0x007ab180
  aFont* dimFont = nullptr;        // 0x007ab184
  aFont* blueFont = nullptr;       // 0x007ab188
  aFont* yellowFont = nullptr;     // 0x007ab18c
  aFont* yellowDropFont = nullptr; // 0x007ab190
  aFont* blueDropFont = nullptr;   // 0x007ab194
  aFont* medBlackFont = nullptr;   // 0x007ab198
  aFont* medGreyFont = nullptr;    // 0x007ab19c
  aFont* medWhiteFont = nullptr;   // 0x007ab1a0
  aFont* medRedFont = nullptr;     // 0x007ab1a4
  aFont* medGreenFont = nullptr;   // 0x007ab1a8
  aFont* medDimFont = nullptr;     // 0x007ab1ac
  aFont* medBlueFont = nullptr;    // 0x007ab1b0
  aFont* medYellowFont = nullptr;  // 0x007ab1b4
  aFont* lgBlackFont = nullptr;    // 0x007ab1b8
  aFont* lgGreyFont = nullptr;     // 0x007ab1bc
  aFont* lgWhiteFont = nullptr;    // 0x007ab1c0
  aFont* lgRedFont = nullptr;      // 0x007ab1c4
  aFont* lgGreenFont = nullptr;    // 0x007ab1c8
  aFont* lgDimFont = nullptr;      // 0x007ab1cc
  aFont* lgBlueFont = nullptr;     // 0x007ab1d0
  aFont* lgYellowFont = nullptr;   // 0x007ab1d4
  // fonts 0x007aadf8
  aFont* fonts[10][3] = {};
};
extern GuiFonts guiFonts;

void loadGuiFonts();
void freeGuiFonts();
