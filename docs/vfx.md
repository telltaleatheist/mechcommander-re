# VFX: the drawing primitives and the palettes

The game draws everything in 8 bits a pixel, into memory, through the VFX library (`vfx.lib`, a library of x86
assembly the game links; its source, `vfxa.asm` and `vfx3d.asm`, isn't ours) and the game's own C++ around it
(`Vfx/`, `Engine/`). Colors are indexes into one palette of 256, loaded and faded by `Color/Color.cpp`. This is how
the original does it (`MCX.EXE` 2.99.7.2601) and how the port does (`src/Vfx/vfxa.cpp`, `src/Color/Color.cpp`,
MC1-27). The assembly is ported from its behavior, not translated instruction by instruction (FIX (A),
`docs/fixes.md`): each routine's results and pixels match the original's, checked by the differential tests (below).

## Windows and panes

A `WINDOW` is a buffer of pixels: `{buffer, x_max, y_max, stencil, shadow}` (20 bytes), `x_max + 1` pixels wide and
`y_max + 1` rows high, rows one after the other with no padding. A `PANE` is a rectangle in a window:
`{window, x0, y0, x1, y1}` (20 bytes), corners included, which may reach past the window's edges.

Every routine begins the same way:

- the window's width (`x_max + 1`) or height of 0 or less returns **-1** (`VFX_BAD_WINDOW`);
- the pane is cut to the window (signed max and min with `0` and `x_max`, `y_max`); nothing left returns **-2**
  (`VFX_BAD_PANE`);
- coordinates are relative to the pane's `x0, y0` (not the cut rectangle's) and are 32-bit: sums wrap as the
  original's do, and the port does the same (`add32`, `sub32`);
- a point or shape wholly outside the cut pane returns **-3** (`VFX_OFF_PANE`).

`VFX_pixel_write` (`0x0076cc4c`) returns the old color; `VFX_pixel_read` (`0x0076cd27`) the color.
`VFX_pane_wipe` (`0x0076f7cc`) fills the cut pane with a color.

## Lines

`VFX_line_draw(pane, x0, y0, x1, y1, mode, parm)` (`0x0076cdfd`) draws both ends. Mode 0 draws the color `parm`;
mode 1 replaces each pixel by its entry in the 256-byte table at `parm`; mode 2 or more calls `parm` with each
pixel's place in the pane, `(x, y)` (the original pushes all the registers and calls; a C function of two ints gets
them). The game's callers use modes 0 and 1 only.

- **Straight lines** (dx or dy of 0) are cut to the pane directly.
- **Others** are cut by Cohen–Sutherland on outcodes (left, right, above, below), one edge at a time, the start's
  first. The slope is the minor axis's step per major step as a 32-bit fraction, `(minor << 32) / major`, or
  `0xffffffff` when the two are equal. Where a cut lands on the minor axis: `n` major steps on, `n * slope` rounded
  (adding `0x80000000`). On the major axis: for the start, the first step reaching the edge (`n - 1` minor steps,
  divided by the slope, rounded up); for the end, the last before it (rounded down). Then the line is stepped from
  the cut start with the fraction carried, so a cut line lands on the same pixels as the whole one.
- **The result:** 2 when nothing is drawn; otherwise 1 if either end was cut, else 0. For a straight line the
  original returns whatever was on its stack; the port returns 0. Nothing in the game reads the result.

Quirks (kept, `docs/discoveries.md`):

- In mode 2, an x-major line steps x by dy's sign and y by dx's, so a line whose dx and dy differ in sign comes
  out mirrored to the callback. Modes 0 and 1 are right.
- With a pane whose corners are near the 32-bit limit (a coordinate of 2^30 or more), the cut arithmetic wraps:
  the original then either faults on a divide (`div` past 32 bits, eight sites from `0x0076d05e`) or loops for
  ever in the clip. The port draws nothing in both cases (FIX (bug)): its divides check the quotient, and the clip
  stops after 64 rounds (a line within 2^20 needs at most 4; 100,000 such lines checked).

## Pane copies

`VFX_pane_copy(source, sx, sy, target, tx, ty, fill)` (`0x0076f8ab`) copies the source pane's pixels from
`(sx, sy)` on to the target pane at `(tx, ty)`, as far as both cut panes reach (-3 when they don't meet). `fill`:

- `0x10000000` or more (any of the top four bits set): a plain copy;
- 0 to 255: the reached part of the target is **filled** with that color instead (still cut by the source);
- anything else: a copy leaving out the color `fill & 0xff` (transparent).

Rows go top down or bottom up, and within a row left to right or right to left, whichever is safe when the two
panes share a window, but the direction is judged on each pane's own coordinates, not the window's: two panes with
different origins in one window can overlap the wrong way. A row is copied a byte at a time up to a 4-byte step, then
4 at a time (going backward, it steps back 3 first). The direction flag is cleared at the end.

`VFX_pane_scroll` (`0x0076fc93`, one caller) is not ported yet.

## Shapes

A shape table (`.shp` files in the `.fst` archives, and the sprite and art packet files) is:

| Offset | What |
|---|---|
| 0 | `"1.10"` |
| 4 | the count of shapes |
| 8 + 8i | shape i: its data's offset, its colors' offset (0: none) |

Some tables carry 6 bytes before `"1.10"`, which `Shape::init` skips. A shape's data starts with a `SHAPEHEADER`
(24 bytes: `bounds`, `origin`, then `xmin, ymin, xmax, ymax`, signed, relative to its origin), then its rows, one
for each line from `ymin` to `ymax`. A row is a run of codes, each a byte `b`:

- `b = 0`: the row ends;
- `b = 1`: skip the next byte's count of pixels (transparent);
- `b` even: `b / 2` pixels of the next byte's color;
- `b` odd: the next `b / 2` bytes are pixels.

`VFX_shape_draw(pane, table, n, x, y)` (`0x0076d938`) draws shape n with its origin at `(x, y)` in the pane.
-4 (`VFX_NO_SHAPE`) when `xmax < xmin` or `ymax < ymin`; -3 when its rectangle is wholly off one side of the cut pane
(outcodes `dl & dh`, signed compares that wrap); 0 otherwise. Wholly inside, it takes a straight path
(`DrawShapeUnclipped`, `0x0076dd3c`); otherwise rows above the pane are read and skipped, rows below aren't read, and
each row is walked through four states (left of the pane, inside, right of it, past the row's end).
`VFX_shape_translate_draw` (`0x0076de22`) is the same with each color looked up in the 256-byte table that
`VFX_shape_lookaside` (`0x0076de03`) sets (at `0x007a995c`; `XlatShapeUnclipped`, `0x0076e2fa`).

The header readers: `VFX_shape_bounds` (`0x00771eeb`), `_origin`, `_resolution` (width and height, 16 bits each),
`_minxy` (16 bits each); `VFX_shape_count` (`0x0077206b`); `VFX_shape_list` (`0x0077207e`, the shapes whose data no
earlier shape shares); `VFX_shape_colors`, `_set_colors`, `_palette` (`0x00771f8e`: the shape's color entries, an
index and RGB each, into a palette). Given a count of 0, `_palette`, `_colors` and `_list` run on through 2^32 entries
in the original; the port does nothing (for `_list`, returns 1), FIX (bug).

**The game's data:** about 72,000 tables and 940,000 shapes. Some entries are placeholders: an offset equal to the
table's length, or a header that is the table's last 24 bytes, with no rows after it. Drawing one reads past the
table (whatever follows in memory ends the rows). In a few packet files, entries have an offset of 0: their
"header" is the table's own `"1.10"` and count, a shape millions of pixels across whose rows are the table's
bytes. Whether the game ever draws them: `docs/sprites.md` ("Shapes whose offset is 0").

## Palettes (Color.cpp)

The palette lives in `data\palette\` (`palettePath`, from `system.cfg`), inside `MISC.FST`. `Palette::init(name)`
(`0x006b2bc0`) reads `<name>.fit`'s `[Palette]` block (the game's `palette`; `Palettex.fit` is the other):

- `HazeShift`, `NumBitmapHazeLevels`, `NumDepthHazeEntriesShift`, `NumDepthAtHazeLevelTables`, `AltitudeShift`;
- `PaletteFileName` (a `.pal`: two 16-bit numbers, the second the count of colors, then 768 bytes of RGB),
  `BWPaletteFileName` (the black and white version) and `ExPaletteFileName` (extra palettes, 0x304 bytes each);
  the last two are optional (their results are dropped);
- `[Ranges]`, `NumColorRanges`, and `[Range0]`... each a `ColorRange`: the base index, the most lit and most hazed
  steps, a base color, and four flags;
- `[Tables]`: `FadeTableFile`, `DepthTableFile`, `AllFadeTableFile` (`.tbl`): the fade tables (256 bytes each, a
  remap of the palette: the first `NumBitmapHazeLevels` toward haze, then as many more), the depth tables (for each
  altitude band, `1 << NumDepthHazeEntriesShift` depths) and the "all fade" tables. A depth file of the wrong size is
  skipped. Then `recalculateDepthVsHazeInfo(0)`.

All of it comes from `systemHeap`; the color ranges from the C++ heap. The layout (`0xb8` bytes, made with
`PaletteBlock::operator new`) is in `src/Color/Color.h`, each field with its offset.

**Haze:** `recalculateDepthVsHazeInfo(altitude)` (`0x006b2a40`) picks the depth table for the camera's altitude
(`altitude >> AltitudeShift`, the last one at or past the top) and its first and last depths.
`hazePercentAtDepth(depth)` (`0x006b2550`) is how hazed a depth is, out of `1 << HazeShift`: 0 nearer than the first
depth, all of it past the last, else the step found by halving through the table, `(i + 1) << (HazeShift -
NumDepthHazeEntriesShift)`. Its last answer is kept in three statics (`0x00794134`, `0x00794138`, `0x007f09ac`) with
the depths it holds for, and returned again while the depth stays between them. `depthHazedShadePalette(shade,
depth)` gives the fade table for a shade at a depth, `depthHazedShade(range, shade, depth, max)` a color range's
entry, `getHazePalette(level)` fade table `level` (negative: from the second half; 0: none).

**Fades:** `fadeToPalette(amount, target)` (`0x006b26a0`) moves the colors `amount` (cut to 1) of the way to another
`.pal`'s; `fadeToOriginalPalette` and `fadeToBlackAndWhite` go through it, `fadeToColor(amount, r, g, b)` moves them
to one color. The first call of a fade stores each byte's distance (`fadeDeltas`) and the largest; each call then
puts every byte `floor(largest * amount)` (at least 1) closer to the target and shows the palette. Quirks (kept,
`docs/discoveries.md`):

- `fadeToPalette` moves all three parts of entry i by **byte i**'s distance (the distances are kept per byte, but read
  per entry), so a fade to another palette is a fade in brightness along the first third's distances, not a real
  crossfade; it also stops at entry 254, leaving the last one.
- `fadeToColor` starts a new fade only when all three parts of the new color differ from the last one's, and its
  compare takes a part of 128 or more as negative, so such a part never matches.

**Showing it:** `activate(which, extra)` (`0x006b2ac0`) puts the colors (any `which` but 1 and 2), extra palette
`extra` (1; none past the last) or the black and white palette (2: its file from the start, head included, so the
colors are 4 bytes off) on screen through `aSystem::activatePalette` (`0x006151c0`, 4 sites), a hook in the port
(`activatePaletteHook`) until the window is on SDL. `animate(start, count)` shows part of the colors;
`tweakPalette(start, count, colors)` sets entries in `gamePalette`'s colors, whichever palette it's called on.

**The palette editor** (never called; preserved, MC1-32): what's left of a tool for making the palette files. Nothing
in the exe calls any of it.
- `savePalette` (`0x006b34a0`), `saveBWPalette` (`0x006b3730`) and `saveExtractPalette` (`0x006b39d0`) write
  `<palettePath><name>.pal`, first copying an old one to `.bak` (`CopyFileA`, its result dropped). `savePalette`
  writes a head of `0, 0, 0, 1` and 768 bytes of colors; the other two write their buffers whole (`0x304` bytes, and
  `0x304` per extra palette). `saveFadePalettes` (`0x006b3cf0`) writes the fade tables to `<name>.tbl`, with no
  backup.
- `addFadePalette` (`0x006b3be0`) and `addExtractPalette` (`0x006b3d90`) grow their table by one entry, left as the
  heap gives it.
- `removeFadePalette(which)` (`0x006b3c50`) and `removeExtractPalette(which)` (`0x006b3e00`) are meant to take entry
  `which` out. **They don't** (kept, `docs/discoveries.md`): the second copy starts from both blocks' starts again,
  so the smaller table keeps the old first `max(which, n - 1 - which)` entries and the rest is whatever the heap
  held. Removing the first entry drops the last one instead.
- FIX (A): a palette of fewer than 256 colors saves zeros past them (the original reads on past its block); a buffer
  that never loaded writes nothing; a `which` outside the table changes nothing (the original copies past both
  blocks).

Not ported yet: `cycleColors` (`0x006b3ee0`, registered at `0x0075a71c`; it needs the scenario, the application and
the clock).

`FullPathFileName` (`Lib/Cident.cpp`) joins a path, a name and an extension in memory of its own (systemHeap once it
runs). The original measures a null extension before checking it, and faults; the port leaves it off (FIX (bug)).

## The C runtime's `_ftol`

Every float-to-int cast in the game calls `_ftol` (`0x00760258`), which truncates to a **64-bit** integer and keeps
the low 32 bits. So a value past 32 bits wraps instead of saturating (-3e9 becomes 1,294,967,296), and NaN or a value
past 64 bits gives 0. The port's `crt_ftol` (`src/crt/ftol.h`) does the same; every ported cast goes through it.

## The tests

- `test_vfx.py` (`diff_vfx`): windows of every edge size; 200,000 random pixels, lines (every mode), wipes and copies
  (every fill kind, same-window overlaps), with panes partly and wholly off the window, of zero size and near the
  32-bit limit; 100,000 lines within 2^20 that must draw; the shape helpers on a made-up table.
- `test_vfx_shapes.py` (`diff_vfx_shapes`): every shape in the game, each drawn whole and cut into, plain and
  translated, plus draws across the window's edges, compared pixel for pixel with the original's; the header readers.
- `test_color.py` (`diff_color`): both palette FITs loaded, then 60,000 random calls (haze, ranges, fades, activate,
  tweaks, reloads), the fields, statics, buffers and hook calls compared after each; a missing FIT and folder.
- `test_palette_editor.py` (`diff_palette_editor`): both palette FITs, then 400 random saves, adds and removes; every
  file written and every entry the original defines compared; removes outside the table on the port.
- `test_vfx_unused.py` (`diff_vfx_unused`): the never-called routines below: rectangle hashes, the visible box of
  every shape in the first 300 tables, palette lists of those and of made-up tables, dissolves carried on call to
  call, palette fades through a stand-in driver (its calls recorded on both sides), color scans, and the driver
  table and name. vfx.lib's `VFX_shape_scan` is in `test_shape_scan.py` (`docs/sprites.md`).

## What the rest of VFX holds, and the order

Ported here: windows, panes, pixels, lines, wipes, copies, shape drawing and the shape helpers, and the routines
nothing calls (28 routines of `vfx.lib`'s 65; the fonts' 4 are in `docs/fonts.md`), and `Color.cpp` but `cycleColors`. What remains, in the order the next stories take
it (each with its callers):

1. ~~**Fonts and text**~~: done in MC1-29 (`docs/fonts.md`).
2. ~~**The game's C++ shape drawing**~~: done in MC1-30 (`docs/sprites.md`): `vfx_translatedraw.cpp`,
   `vfx_transform.cpp`, `fastshp.cpp`, `vfx_map_polygon.cpp`, `vfxtile.cpp`, `encode_vfx.cpp`, `AlphaPalette.cpp`
   and `sprite/vfxshape.cpp`.
3. **Polygons:** `VFX_flat_polygon`, `_Gouraud_polygon`, `_dithered_Gouraud_polygon`, `_translate_polygon`,
   `_illuminate_polygon`, `_map_polygon` and `_map_lookaside` (`vfx3d.asm`, `0x00772648` on), and the draw list's
   elements (`Engine/`).
4. **Ellipses and the rest:** `VFX_ellipse_draw`, `_fill` and `Vfx/vfx_ellipse.cpp`; `VFX_pane_scroll`,
   `VFX_line_to_pane`, `VFX_shape_remap_colors`, `VFX_Cos_Sin`, `VFX_fixed_mul`, `VFX_point_transform`; and, never
   called but preserved with them (it scales and rotates a shape through those), `VFX_shape_transform`.
5. **Pictures:** `VFX_GIF_draw` (and `_palette`, `_resolution`), `VFX_PCX_*`, `VFX_ILBM_*`, and
   `Engine/Writegif.cpp` (screenshots).

`VFX_shape_transform` (never called) comes with group 4.

## Never called (MC1-32)

`vfx.lib` routines with no callers in the exe and no pointer to them stored, ported for preservation (MC1 follows
MW3's rule: every function in the exe is ported, with "never called; preserved" in its comment). All are in
`src/Vfx/vfxa.cpp` but the scan (`encode_vfx.cpp`).

- **The driver table.** 13 pointers from `0x007a80cc` (`VFX_describe_driver` to `VFX_line_address`): describe, init,
  shutdown, area wipe, the two vertical blank waits, window refresh and read, `DAC_read`, `DAC_write`, bank reset,
  pane refresh, line address. `VFX_register_driver` (`0x0076cc2d`) copies a driver's 13 in; nothing calls it, so in
  the game they are all null. `VFX_driver_name` (`0x0076cc04`) copies the name the first one gives into a buffer at
  `0x007a8100` (FIX (A): cut at 68 letters; the original copies on over the scratch after it).
- **`VFX_rectangle_hash(pane, x0, y0, x1, y1, color)`** (`0x0076d7ff`): every other pixel of the rectangle (from the
  pane's corner, clipped to it) set to the color, a checkerboard whose rows are staggered by their distance from the
  bottom row. Each row gets at least one pixel, so a one-pixel-wide row that starts on its second pixel sets the
  pixel past the rectangle's right edge (kept; FIX (A) only past the window's buffer). Returns 0, or -4 when the
  rectangle misses the pane.
- **`VFX_shape_visible_rectangle(table, shape, x, y, flags, rect)`** (`0x0076efd9`): the box of the shape's drawn
  pixels with its origin at `(x, y)`: left and top, then right and bottom one past them; flags bit 0 mirrors it
  about `x`, bit 1 about `y`. A shape with no drawn pixel gives `0x7fffffff` and `0x80000000` (mirrored, wrapped); a
  shape of no rows gives 0s. The row count is found by a signed compare of the edges, then counted as their 32-bit
  difference, so the encoder's empty shapes (`0x7fffffff` and `0x80000001`) have no rows.
- **`VFX_shape_palette_list(table, list)`** (`0x007720e0`): `VFX_shape_list` on each entry's second offset (its
  palette): the shapes whose palette no earlier one shares. The game's shapes all share one. FIX (bug) as
  `_shape_list`: an empty table returns 1.
- **`VFX_pixel_fade(source, target, count, seed)`** (`0x007721be`): a dissolve. A feedback shift register (taps by
  bit count at `0x0077213a`) of as many bits as the smaller pane's height and width take picks each pixel: the high
  bits are x, the low ones y; values past the panes are skipped. `count + 1` pixels inside both panes (as clipped)
  are copied, then the register is returned for the next call; 0 starts at the corner. When the register comes back
  to 1 (every pixel done) the count drops to 0, so the call ends on the next pixel. FIX (A): a pane of more than 768
  rows draws nothing (the original's row tables, 768 each, run on into the other tables), and a whole cycle with
  nothing drawn ends the call (the original goes round forever when no pixel left lies in both panes).
- **`VFX_window_fade(window, palette, intervals)`** (`0x00772435`): fades the screen's colors that the window uses
  to `palette`, in as many steps as the largest difference (a signed byte), reading and writing the screen through
  the driver's `DAC_read` and `DAC_write`, with `intervals / 65536` vertical blank waits a step. A step counter per
  color part decides each step (a Bresenham line). **The counters are set for one entry fewer than the colors used**
  (`n - 1` bytes from the start of the table, not the colors' own entries); the rest keep what the last fade left
  (kept, `docs/discoveries.md`). The direction table reuses the "seen" table's memory. FIX (A): with no driver it
  calls nothing (the game has none: the original calls through a null pointer), and a window of no pixels fades
  nothing (the original's count runs through 2^32). FIX (bug): a rate past 32 bits (`intervals >> 16` at least the
  largest difference) keeps its low 32 bits; the original stops on a divide error.
- **`VFX_color_scan(pane, list)`** (`0x007725b9`): the colors in the pane (not clipped to the window), each once, in
  the order met (rows from the top, each read from the right), into the list (4 bytes a color) if given; returns
  how many. A pane whose far edge comes before its near one reads one pixel of each row, or one row. FIX (A): a pixel
  outside the window's buffer reads as 0.
- **vfx.lib's `VFX_shape_scan`** (`0x0076f151`, with `ScanLine` `0x0076f466` and `FlushPacket` `0x0076f5ef`): the
  assembly sprite encoder the game's C++ one was copied from. It is the same but for the copy's bug: it keeps its
  place in the row, and works (`docs/sprites.md`). The port runs both through one encoder, as
  `VFX_shape_scan_lib`.
