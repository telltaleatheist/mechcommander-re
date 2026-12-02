#pragma once
// The interface's fonts (the original's L:\mcx\gui\Afont.cpp): VFX bitmap fonts, data\fonts\<name>.fnt read whole.
// docs/gui.md.
#include <cstdint>

struct PANE;

class aFont {
 public:
  uint8_t* data = nullptr;  // +0x00 the file, from guiHeap
  uint8_t colors[256] = {};  // +0x04 the translation table VFX draws through: each color to itself

  // MCX.EXE 2.99.7.2601 @ 0x0060a970 ??0aFont@@QAE@XZ (aFont::aFont)
  aFont() = default;
  // MCX.EXE 2.99.7.2601 @ 0x0060a980 ??1aFont@@QAE@XZ (aFont::~aFont)
  // Does nothing: destroy frees the file.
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
  // The three writers test for no font at all (this null; -3), which a member function can't in C++: they take the
  // font first (aFont::writeString(font, ...)).
  // MCX.EXE 2.99.7.2601 @ 0x0060aba0 ?writeChar@aFont@@QAEJPAU_pane@@JJE@Z (aFont::writeChar)
  static int32_t writeChar(aFont* font, PANE* pane, int32_t x, int32_t y, uint8_t character);
  // MCX.EXE 2.99.7.2601 @ 0x0060abf0 ?writeString@aFont@@QAEJPAU_pane@@JJPAEJ@Z (aFont::writeString)
  static int32_t writeString(aFont* font, PANE* pane, int32_t x, int32_t y, uint8_t* text, int32_t maxWidth = -1);
  // MCX.EXE 2.99.7.2601 @ 0x0060aca0 ?writeStringToNewline@aFont@@QAEJPAU_pane@@JJPAE@Z (aFont::writeStringToNewline)
  static int32_t writeStringToNewline(aFont* font, PANE* pane, int32_t x, int32_t y, uint8_t* text);
  // MCX.EXE 2.99.7.2601 @ 0x0060ad20 ?charactersToWidth@aFont@@QAEJPAEJH@Z (aFont::charactersToWidth)
  int32_t charactersToWidth(uint8_t* text, int32_t maxWidth, int32_t wordWrap);
};

// The 26 fonts aSystem::start loads (each from guiHeap's neighbor, the program's heap: `new`), by color and size.
struct GuiFonts {
  aFont* systemFont = nullptr;     // 0x007ab16c greyFont
  aFont* blackFont = nullptr;      // 0x007ab170 blkfnt.fnt
  aFont* greyFont = nullptr;       // 0x007ab174 gryfnt.fnt
  aFont* whiteFont = nullptr;      // 0x007ab178 white.fnt
  aFont* redFont = nullptr;        // 0x007ab17c red.fnt
  aFont* greenFont = nullptr;      // 0x007ab180 green.fnt
  aFont* dimFont = nullptr;        // 0x007ab184 dim.fnt
  aFont* blueFont = nullptr;       // 0x007ab188 blue.fnt
  aFont* yellowFont = nullptr;     // 0x007ab18c yellow.fnt
  aFont* yellowDropFont = nullptr; // 0x007ab190 yelldrp.fnt
  aFont* blueDropFont = nullptr;   // 0x007ab194 bluedrp.fnt
  aFont* medBlackFont = nullptr;   // 0x007ab198 blkfnt10.fnt
  aFont* medGreyFont = nullptr;    // 0x007ab19c gryfnt10.fnt
  aFont* medWhiteFont = nullptr;   // 0x007ab1a0 white10.fnt
  aFont* medRedFont = nullptr;     // 0x007ab1a4 red10.fnt
  aFont* medGreenFont = nullptr;   // 0x007ab1a8 green10.fnt
  aFont* medDimFont = nullptr;     // 0x007ab1ac dim10.fnt
  aFont* medBlueFont = nullptr;    // 0x007ab1b0 blue10.fnt
  aFont* medYellowFont = nullptr;  // 0x007ab1b4 yellow10.fnt
  aFont* lgBlackFont = nullptr;    // 0x007ab1b8 blkfnt12.fnt
  aFont* lgGreyFont = nullptr;     // 0x007ab1bc gryfnt12.fnt
  aFont* lgWhiteFont = nullptr;    // 0x007ab1c0 white12.fnt
  aFont* lgRedFont = nullptr;      // 0x007ab1c4 red12.fnt
  aFont* lgGreenFont = nullptr;    // 0x007ab1c8 green12.fnt
  aFont* lgDimFont = nullptr;      // 0x007ab1cc dim12.fnt
  aFont* lgBlueFont = nullptr;     // 0x007ab1d0 blue12.fnt
  aFont* lgYellowFont = nullptr;   // 0x007ab1d4 yellow12.fnt
  // 0x007aadf8 fonts[color][size]: black, red, yellow, green, blue, grey, white, dim, yellowDrop, blueDrop by small,
  // medium, large. The drop fonts have one size, put in small and medium; their large stays empty. stop leaves the
  // table as it was (pointers to the freed fonts); a start fills it again.
  aFont* fonts[10][3] = {};
};
extern GuiFonts guiFonts;

// aSystem::start's and stop's font sections, in their orders (gui/afont.cpp).
void loadGuiFonts();
void freeGuiFonts();
