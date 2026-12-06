#pragma once
#include <cstdint>

#include "Engine/celement.h"
#include "Lib/cvmath.h"

class aFont;

class FontElement : public Element {
 public:
  aFont* font;      // +0x0c
  vector_2d at;     // +0x10
  char* text;       // +0x18
  ELEMENT_SIZE(0x24)

  // MCX.EXE 2.99.7.2601 @ 0x00644870 ??0FontElement@@QAE@PAVaFont@@AAVvector_2d@@PADJ@Z (FontElement::FontElement)
  FontElement(aFont* font, const vector_2d& at, char* text, int32_t depth);
  // MCX.EXE 2.99.7.2601 @ 0x006448b0 ?draw@FontElement@@UAEXXZ (FontElement::draw)
  void draw() override;
};
