// The draw list's polygons (the original's L:\mcx\Engine\cepoly.cpp and Celement.cpp's Element). docs/vfx.md.
#include "Engine/cepoly.h"

#include <cmath>

#include "Vfx/sprites.h"
#include "crt/ftol.h"

PANE* globalPane = nullptr;
WINDOW textureWindow{};

// MCX.EXE 2.99.7.2601 @ 0x006b18d0 ??0Element@@QAE@J@Z (Element::Element)
Element::Element(int32_t d) : depth(float(d)) {}

// MCX.EXE 2.99.7.2601 @ 0x006b18f0 ??0Element@@QAE@M@Z (Element::Element)
// The depth rounded down and cut to 16 bits.
Element::Element(float d) : depth(float(int16_t(crt_ftol(std::floor(double(d)))))) {}

// MCX.EXE 2.99.7.2601 @ 0x00654610 ?init@PolyElementData@@QAEXXZ (PolyElementData::init)
// Clears the count and the flags; the vertices, the status bar's color and fill are left as they were.
void PolyElementData::init() {
  numVertices = 0;
  noTexture = 0;
  field98 = 0;
  statusBar = 0;
  texture = nullptr;
  textureWidth = 0;
  textureHeight = 0;
  table = nullptr;
  translateTexture = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006b1d40 ??0PolygonElement@@QAE@PAUPolyElementData@@J@Z (PolygonElement::PolygonElement)
PolygonElement::PolygonElement(const PolyElementData* d, int32_t depth) : Element(depth), data(*d) {}

// MCX.EXE 2.99.7.2601 @ 0x006b1db0 ?draw@PolygonElement@@UAEXXZ (PolygonElement::draw)
// A status bar; with no texture, a Gouraud polygon (or a translated one, given a table); with a texture, a translated
// polygon (when asked, with a table) or the texture mapped (mode 3 through the table as lookaside, else 2), unless
// noTexture is set.
void PolygonElement::draw() {
  if (data.statusBar) {
    AG_StatusBar(globalPane, int32_t(data.vertices[0].vx), int32_t(data.vertices[0].vy),
                 int32_t(data.vertices[1].vx), int32_t(data.vertices[1].vy), data.statusBarColor,
                 data.statusBarFill);
    return;
  }
  const int32_t n = data.numVertices;
  if (n == 0) return;
  if (!data.texture) {
    if (data.table) {
      VFX_translate_polygon(globalPane, n, data.vertices, data.table);
      return;
    }
    VFX_Gouraud_polygon(globalPane, n, data.vertices);
    return;
  }
  if (data.translateTexture && data.table) {
    VFX_translate_polygon(globalPane, n, data.vertices, data.table);
    return;
  }
  if (data.noTexture) return;
  textureWindow.x_max = data.textureWidth - 1;
  textureWindow.y_max = data.textureHeight - 1;
  textureWindow.buffer = data.texture;
  if (data.table) {
    VFX_map_lookaside(data.table);
    VFX_map_polygon(globalPane, n, data.vertices, &textureWindow, 3);
    return;
  }
  VFX_map_polygon(globalPane, n, data.vertices, &textureWindow, 2);
}
