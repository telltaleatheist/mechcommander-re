#include "gui/smuti.h"

#include <cstdlib>

#include "Lib/File.h"
#include "Lib/aError.h"

namespace {
uint8_t lower(uint8_t c) { return (c >= 'A' && c <= 'Z') ? uint8_t(c + 0x20) : c; }
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00728e10 SMUTI::init
int32_t SMUTI::init(const char* fileName, aPort* target, int32_t w) {
  File* file = new File;
  const uint32_t opened = uint32_t(file->open(fileName, READ, 0x32));
  Assert(opened == 0, opened, "Could not open SMUTI file", nullptr);
  const uint32_t size = file->getLength();
  uint8_t* text = new uint8_t[size + 1];
  file->read(text, int32_t(size));
  // FIX (A): docs/fixes.md (SMUTI::init): 0x00728e84 writes the terminator at size - 2, before the buffer for a file under 2 bytes.
  if (size >= 2)
    text[size - 2] = 0;
  else
    text[size] = 0;
  file->close();
  delete file;
  const int32_t result = process(text, target, w, 0);
  delete[] text;
  return result;
}

// MCX.EXE 2.99.7.2601 @ 0x00728ed0 SMUTI::process
int32_t SMUTI::process(uint8_t* text, aPort* target, int32_t w, int32_t atY) {
  uint8_t* rd = text;
  uint8_t* cur = text;
  uint8_t* pct = text;
  uint8_t chr = 0;
  uint8_t local[0x54];
  int32_t count = 0;
  int32_t span = 0;
  if (target != nullptr) w = target->width();
  font = guiFonts.greenFont;
  width = w;
  port = target;
  x = 0;
  y = atY;
  baseX = 0;
  sizeIndex = 0;
  colorIndex = 3;
  length = 0;
  centered = 0;
  const auto put = [this](int32_t at, uint8_t v) {
    if (uint32_t(at) < sizeof line) line[at] = v;
  };
  const auto pick = [this](int32_t color, int32_t size) {
    // FIX (A): docs/fixes.md (SMUTI::process): the color digit indexes the fonts table (0x007aadf8, 10 colors by 3 sizes) unchecked.
    if (color >= 0 && color < 10 && size >= 0 && size < 3 && guiFonts.fonts[color][size] != nullptr)
      font = guiFonts.fonts[color][size];
  };
loop:
  cur = rd++;
  chr = *cur;
  if (chr == 0) goto end;
  centered = 0;
  if (chr == '%') {
    pct = cur;
    goto percent;
  }
  if (chr > 0x1f) {
    checkWrap(chr);
    put(length, chr);
    put(length + 1, 0);
    ++length;
    x += font->width(chr);
  }
  goto loop;
percent:
  cur = pct + 1;
  if (*cur == 0) goto end;
  switch (lower(*cur)) {
    case '%':
      chr = *cur;
      checkWrap(chr);
      put(length, chr);
      break;
    default:
      checkWrap('%');
      put(length, '%');
      ++length;
      x += font->width(uint8_t('%'));
      chr = *cur;
      checkWrap(chr);
      put(length, chr);
      break;
    case 'c':
      centered = 1;
      span = 0;
      if (x > 0) {
        x = 0;
        y += font->height();
      }
      cur = pct + 2;
      chr = *cur;
      count = 0;
      while (chr != '%' && chr != 0 && count != 0x50) {
        const int32_t cw = font->width(chr);
        local[count++] = chr;
        span += cw;
        if (width <= span) break;
        ++cur;
        chr = *cur;
      }
      pct = cur;
      if (width < span) {
        local[count] = 0;
        if (count > 0) *cur = local[count - 1];
        if (port != nullptr) aFont::writeString(font, port->frame(), 0, y, local, -1);
        x = 0;
        y += font->height();
        chr = *cur;
        if (chr != '%') {
          if (port != nullptr) aFont::writeChar(font, port->frame(), 0, y, chr);
          x = font->width(chr);
          goto letter;
        }
        goto percent;
      }
      local[count] = 0;
      x = (width - span) / 2;
      if (port != nullptr) aFont::writeString(font, port->frame(), x, y, local, -1);
      x = font->width(local) + x;
      if (*cur != '%') goto letter;
      pct = cur;
      goto percent;
    case 'f':
      cur = pct + 2;
      if (*cur != 0) {
        switch (lower(*cur)) {
          case 'c':
            cur = pct + 3;
            chr = *cur;
            if (chr == 0) goto end;
            if (port != nullptr && line[0] != 0) {
              put(length, 0);
              aFont::writeString(font, port->frame(), baseX, y, line, -1);
              baseX += x;
              x = 0;
              length = 0;
            }
            colorIndex = int32_t(chr) - 0x30;
            pick(colorIndex, sizeIndex);
            break;
          case 'l':
            sizeIndex = 2;
            pick(colorIndex, 2);
            break;
          case 'm':
            sizeIndex = 1;
            pick(colorIndex, 1);
            break;
          case 's':
            sizeIndex = 0;
            pick(colorIndex, 0);
            break;
          default: break;
        }
      } else {
        goto end;
      }
      rd = cur + 1;
      goto loop;
    case 'n':
      put(length, 0);
      if (port != nullptr && line[0] != 0) aFont::writeString(font, port->frame(), baseX, y, line, -1);
      baseX = 0;
      x = 0;
      {
        const int32_t h = font->height();
        length = 0;
        y += h + 1;
      }
      rd = cur + 1;
      goto loop;
    case 't': {
      uint32_t amount = 0;
      cur = pct + 2;
      chr = *cur;
      while (chr > 0x2f && chr < 0x3a && chr != 0) {
        amount = amount == 0 ? uint32_t(chr - 0x30) : uint32_t(chr - 0x30) + amount * 10;
        ++cur;
        chr = *cur;
      }
      --cur;
      const int32_t before = x;
      x = before + int32_t(amount);
      baseX += int32_t(amount);
      if (width <= before + int32_t(amount)) checkWrap(*cur);
      rd = cur + 1;
      goto loop;
    }
  }
  ++length;
  x += font->width(chr);
  rd = cur + 1;
  goto loop;
letter:
  // FIX (A): docs/fixes.md (SMUTI::process): after a %c line the original goes on reading past the string's end when the letter is the terminator.
  if (port != nullptr) aFont::writeChar(font, port->frame(), x, y, *cur);
  x += font->width(*cur);
  if (*cur == 0) goto end;
  rd = cur + 1;
  goto loop;
end:
  if (port != nullptr && line[0] != 0 && centered != 1) aFont::writeString(font, port->frame(), baseX, y, line, -1);
  port = nullptr;
  return font->height() + y;
}

// MCX.EXE 2.99.7.2601 @ 0x00729430 SMUTI::checkWrap
void SMUTI::checkWrap(uint8_t next) {
  if (width > font->width(next) + baseX + x) return;
  int32_t i = length;
  for (; i > 0; --i) {
    if (line[i < 0x100 ? i : 0xff] == ' ') {
      line[i < 0x100 ? i : 0xff] = 0;
      break;
    }
  }
  if (i == 0) {
    // 0x0072947f reads line[-1] and 0x00729490 clears it: colorIndex's high byte.
    uint8_t* before = reinterpret_cast<uint8_t*>(&colorIndex) + 3;
    if (length == 0) {
      line[0] = *before;
      *before = 0;
    } else if (length < 0x100) {
      line[length] = line[length - 1];
      line[length - 1] = 0;
    }
    i = length - 1;
    ++length;
  }
  if (port != nullptr) aFont::writeString(font, port->frame(), baseX, y, line, -1);
  ++i;
  int32_t to = 0;
  while (i < length) {
    line[to < 0x100 ? to : 0xff] = line[i < 0x100 ? i : 0xff];
    ++to;
    ++i;
  }
  line[to < 0x100 ? to : 0xff] = 0;
  baseX = 0;
  x = font->width(line);
  length = to;
  y += font->height() + 1;
}
