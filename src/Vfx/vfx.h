#pragma once
// The VFX drawing library's base (the original's vfx.lib, vfxa.asm): windows and panes, pixels, lines, filled
// rectangles, copies between panes and the shape (sprite) tables. docs/vfx.md.
#include <cstdint>

// A drawing buffer: a width by height block of 8-bit pixels (docs/debug-types.h, WINDOW, 20 bytes).
struct WINDOW {
  uint8_t* buffer;   // +0x00
  int32_t x_max;     // +0x04 wnd_x1: the width less 1
  int32_t y_max;     // +0x08 wnd_y1: the height less 1
  uint8_t* stencil;  // +0x0c
  uint8_t* shadow;   // +0x10
};

// A rectangle of a window that drawing is clipped to, inclusive, in the window's pixels (PANE, 20 bytes). It may
// reach past the window: the routines clip it to the window first.
struct PANE {
  WINDOW* window;  // +0x00
  int32_t x0;      // +0x04
  int32_t y0;      // +0x08
  int32_t x1;      // +0x0c
  int32_t y1;      // +0x10
};

// The results shared by the routines below.
constexpr int32_t VFX_BAD_WINDOW = -1;  // the window's width or height is 0 or less
constexpr int32_t VFX_BAD_PANE = -2;    // the pane has nothing inside the window
constexpr int32_t VFX_OFF_PANE = -3;    // what was drawn falls wholly outside the pane
constexpr int32_t VFX_NO_SHAPE = -4;    // the shape's rectangle is empty

// VFX_line_draw's modes. The parameter is the color, the translation table, or a function called for each pixel.
constexpr int32_t LD_DRAW = 0;
constexpr int32_t LD_TRANSLATE = 1;
constexpr int32_t LD_EXECUTE = 2;
using VFX_LINE_FN = void (*)(int32_t x, int32_t y);

// VFX_pane_copy's last argument: NO_COLOR copies; a color (0 to 255) fills the target's part with it instead;
// 0x100 or more copies all but the color in its low byte (the transparent color). docs/vfx.md.
constexpr int32_t NO_COLOR = -1;

// MCX.EXE 2.99.7.2601 @ 0x0076cc4c _VFX_pixel_write (VFX_pixel_write)
int32_t VFX_pixel_write(PANE* pane, int32_t x, int32_t y, uint8_t color);
// MCX.EXE 2.99.7.2601 @ 0x0076cd27 _VFX_pixel_read (VFX_pixel_read)
int32_t VFX_pixel_read(PANE* pane, int32_t x, int32_t y);
// MCX.EXE 2.99.7.2601 @ 0x0076cdfd _VFX_line_draw (VFX_line_draw)
int32_t VFX_line_draw(PANE* pane, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t mode, intptr_t parm);
// MCX.EXE 2.99.7.2601 @ 0x0076f7cc _VFX_pane_wipe (VFX_pane_wipe)
int32_t VFX_pane_wipe(PANE* pane, int32_t color);
// MCX.EXE 2.99.7.2601 @ 0x0076f8ab _VFX_pane_copy (VFX_pane_copy)
int32_t VFX_pane_copy(PANE* source, int32_t sx, int32_t sy, PANE* target, int32_t tx, int32_t ty, int32_t fill);

// Shape tables: "1.10", the count, then for each shape two offsets from the table's start, its data and its
// colors (0 for none). The data starts with SHAPEHEADER (bounds, origin, xmin, ymin, xmax, ymax), then the rows.
struct SHAPEHEADER {
  uint32_t bounds;  // +0x00
  uint32_t origin;  // +0x04
  int32_t xmin;     // +0x08
  int32_t ymin;     // +0x0c
  int32_t xmax;     // +0x10
  int32_t ymax;     // +0x14
};

// MCX.EXE 2.99.7.2601 @ 0x0076d938 _VFX_shape_draw (VFX_shape_draw)
int32_t VFX_shape_draw(PANE* pane, const uint8_t* shapeTable, int32_t shapeNumber, int32_t x, int32_t y);
// MCX.EXE 2.99.7.2601 @ 0x0076de03 _VFX_shape_lookaside (VFX_shape_lookaside)
void VFX_shape_lookaside(const uint8_t* table);
// MCX.EXE 2.99.7.2601 @ 0x0076de22 _VFX_shape_translate_draw (VFX_shape_translate_draw)
int32_t VFX_shape_translate_draw(PANE* pane, const uint8_t* shapeTable, int32_t shapeNumber, int32_t x, int32_t y);
// MCX.EXE 2.99.7.2601 @ 0x00771eeb _VFX_shape_bounds (VFX_shape_bounds)
uint32_t VFX_shape_bounds(const uint8_t* shapeTable, int32_t shapeNumber);
// MCX.EXE 2.99.7.2601 @ 0x00771f0d _VFX_shape_origin (VFX_shape_origin)
uint32_t VFX_shape_origin(const uint8_t* shapeTable, int32_t shapeNumber);
// MCX.EXE 2.99.7.2601 @ 0x00771f30 _VFX_shape_resolution (VFX_shape_resolution)
uint32_t VFX_shape_resolution(const uint8_t* shapeTable, int32_t shapeNumber);
// MCX.EXE 2.99.7.2601 @ 0x00771f64 _VFX_shape_minxy (VFX_shape_minxy)
uint32_t VFX_shape_minxy(const uint8_t* shapeTable, int32_t shapeNumber);
// MCX.EXE 2.99.7.2601 @ 0x00771f8e _VFX_shape_palette (VFX_shape_palette)
void VFX_shape_palette(const uint8_t* shapeTable, int32_t shapeNumber, uint8_t* palette);
// MCX.EXE 2.99.7.2601 @ 0x00771fd9 _VFX_shape_colors (VFX_shape_colors)
int32_t VFX_shape_colors(const uint8_t* shapeTable, int32_t shapeNumber, uint32_t* colors);
// MCX.EXE 2.99.7.2601 @ 0x00772021 _VFX_shape_set_colors (VFX_shape_set_colors)
int32_t VFX_shape_set_colors(uint8_t* shapeTable, int32_t shapeNumber, const uint32_t* colors);
// MCX.EXE 2.99.7.2601 @ 0x0077206b _VFX_shape_count (VFX_shape_count)
int32_t VFX_shape_count(const uint8_t* shapeTable);
// MCX.EXE 2.99.7.2601 @ 0x0077207e _VFX_shape_list (VFX_shape_list)
int32_t VFX_shape_list(const uint8_t* shapeTable, uint32_t* indexList);

// The translation table VFX_shape_translate_draw looks each color up in (0x007a995c, 256 bytes).
extern uint8_t VFX_shape_xlat[256];
