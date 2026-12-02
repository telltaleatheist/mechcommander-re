#pragma once
// The game's own C++ sprite drawing over the VFX base (L:\mcx\Vfx\vfx_translatedraw.cpp, vfx_transform.cpp,
// fastshp.cpp, vfx_map_polygon.cpp, vfxtile.cpp, encode_vfx.cpp, AlphaPalette.cpp). docs/sprites.md.
#include <cstdint>

#include "Color/Color.h"
#include "Vfx/vfx.h"

// ---- AlphaPalette.cpp ----

// The blend table: for each of 280 colors, what each of the 256 screen colors becomes under it (index color * 256 +
// screen color). Built by InitAlphaLookup from AlphaPal.ini. Rows 256 on are the game's own blends (status bars,
// fades).
constexpr int32_t ALPHA_COLORS = 0x118;
// MCX.EXE 2.99.7.2601 @ 0x007f09d0 ?AlphaTable@@3PADA (AlphaTable)
extern uint8_t AlphaTable[ALPHA_COLORS * 256];
// MCX.EXE 2.99.7.2601 @ 0x008021d0 ?SpecialColor@@3PADA (SpecialColor): 1 for each color AlphaPal.ini lists
extern uint8_t SpecialColor[ALPHA_COLORS];

// MCX.EXE 2.99.7.2601 @ 0x006b51b0 ?InitAlphaLookup@@YAXPAUVFX_RGB@@@Z (InitAlphaLookup)
void InitAlphaLookup(VFX_RGB* palette);
// MCX.EXE 2.99.7.2601 @ 0x006b55d0 ?FindClosest@@YAEPAUVFX_RGB@@HHH@Z (FindClosest)
uint8_t FindClosest(VFX_RGB* palette, int r, int g, int b);

// ---- vfx_translatedraw.cpp ----

// MCX.EXE 2.99.7.2601 @ 0x006b7f00 ?AG_shape_draw@@YAXPAU_pane@@PAXJJJ@Z (AG_shape_draw)
void AG_shape_draw(PANE* pane, void* shapeTable, int32_t shapeNumber, int32_t x, int32_t y);
// MCX.EXE 2.99.7.2601 @ 0x006b83c0 ?AG_shape_lookaside@@YAXPAE@Z (AG_shape_lookaside)
void AG_shape_lookaside(uint8_t* table);
// MCX.EXE 2.99.7.2601 @ 0x006b83d0 ?AG_shape_translate_draw@@YAXPAU_pane@@PAXJJJ@Z (AG_shape_translate_draw)
void AG_shape_translate_draw(PANE* pane, void* shapeTable, int32_t shapeNumber, int32_t x, int32_t y);
// MCX.EXE 2.99.7.2601 @ 0x008024dc ?lookaside@@3IA (lookaside): the recolor table AG_shape_translate_draw uses
extern uint8_t* lookaside;

// ---- vfx_map_polygon.cpp ----

// MCX.EXE 2.99.7.2601 @ 0x006b6ed0 ?AG_pixel_write@@YAXPAU_pane@@JJK@Z (AG_pixel_write)
void AG_pixel_write(PANE* pane, int32_t x, int32_t y, uint32_t color);
// MCX.EXE 2.99.7.2601 @ 0x006b6d00 ?AG_StatusBar@@YAXPAU_pane@@HHHHHH@Z (AG_StatusBar)
void AG_StatusBar(PANE* pane, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t color, int32_t fill);
// MCX.EXE 2.99.7.2601 @ 0x006b6f20 ?DrawTransparent@@YAJPAU_pane@@PAU_window@@HHHH@Z (DrawTransparent)
int32_t DrawTransparent(PANE* pane, WINDOW* source, int32_t x, int32_t y, int32_t width, int32_t height);

// ---- vfx_transform.cpp ----

// MCX.EXE 2.99.7.2601 @ 0x006b6580 ?AG_ellipse_draw@@YAXPAU_pane@@JJJJJ@Z (AG_ellipse_draw)
void AG_ellipse_draw(PANE* pane, int32_t cx, int32_t cy, int32_t a, int32_t b, int32_t color);
// MCX.EXE 2.99.7.2601 @ 0x006b6970 ?AG_ellipse_fill@@YAXPAU_pane@@JJJJJ@Z (AG_ellipse_fill)
void AG_ellipse_fill(PANE* pane, int32_t cx, int32_t cy, int32_t a, int32_t b, int32_t color);
// MCX.EXE 2.99.7.2601 @ 0x006b7220 ?AG_shape_transform@@YAXPAU_pane@@PAXJJJ1JJ@Z (AG_shape_transform)
void AG_shape_transform(PANE* pane, void* shapeTable, int32_t shapeNumber, int32_t x, int32_t y, void* tempBuffer,
                        int32_t flip, int32_t fullSize);
// MCX.EXE 2.99.7.2601 @ 0x006b73f0 ?AG_shape_translate_transform@@YAXPAU_pane@@PAXJJJ1JJ@Z
// (AG_shape_translate_transform)
void AG_shape_translate_transform(PANE* pane, void* shapeTable, int32_t shapeNumber, int32_t x, int32_t y,
                                  void* tempBuffer, int32_t flip, int32_t fullSize);
// MCX.EXE 2.99.7.2601 @ 0x006b75c0 ?CopySprite@@YAXPAU_pane@@PAXHHHHHH@Z (CopySprite)
void CopySprite(PANE* pane, void* source, int32_t x, int32_t y, int32_t width, int32_t height, int32_t flip,
                int32_t fullSize);
// MCX.EXE 2.99.7.2601 @ 0x006b7930 ?AG_shape_fill@@YAXPAU_pane@@PAXJJJ@Z (AG_shape_fill)
void AG_shape_fill(PANE* pane, void* shapeTable, int32_t shapeNumber, int32_t x, int32_t y);
// MCX.EXE 2.99.7.2601 @ 0x006b7be0 ?AG_shape_translate_fill@@YAXPAU_pane@@PAXJJJ@Z (AG_shape_translate_fill)
void AG_shape_translate_fill(PANE* pane, void* shapeTable, int32_t shapeNumber, int32_t x, int32_t y);

// ---- fastshp.cpp ----

// MCX.EXE 2.99.7.2601 @ 0x006b5dd0 ?fastShapeDraw@@YAJPAU_pane@@PAXJJJPAEH@Z (fastShapeDraw)
int32_t fastShapeDraw(PANE* pane, void* shapeTable, int32_t shapeNumber, int32_t x, int32_t y, uint8_t* table,
                      int32_t unused);

// ---- vfxtile.cpp ----

// MCX.EXE 2.99.7.2601 @ 0x006b89b0 _VFX_nTile_draw (VFX_nTile_draw)
int32_t VFX_nTile_draw(PANE* pane, uint8_t* tile, int32_t x, int32_t y, uint8_t* table);

// ---- encode_vfx.cpp ----

// MCX.EXE 2.99.7.2601 @ 0x006b5670 ?VFX_shape_scan@@YAHPAU_pane@@EHHPAX@Z (VFX_shape_scan): never called; preserved
int32_t VFX_shape_scan(PANE* pane, uint8_t background, int32_t x, int32_t y, void* out);
