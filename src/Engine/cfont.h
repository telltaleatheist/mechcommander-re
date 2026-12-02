#pragma once
// A line of text in the draw list (the original's L:\mcx\Engine\cfont.cpp): drawn in its depth's turn, in an
// interface font. docs/drawlist.md.
#include <cstdint>

#include "Engine/celement.h"
#include "Lib/cvmath.h"

class aFont;

class FontElement : public Element {
 public:
  aFont* font;      // +0x0c
  vector_2d at;     // +0x10 the text's top left, in screen pixels
  char* text;       // +0x18 not copied: the caller's string must live until the list is drawn
  ELEMENT_SIZE(0x24)  // what the game asks the pool for (sizeof in the original; the last 8 bytes unused)

  // MCX.EXE 2.99.7.2601 @ 0x00644870 ??0FontElement@@QAE@PAVaFont@@AAVvector_2d@@PADJ@Z (FontElement::FontElement)
  FontElement(aFont* font, const vector_2d& at, char* text, int32_t depth);
  // MCX.EXE 2.99.7.2601 @ 0x006448b0 ?draw@FontElement@@UAEXXZ (FontElement::draw)
  void draw() override;
};
