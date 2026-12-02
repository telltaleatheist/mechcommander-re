#pragma once
// The VFX library's polygons (the original's vfx3d.asm): flat, Gouraud shaded, dithered, translated, lit and
// texture mapped. docs/vfx.md, "Polygons".
#include <cstdint>

#include "Vfx/vfx.h"

// A polygon's vertex (docs/debug-types.h, SCRNVERTEX, 24 bytes): x and y in pixels from the pane's clipped corner;
// the color, u and v in 16.16 fixed point.
struct SCRNVERTEX {
  uint32_t vx;  // +0x00
  uint32_t vy;  // +0x04
  uint32_t vc;  // +0x08
  uint32_t u;   // +0x0c
  uint32_t v;   // +0x10
  uint32_t w;   // +0x14 (not read)
};

// MCX.EXE 2.99.7.2601 @ 0x00772648 _VFX_flat_polygon (VFX_flat_polygon)
void VFX_flat_polygon(PANE* pane, int32_t count, const SCRNVERTEX* list);
// MCX.EXE 2.99.7.2601 @ 0x00772b0e _VFX_Gouraud_polygon (VFX_Gouraud_polygon)
void VFX_Gouraud_polygon(PANE* pane, int32_t count, const SCRNVERTEX* list);
// MCX.EXE 2.99.7.2601 @ 0x00773372 _VFX_dithered_Gouraud_polygon (VFX_dithered_Gouraud_polygon)
void VFX_dithered_Gouraud_polygon(PANE* pane, int32_t dither, int32_t count, const SCRNVERTEX* list);
// MCX.EXE 2.99.7.2601 @ 0x00773c30 _VFX_translate_polygon (VFX_translate_polygon)
void VFX_translate_polygon(PANE* pane, int32_t count, const SCRNVERTEX* list, const uint8_t* table);
// MCX.EXE 2.99.7.2601 @ 0x0077419e _VFX_illuminate_polygon (VFX_illuminate_polygon)
void VFX_illuminate_polygon(PANE* pane, int32_t dither, int32_t count, const SCRNVERTEX* list);
// MCX.EXE 2.99.7.2601 @ 0x00774a68 _VFX_map_lookaside (VFX_map_lookaside)
void VFX_map_lookaside(const uint8_t* table);
// MCX.EXE 2.99.7.2601 @ 0x00774a88 _VFX_map_polygon (VFX_map_polygon)
void VFX_map_polygon(PANE* pane, int32_t count, const SCRNVERTEX* list, const WINDOW* texture, int32_t mode);
