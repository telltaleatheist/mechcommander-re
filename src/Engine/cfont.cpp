// A line of text in the draw list (the original's L:\mcx\Engine\cfont.cpp): docs/drawlist.md.
#include "Engine/cfont.h"

#include "crt/ftol.h"
#include "gui/afont.h"

// MCX.EXE 2.99.7.2601 @ 0x00644870 ??0FontElement@@QAE@PAVaFont@@AAVvector_2d@@PADJ@Z (FontElement::FontElement)
FontElement::FontElement(aFont* f, const vector_2d& a, char* t, int32_t d) : Element(d), font(f), at(a), text(t) {}

// MCX.EXE 2.99.7.2601 @ 0x006448b0 ?draw@FontElement@@UAEXXZ (FontElement::draw)
// With a font and a text: writeString into globalPane at the place (truncated toward zero), no width limit.
void FontElement::draw() {
  if (!font || !text) return;
  aFont::writeString(font, globalPane, crt_ftol(at.x), crt_ftol(at.y), reinterpret_cast<uint8_t*>(text), -1);
}
