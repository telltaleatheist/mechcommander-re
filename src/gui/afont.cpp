// The interface's fonts (the original's L:\mcx\gui\Afont.cpp): docs/gui.md.
#include "gui/afont.h"

#include <cstdio>
#include <cstring>

#include "Engine/font.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Vfx/vfx.h"
#include "gui/asystem.h"

GuiFonts guiFonts;

// <fontPath><name> read whole into guiHeap. -1: not found (and a message box); -2: empty; 3: no memory.
int32_t aFont::init(const char* fontName) {
  File file;
  if (data) destroy();
  char path[128];
  std::snprintf(path, sizeof path, "%s%s", fontPath, fontName);
  if (file.open(path, READ, 50) != 0) {
    char message[256];
    std::snprintf(message, sizeof message, "Unable to find '%s'", path);
    GeneralMsg(message);
    return -1;
  }
  const uint32_t size = file.fileSize();
  if (size == 0) return -2;
  data = static_cast<uint8_t*>(guiHeap->malloc(size));
  if (!data) return 3;
  file.read(data, int32_t(size));
  file.close();
  for (int32_t i = 0; i < 0x100; ++i) colors[i] = uint8_t(i);
  return 0;
}

void aFont::destroy() {
  if (data) {
    guiHeap->free(data);
    data = nullptr;
  }
}

int32_t aFont::load(const char* fontName) {
  destroy();
  return init(fontName);
}

int32_t aFont::height() {
  if (!data) return 0;
  return VFX_font_height(data);
}

int32_t aFont::width(const uint8_t* text) {
  if (!text || *text == 0 || !data) return 0;
  const int32_t n = int32_t(std::strlen(reinterpret_cast<const char*>(text)));
  int32_t w = 0;
  for (int32_t i = 0; i < n; ++i) w += VFX_character_width(data, text[i]);
  return w;
}

int32_t aFont::width(uint8_t character) {
  if (character == 0 || !data) return 0;
  return VFX_character_width(data, character);
}

int32_t aFont::writeChar(aFont* font, PANE* pane, int32_t x, int32_t y, uint8_t character) {
  if (!font || !font->data) return -3;
  if (character != 0) VFX_character_draw(pane, x, y, font->data, character, font->colors);
  return 0;
}

// With maxWidth (not -1), the text is cut from the end one character at a time until it fits, drawn, and put back.
int32_t aFont::writeString(aFont* font, PANE* pane, int32_t x, int32_t y, uint8_t* text, int32_t maxWidth) {
  if (!font || !font->data) return -3;
  if (text && *text != 0) {
    uint8_t saved = 0;
    int32_t n = maxWidth;
    if (maxWidth != -1) {
      n = int32_t(std::strlen(reinterpret_cast<char*>(text)));
      while (font->width(text) > maxWidth && n > 0) {
        text[n] = saved;
        saved = text[n - 1];
        --n;
        text[n] = 0;
      }
    }
    VFX_string_draw(pane, x, y, font->data, reinterpret_cast<const char*>(text), font->colors);
    if (maxWidth != -1) text[n] = saved;
  }
  return 0;
}

// The text up to its first newline (none: all of it); nothing when it starts with one.
int32_t aFont::writeStringToNewline(aFont* font, PANE* pane, int32_t x, int32_t y, uint8_t* text) {
  if (!font || !font->data) return -3;
  if (text && *text != 0) {
    uint8_t* newline = reinterpret_cast<uint8_t*>(std::strchr(reinterpret_cast<char*>(text), '\n'));
    if (newline != text) {
      if (newline) *newline = 0;
      VFX_string_draw(pane, x, y, font->data, reinterpret_cast<const char*>(text), font->colors);
      if (newline) *newline = '\n';
    }
  }
  return 0;
}

// How many characters of the text fit in maxWidth pixels. With wordWrap, whole words only: the length up to the
// last space that leaves the rest fitting, all of it when it fits, -1 when even the first word doesn't. The text is
// put back as it was.
int32_t aFont::charactersToWidth(uint8_t* text, int32_t maxWidth, int32_t wordWrap) {
  char* s = reinterpret_cast<char*>(text);
  if (wordWrap == 0) {
    uint8_t* end = text + std::strlen(s);
    uint8_t saved = 0;
    while (end > text && width(text) > maxWidth) {
      *end = saved;
      saved = end[-1];
      --end;
      *end = 0;
    }
    *end = saved;
    return int32_t(end - text);
  }
  if (width(text) <= maxWidth) return int32_t(std::strlen(s));
  char* space = std::strrchr(s, ' ');
  if (!space) return -1;
  *space = 0;
  while (width(text) > maxWidth) {
    char* before = std::strrchr(s, ' ');
    *space = ' ';
    if (!before) return -1;
    space = before;
    *space = 0;
  }
  const int32_t n = int32_t(std::strlen(s));
  *space = ' ';
  return n;
}

namespace {
// The 26 fonts in the order aSystem::start loads them: by size, then black, red, yellow, green, blue, grey, white,
// dim (and the two drop fonts, small only), each with its place in fonts[color][size].
struct FontSlot {
  aFont* GuiFonts::*font;
  const char* file;
  int32_t color, size;
};
constexpr FontSlot kLoadOrder[] = {
    {&GuiFonts::blackFont, "blkfnt.fnt", 0, 0},       {&GuiFonts::redFont, "red.fnt", 1, 0},
    {&GuiFonts::yellowFont, "yellow.fnt", 2, 0},      {&GuiFonts::greenFont, "green.fnt", 3, 0},
    {&GuiFonts::blueFont, "blue.fnt", 4, 0},          {&GuiFonts::greyFont, "gryfnt.fnt", 5, 0},
    {&GuiFonts::whiteFont, "white.fnt", 6, 0},        {&GuiFonts::dimFont, "dim.fnt", 7, 0},
    {&GuiFonts::yellowDropFont, "yelldrp.fnt", 8, 0}, {&GuiFonts::blueDropFont, "bluedrp.fnt", 9, 0},
    {&GuiFonts::medBlackFont, "blkfnt10.fnt", 0, 1},  {&GuiFonts::medRedFont, "red10.fnt", 1, 1},
    {&GuiFonts::medYellowFont, "yellow10.fnt", 2, 1}, {&GuiFonts::medGreenFont, "green10.fnt", 3, 1},
    {&GuiFonts::medBlueFont, "blue10.fnt", 4, 1},     {&GuiFonts::medGreyFont, "gryfnt10.fnt", 5, 1},
    {&GuiFonts::medWhiteFont, "white10.fnt", 6, 1},   {&GuiFonts::medDimFont, "dim10.fnt", 7, 1},
    {&GuiFonts::lgBlackFont, "blkfnt12.fnt", 0, 2},   {&GuiFonts::lgRedFont, "red12.fnt", 1, 2},
    {&GuiFonts::lgYellowFont, "yellow12.fnt", 2, 2},  {&GuiFonts::lgGreenFont, "green12.fnt", 3, 2},
    {&GuiFonts::lgBlueFont, "blue12.fnt", 4, 2},      {&GuiFonts::lgGreyFont, "gryfnt12.fnt", 5, 2},
    {&GuiFonts::lgWhiteFont, "white12.fnt", 6, 2},    {&GuiFonts::lgDimFont, "dim12.fnt", 7, 2},
};
// stop's order: black, grey, white, red, green, blue, yellow, dim, the drops; each size in turn.
constexpr aFont* GuiFonts::*kFreeOrder[] = {
    &GuiFonts::blackFont,     &GuiFonts::greyFont,       &GuiFonts::whiteFont,     &GuiFonts::redFont,
    &GuiFonts::greenFont,     &GuiFonts::blueFont,       &GuiFonts::yellowFont,    &GuiFonts::dimFont,
    &GuiFonts::yellowDropFont, &GuiFonts::blueDropFont,  &GuiFonts::medBlackFont,  &GuiFonts::medGreyFont,
    &GuiFonts::medWhiteFont,  &GuiFonts::medRedFont,     &GuiFonts::medGreenFont,  &GuiFonts::medBlueFont,
    &GuiFonts::medYellowFont, &GuiFonts::medDimFont,     &GuiFonts::lgBlackFont,   &GuiFonts::lgGreyFont,
    &GuiFonts::lgWhiteFont,   &GuiFonts::lgRedFont,      &GuiFonts::lgGreenFont,   &GuiFonts::lgBlueFont,
    &GuiFonts::lgYellowFont,  &GuiFonts::lgDimFont,
};
}  // namespace

// aSystem::start's fonts (0x006130c9 to 0x006136a8): each made and read (a missing file: a message, and the font
// stays empty), put in the table; the drops' medium slots after medDim; systemFont greyFont.
void loadGuiFonts() {
  for (const FontSlot& s : kLoadOrder) {
    aFont* f = new aFont;
    guiFonts.*s.font = f;
    f->init(s.file);
    guiFonts.fonts[s.color][s.size] = f;
    if (s.font == &GuiFonts::medDimFont) {
      guiFonts.fonts[8][1] = guiFonts.yellowDropFont;
      guiFonts.fonts[9][1] = guiFonts.blueDropFont;
    }
  }
  guiFonts.systemFont = guiFonts.greyFont;
}

// aSystem::stop's (0x00613daa to 0x0061426d): each destroyed, deleted, its global cleared (systemFont with grey).
// The table keeps the freed pointers (quirk, kept).
void freeGuiFonts() {
  for (aFont* GuiFonts::*m : kFreeOrder) {
    if (aFont* f = guiFonts.*m) {
      f->destroy();
      delete f;
    }
    guiFonts.*m = nullptr;
    if (m == &GuiFonts::greyFont) guiFonts.systemFont = nullptr;
  }
}
