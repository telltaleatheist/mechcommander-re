#pragma once
#include <cstdint>

struct WINDOW {
  uint8_t* buffer;   // +0x00
  int32_t x_max;     // +0x04
  int32_t y_max;     // +0x08
  uint8_t* stencil;  // +0x0c
  uint8_t* shadow;   // +0x10
};

struct PANE {
  WINDOW* window;  // +0x00
  int32_t x0;      // +0x04
  int32_t y0;      // +0x08
  int32_t x1;      // +0x0c
  int32_t y1;      // +0x10
};

constexpr int32_t VFX_BAD_WINDOW = -1;
constexpr int32_t VFX_BAD_PANE = -2;
constexpr int32_t VFX_OFF_PANE = -3;
constexpr int32_t VFX_NO_SHAPE = -4;

constexpr int32_t LD_DRAW = 0;
constexpr int32_t LD_TRANSLATE = 1;
constexpr int32_t LD_EXECUTE = 2;
using VFX_LINE_FN = void (*)(int32_t x, int32_t y);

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
struct VFX_POINT {
  int32_t x, y;
};

// MCX.EXE 2.99.7.2601 @ 0x0076fe90 _VFX_ellipse_draw (VFX_ellipse_draw)
int32_t VFX_ellipse_draw(PANE* pane, int32_t cx, int32_t cy, int32_t a, int32_t b, int32_t color);
// MCX.EXE 2.99.7.2601 @ 0x007701d1 _VFX_ellipse_fill (VFX_ellipse_fill)
int32_t VFX_ellipse_fill(PANE* pane, int32_t cx, int32_t cy, int32_t a, int32_t b, int32_t color);
// MCX.EXE 2.99.7.2601 @ 0x0076fc93 _VFX_pane_scroll (VFX_pane_scroll)
int32_t VFX_pane_scroll(PANE* pane, int32_t dx, int32_t dy, int32_t mode, intptr_t parm);
// MCX.EXE 2.99.7.2601 @ 0x00771685 _VFX_line_to_pane (VFX_line_to_pane)
int32_t VFX_line_to_pane(PANE* pane, int32_t y, const uint8_t* source, int32_t count);

// MCX.EXE 2.99.7.2601 @ 0x007717d6 _VFX_ILBM_draw (VFX_ILBM_draw)
// FIX (A): docs/fixes.md (VFX_GIF_*).
int32_t VFX_ILBM_draw(PANE* pane, const uint8_t* ilbm, uint32_t size);
// MCX.EXE 2.99.7.2601 @ 0x0077199d _VFX_ILBM_palette (VFX_ILBM_palette)
void VFX_ILBM_palette(const uint8_t* ilbm, uint8_t* palette, uint32_t size);
// MCX.EXE 2.99.7.2601 @ 0x007719ce _VFX_ILBM_resolution (VFX_ILBM_resolution)
uint32_t VFX_ILBM_resolution(const uint8_t* ilbm, uint32_t size);
// MCX.EXE 2.99.7.2601 @ 0x007719fb _VFX_PCX_draw (VFX_PCX_draw)
int32_t VFX_PCX_draw(PANE* pane, const uint8_t* pcx, uint32_t size);
// MCX.EXE 2.99.7.2601 @ 0x00771a7d _VFX_PCX_palette (VFX_PCX_palette)
void VFX_PCX_palette(const uint8_t* pcx, int32_t size, uint8_t* palette);
// MCX.EXE 2.99.7.2601 @ 0x00771aa8 _VFX_PCX_resolution (VFX_PCX_resolution)
uint32_t VFX_PCX_resolution(const uint8_t* pcx, uint32_t size);
// MCX.EXE 2.99.7.2601 @ 0x00771c39 _VFX_GIF_draw (VFX_GIF_draw): `work` is 0x502e bytes
int32_t VFX_GIF_draw(PANE* pane, const uint8_t* gif, uint8_t* work, uint32_t size);
// MCX.EXE 2.99.7.2601 @ 0x00771e52 _VFX_GIF_palette (VFX_GIF_palette)
void VFX_GIF_palette(const uint8_t* gif, uint8_t* palette, uint32_t size);
// MCX.EXE 2.99.7.2601 @ 0x00771eb3 _VFX_GIF_resolution (VFX_GIF_resolution)
uint32_t VFX_GIF_resolution(const uint8_t* gif, uint32_t size);
void VFX_picture_statics(uint8_t* out);
void VFX_picture_statics_set(const uint8_t* in);
// MCX.EXE 2.99.7.2601 @ 0x0076f3d4 _VFX_shape_remap_colors (VFX_shape_remap_colors)
int32_t VFX_shape_remap_colors(uint8_t* shapeTable, int32_t shapeNumber);
// MCX.EXE 2.99.7.2601 @ 0x007712e3 _VFX_Cos_Sin (VFX_Cos_Sin)
int32_t VFX_Cos_Sin(int32_t angle, int32_t* cos, int32_t* sin);
// MCX.EXE 2.99.7.2601 @ 0x0077139b _VFX_fixed_mul (VFX_fixed_mul)
int32_t VFX_fixed_mul(int32_t a, int32_t b, int32_t* result);
// MCX.EXE 2.99.7.2601 @ 0x007713c1 _VFX_point_transform (VFX_point_transform)
int32_t VFX_point_transform(const VFX_POINT* in, VFX_POINT* out, const VFX_POINT* origin, int32_t angle,
                            int32_t xScale, int32_t yScale);
// MCX.EXE 2.99.7.2601 @ 0x0076e42d _VFX_shape_transform (VFX_shape_transform)
int32_t VFX_shape_transform(PANE* pane, const uint8_t* shapeTable, int32_t shapeNumber, int32_t x, int32_t y,
                            uint8_t* buffer, int32_t angle, int32_t xScale, int32_t yScale, int32_t flags);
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


struct VFX_DRIVER {
  const char* (*describe_driver)();                        // 0x007a80cc
  void* init_driver;                                       // 0x007a80d0
  void* shutdown_driver;                                   // 0x007a80d4
  void* area_wipe;                                         // 0x007a80d8
  void (*wait_vblank)();                                   // 0x007a80dc
  void (*wait_vblank_leading)();                           // 0x007a80e0
  void* window_refresh;                                    // 0x007a80e4
  void* window_read;                                       // 0x007a80e8
  void (*DAC_read)(int32_t color, uint8_t* rgb);           // 0x007a80ec
  void (*DAC_write)(int32_t color, const uint8_t* rgb);    // 0x007a80f0
  void* bank_reset;                                        // 0x007a80f4
  void* pane_refresh;                                      // 0x007a80f8
  void* line_address;                                      // 0x007a80fc
};
extern VFX_DRIVER VFX_driver;

// MCX.EXE 2.99.7.2601 @ 0x0076cc2d _VFX_register_driver (VFX_register_driver)
void VFX_register_driver(const VFX_DRIVER* driver);
// MCX.EXE 2.99.7.2601 @ 0x0076cc04 _VFX_driver_name (VFX_driver_name)
const char* VFX_driver_name(const VFX_DRIVER* driver);
// MCX.EXE 2.99.7.2601 @ 0x0076d7ff _VFX_rectangle_hash (VFX_rectangle_hash)
int32_t VFX_rectangle_hash(PANE* pane, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t color);
// MCX.EXE 2.99.7.2601 @ 0x0076efd9 _VFX_shape_visible_rectangle (VFX_shape_visible_rectangle)
int32_t VFX_shape_visible_rectangle(const uint8_t* shapeTable, int32_t shapeNumber, int32_t x, int32_t y,
                                    int32_t flags, int32_t* rectangle);
// MCX.EXE 2.99.7.2601 @ 0x0076f151 _VFX_shape_scan (VFX_shape_scan, vfx.lib's; the game's C++ one of the same name
int32_t VFX_shape_scan_lib(PANE* pane, uint8_t background, int32_t x, int32_t y, void* out);
// MCX.EXE 2.99.7.2601 @ 0x007720e0 _VFX_shape_palette_list (VFX_shape_palette_list)
int32_t VFX_shape_palette_list(const uint8_t* shapeTable, uint32_t* indexList);
// MCX.EXE 2.99.7.2601 @ 0x007721be _VFX_pixel_fade (VFX_pixel_fade)
uint32_t VFX_pixel_fade(PANE* source, PANE* target, int32_t count, uint32_t seed);
// MCX.EXE 2.99.7.2601 @ 0x00772435 _VFX_window_fade (VFX_window_fade)
void VFX_window_fade(WINDOW* window, const uint8_t* palette, int32_t intervals);
// MCX.EXE 2.99.7.2601 @ 0x007725b9 _VFX_color_scan (VFX_color_scan)
int32_t VFX_color_scan(PANE* pane, uint32_t* colors);
uint8_t* VFX_window_fade_counters();

extern uint8_t VFX_shape_xlat[256];

struct FONT {
  int32_t version;          // +0x00
  int32_t char_count;       // +0x04
  int32_t char_height;      // +0x08
  int32_t font_background;  // +0x0c
  uint32_t char_offset[256];  // +0x10
};

// MCX.EXE 2.99.7.2601 @ 0x00771488 _VFX_font_height (VFX_font_height)
int32_t VFX_font_height(const uint8_t* font);
// MCX.EXE 2.99.7.2601 @ 0x0077149b _VFX_character_width (VFX_character_width)
int32_t VFX_character_width(const uint8_t* font, int32_t character);
// MCX.EXE 2.99.7.2601 @ 0x007714bb _VFX_character_draw (VFX_character_draw)
int32_t VFX_character_draw(PANE* pane, int32_t x, int32_t y, const uint8_t* font, int32_t character,
                           const uint8_t* translate);
// MCX.EXE 2.99.7.2601 @ 0x0077164e _VFX_string_draw (VFX_string_draw)
int32_t VFX_string_draw(PANE* pane, int32_t x, int32_t y, const uint8_t* font, const char* string,
                        const uint8_t* translate);
