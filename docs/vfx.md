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
table (whatever follows in memory ends the rows; the port reads 0 there, so the rows are empty: `docs/sprites.md`,
"Damaged shapes"). In a few packet files, entries have an offset of 0: their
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

### Structures

`Palette` (`src/Color/Color.h`), the fields with a meaning of their own:

| Field | Offset | Meaning |
|---|---|---|
| `paletteSize` | +0x08 | the .pal file's size |
| `bwPalette` | +0x0c | the black and white .pal file |
| `fadeDeltas` | +0x10 | a fade's start: each byte, the target less the colors |
| `extractPalettes` | +0x14 | the extra palettes (0x304 bytes each) |
| `fadeReady` | +0x1c | fadeDeltas is current |
| `fadeTarget` | +0x20 | -1 none, 0 the palette, 1 black and white, 2 a color |
| `fadeColor` | +0x24 | the color a fade goes to |
| `depthTables` | +0x28 | the depth table file |
| `depthTable` | +0x30 | the table for the camera's altitude |
| `numDepthHazeEntries` | +0x34 | 1 << the shift |
| `hazePaletteOffset` | +0x3c | numBitmapHazeLevels * 256: the second half of the fade tables |
| `paletteData` | +0x70 | the .pal file as read |
| `field74` | +0x74 | set to 0, never read |
| `colorRanges` | +0x88 | from the C++ heap |
| `fadeTables` | +0x94 | 256 bytes each |
| `hazeOne` | +0xa0 | 1 << hazeShift |
| `minHazeDepth` | +0xa8 | the current table's first depth |
| `maxHazeDepth` | +0xac | and its last |
| `maxAltitude` | +0xb4 | numDepthAtHazeLevelTables << altitudeShift |

`PaletteBlock` (`src/Color/Color.h`) holds the palette's colors: a .pal file's head (two 16-bit numbers, the second the
count of colors, and its RGB bytes).

`hazePercentAtDepth` keeps its last answer: the depths it holds for, and the percent. The statics are at 0x00794134
(min depth), 0x00794138 (max depth) and 0x007f09ac (the percent).

Globals: `palettePath` (0x007aaf3c) and `gamePalette` (0x007f09a8).

- `PaletteBlock::initRgbData` (0x006b2180): The .pal file's head and its colors, into memory taken the first time.
- `Palette::init` (0x006b2bc0): <palettePath><fileName>.fit's [Palette] block.
- `Palette::loadColorRanges` (0x006b2ee0): [Range0] to [RangeN-1]; the list is kept even when a block fails part way.
- `Palette::loadPalette` (0x006b3370): The palette read again into the memory it has.
- `Palette::loadTables` (0x006b30b0): The depth table, then the fade tables, then the "all fade" tables (<name>.tbl each).
- `Palette::savePalette` (0x006b34a0): Never called; preserved. The palette's colors as <paletteFileName>.pal: the head always 0 and 256 colors, then 256 colors whatever the count.
- `Palette::saveBWPalette` (0x006b3730): Never called; preserved. The black and white palette as <bwPaletteFileName>.pal, its file's 0x304 bytes.
- `Palette::saveExtractPalette` (0x006b39d0): Never called; preserved. The extra palettes as <exPaletteFileName>.pal.
- `Palette::saveFadePalettes` (0x006b3cf0): Never called; preserved. The fade tables as <fadeTableFile>.tbl, with no backup.
- `Palette::addFadePalette` (0x006b3be0): Never called; preserved. One more fade table, not set.
- `Palette::removeFadePalette` (0x006b3c50): Never called; preserved. Meant to take out fade table `which`: it keeps the first ones instead (removeEntry).
- `Palette::addExtractPalette` (0x006b3d90): Never called; preserved. One more extra palette, not set.
- `Palette::removeExtractPalette` (0x006b3e00): Never called; preserved. Meant to take out extra palette `which`: it keeps the first ones instead (removeEntry).
- `Palette::recalculateDepthVsHazeInfo` (0x006b2a40): The depth table for an altitude (the last for any at or past the top), its first and last depths; the haze cache is emptied.
- `Palette::getHazePalette` (0x006b2400): Fade table `level` (1 up, capped at the count); a negative level, the same in the second half; 0, none.
- `Palette::hazePercentAtDepth` (0x006b2550): How hazed a depth is, out of hazeOne: 0 nearer than the table's first depth, all of it past its last, else a step found by halving through the table. The last answer is kept with the depths it holds for.
- `Palette::depthHazedShadePalette` (0x006b2310): The fade table for a shade (0 to 255) at a depth.
- `Palette::depthHazedShade` (0x006b2380): A color range's entry for a shade (0 to 255) of up to `maxColor` steps (0: the range's own), hazed for a depth.
- `Palette::findColorRange` (0x006b2460): The first range from its base to base + maxHazedColor holding the color, or -1.
- `Palette::findLightToDarkColorRange` (0x006b24d0): As findColorRange, among the ranges lit and depth cued.
- `Palette::fadeToPalette` (0x006b26a0): The colors moved `amount` (up to 1, which it is cut to) of the way from the palette to another .pal file's. Quirks (kept, docs/vfx.md): each entry's three colors all move by its first-entries' distance (the distances are per byte, read per entry), and the last entry is left.
- `Palette::fadeToColor` (0x006b2830): The colors moved `amount` (up to 1) of the way from where they are when the fade starts to one color. Quirk (kept): a new color only starts a new fade when all three of its parts differ from the last one's (and a part of 128 or more never matches).
- `Palette::activate` (0x006b2ac0): On screen: 1, extra palette `extract` (none past the last); 2, the black and white one (its file from the start, head included: kept); anything else, the colors.
- `Palette::tweakPalette` (0x006b2b40): `count` colors set from `start` (each entry's index taken as a byte) in gamePalette's colors, whichever palette it is called on.

## The C runtime's `_ftol`

Every float-to-int cast in the game calls `_ftol` (`0x00760258`), which truncates to a **64-bit** integer and keeps
the low 32 bits. So a value past 32 bits wraps instead of saturating (-3e9 becomes 1,294,967,296), and NaN or a value
past 64 bits gives 0. The port's `crt_ftol` (`src/crt/ftol.h`) does the same; every ported cast goes through it.

## Polygons (vfx3d.asm, MC1-33)

`src/Vfx/vfx3d.cpp`. Seven routines from `0x00772648`, all on one edge walker; a polygon is a list of `SCRNVERTEX`
(24 bytes: x, y, color, u, v, and a w never read), x and y in pixels from the pane's clipped corner, the rest in
16.16 fixed point.

- **The clip box:** the pane cut to the window (left and top at least 0, right and bottom at most the window's last
  pixel); nothing is drawn when it is empty. The stride is the window's width.
- **The scan:** each vertex is tested against the box's four sides. If every vertex lies past one same side, nothing
  is drawn; nor if the top and bottom rows are the same. The top vertex is the last one with the smallest y (`<=`,
  starting from 32,767); a vertex past the left or right side turns on span clipping (flat, Gouraud and the dithered
  pair only clip spans then; translate and map always do).
- **The edges:** the left edge walks back from the top vertex through the list, the right one forward, both
  wrapping. A first edge entirely above row 0, or flat, is skipped; one that runs up stops the draw (but in
  `VFX_dithered_Gouraud_polygon`, which has no such test: kept). Later edges are taken as they come: one that runs up
  stops the draw, a flat one takes a row. x is stepped as `(dx << 32) / (dy << 16)` with **dx cut to 16 bits**, so
  an edge wider than 32,767 pixels steps the wrong way (kept); colors, u and v as `(d << 16) / (dy << 16)` over 48
  bits. Values start at `v + 0x8000` (x at `(x << 16) + 0x8000`).
- **Rows:** from the top row (or row 0, the edges advanced by the rows cut) to the bottom one (or the box's last).
  Each row: the span, then a row down; an edge whose rows ran out is replaced by the next one, which starts again
  from its vertex; on the last row both edges just step on, even past their ends.
- **Divide errors:** the divisor is the rows (or pixels) shifted up 16 within 32 bits, so an edge or span of
  65,536 or more loses its count's top bits, and a step that no longer fits 32 bits (or a divisor of 0) crashes the
  original with a divide error. FIX (bug): the port stops drawing there,
  having drawn the same rows.
- **`VFX_flat_polygon(pane, count, list)`** (`0x00772648`): the first vertex's color, `(c + 0x8000) >> 16`.
- **`VFX_Gouraud_polygon(pane, count, list)`** (`0x00772b0e`): the color stepped across each span by
  `(cR - cL) / width`, kept in 24 bits (8 of color, 16 of fraction), so colors past 255 wrap.
- **`VFX_dithered_Gouraud_polygon(pane, dither, count, list)`** (`0x00773372`, never called; preserved): the color
  stepped once per pair of pixels (`(cR - cL) / (width / 2)`, or over 1 for widths under 2), the dither added to the
  even pixels' and 0 to the odd ones', the two swapped every row (also on rows with no span, and once more when the
  rows cut at the top are odd). A clipped span starts on the pair and parity of its first visible pixel.
- **`VFX_illuminate_polygon(pane, dither, count, list)`** (`0x0077419e`, never called; preserved): as the dithered
  one, but each color is **added** to the pixel. Pixels are added two at a time as a 16-bit number (from an even
  address, after a single first pixel at an odd one), so an even pixel that passes 255 carries 1 into the next
  (kept). A clipped span cut by an odd number of pixels starts its pairs at once, odd address or not. Unlike the
  dithered one it does stop on a first edge that runs up.
- **`VFX_translate_polygon(pane, count, list, table)`** (`0x00773c30`): every pixel replaced by `table[pixel]` (the
  game's shadows and darkened screens).
- **`VFX_map_lookaside(table)`** (`0x00774a68`): copies 256 bytes to the map's lookaside table (`0x007a9b8c`); it
  stays until the next call.
- **`VFX_map_polygon(pane, count, list, texture, mode)`** (`0x00774a88`): the texture (a `WINDOW`) mapped by u and v.
  Each span steps u and v by `d / width`; each pixel moves through the texture by one of four steps, picked by
  whether u's and v's 16-bit fractions carried: the whole steps, plus 1 (or -1 going left) for u, plus a row (or
  minus one) for v. The whole v step's rows are worked out in 16 bits (`stride * vint` cut to a signed 16-bit
  number, kept: a texture of more than 32,767 bytes stepped many rows at once wraps), and a negative step with a
  fraction rounds its whole part toward 0. Modes: 0 copies, 1 through the lookaside, 2 copies all but 255
  (transparent), 3 through the lookaside then skips 255. Rounding can step a texel or two past the texture's edge.
  FIX (A): a texel outside the texture reads as 0 (the original reads the memory after it), and a mode past 3 draws
  nothing (the original jumps through the bytes after its four-entry table).
- **FIX (A), all seven:** no vertices (a count of 0 or less) draws nothing (the original's scan runs on through
  memory), nor do vertices all below row 32,767 (the original uses the top vertex of its last call); a pixel outside
  the window's buffer is not written (as the rest of VFX); an illuminated pair half past the buffer adds its first
  pixel only.

**The draw list's polygons** (`src/Engine/cepoly.cpp`): `PolyElementData` (0xbc bytes: the count, 6 vertices, flags,
the texture and its size, a table), `PolyElementData::init` (`0x00654610`: clears the count, the flags, the texture
and the table; the vertices and status bar values stay), `Element`'s constructors (`0x006b18d0` from an integer
depth; `0x006b18f0` from a float, rounded down and cut to 16 bits), `PolygonElement`'s (`0x006b1d40`, copies the
data) and `PolygonElement::draw` (`0x006b1db0`), into `globalPane` (`0x007f09c8`): a status bar
(`AG_StatusBar` between the first two vertices) if asked; no texture: translated through the table if there is one,
else Gouraud; a texture: translated if asked and there is a table, nothing if `noTexture`, else mapped through
`textureWindow` (`0x007f0970`, set to the texture), mode 3 with the table as lookaside or mode 2. The rest of the
draw list (`ElementBuffer`, `ElementPool`, the other elements) is in `docs/drawlist.md` (MC1-36); the code that builds
polygons (the camera, the tactical map, the briefing and logistics screens) comes with its own stories, so the game's own
polygons aren't in the tests yet.

## Ellipses (MC1-34)

`src/Vfx/vfx_ellipse.cpp`. vfx.lib's `VFX_ellipse_draw` (`0x0076fe90`, never called; preserved) and
`VFX_ellipse_fill` (`0x007701d1`, two callers in the game), and the game's own copies in `vfx_ellipse.cpp`,
`AG_ellipse_draw` (`0x006b6580`) and `AG_ellipse_fill` (`0x006b6970`). All take (pane, cx, cy, a, b, color): radii
`a` across and `b` down around the center, from the pane's corner.

- **The walk:** a midpoint ellipse in 32-bit numbers that wrap: `b²`, `2b²`, `a²`, `2a²`, `d = a²/4 + b² - a²b`
  (`a²/4` an unsigned shift). From the top (x 0, y b), x steps until `2b²x` passes `2a²y`, y stepping down when `d`
  is not negative; then `d` is moved on by `((a² - b²)/2 + (a² - b²) - 2b²x - 2a²y) / 2` (arithmetic shifts) and y
  steps down to 0, x stepping when `d` is negative. Each point is mirrored to all four quarters, so the points on
  the axes are drawn twice.
- **A radius of 0** draws `VFX_line_draw(pane, cx - a, cy - b, cx + a, cy + b, 0, color)` instead, and returns its
  result (which for such a straight line is whatever was on the original's stack, above).
- **The VFX pair:** the pane clipped to the window as the other routines (-1, -2); the center moved by the pane's
  corner as it is (`x0`, `y0`, even below 0). The draw sets each point inside the box; the fill sets each point's row
  from -x to +x, cut to the box (a span wholly left or right of it draws neither row, nor does a lower row above
  the box; a lower row below it goes on to the upper one). They return what the walk leaves in eax: the last
  `2a²y - a²`.
- **The AG pair:** no window check, and the center moved by the box's corner (`x0` and `y0` taken up to 0), so a
  pane that starts left of or above its window draws the ellipse shifted (kept). A color that `SpecialColor` marks
  (AlphaPal.ini's, `docs/sprites.md`) is drawn through `AlphaTable` (`AlphaTable[color][pixel]`); the points (and
  for the fill the row) on the axes go through it twice (kept). Nothing returned.
- **FIX (A):** a fill's span of no pixels (an inside-out pane, which only the AG pair lets through, or a center at
  the 32-bit edge) draws nothing; the original's count runs through 2^32. A color past `SpecialColor`'s 280 entries
  is a plain one (the original reads the memory after the table). Pixels outside the window's buffer aren't written.

## Scrolling and rows (MC1-34)

- **`VFX_pane_scroll(pane, dx, dy, mode, parm)`** (`0x0076fc93`; the game scrolls one pane 10 rows up). The pane's
  size is taken as it is, not clipped (-2 for no width or height). Mode 0 (anything but 1): unless the move is
  smaller than the pane both ways (`|dx| < width`, `|dy| < height`, `|INT_MIN|` taken as itself), the pane is wiped
  to `parm`'s low byte and `VFX_pane_wipe`'s result returned. Otherwise the pane is copied onto itself moved, then
  the eight copies a whole pane away in each direction (`VFX_pane_copy` with `parm` as the fill, so the uncovered
  part takes the color, or keeps what it had with `NO_COLOR`). Mode 1: with `parm` 0, the size a buffer needs
  (width times height) is returned; else the pane is copied into `parm` (a window of the pane's size), the moves
  taken modulo its size (sign of the move), and the same nine copies made from the buffer with no fill, so the
  pixels wrap round. Returns 0. **The wipe path spoils the caller's registers:** the color is pushed as 16 bits and
  32 are taken back, so the routine pops its saved `es`, `edi`, `esi` and `ebx` 2 bytes out (es = 0). The port
  can't and needn't copy that; the game's one call never moves a pane that far.
- **`VFX_line_to_pane(pane, y, source, count)`** (`0x00771685`, the picture readers' row copy): `count` bytes into
  row `y` from the pane's left edge (not clipped to 0), the row and count cut to the clipped box. Returns -1, -2,
  the negative amount past the box when the row misses it, else 0 (the original returns the row's address; nothing
  reads it). FIX (A): a count of 0 or less that reaches the copy copies nothing; the original copies through 2^32.
- **`VFX_shape_remap_colors(table, shape)`** (`0x0076f3d4`, never called; preserved): every color in the shape put
  through `VFX_shape_lookaside`'s table in the table itself (runs' colors and literal pixels; skips untouched).
  Returns 0. The row count is found as the other shape routines': the edges compared as signed numbers, then their
  32-bit difference counted (a damaged header with `ymax + 1` wrapping is skipped).

## Rotation and the math (MC1-34)

`src/Vfx/vfx_math.cpp`.

- **`VFX_Cos_Sin(angle, &cos, &sin)`** (`0x007712e3`): angles in tenths of a degree, 16.16 results, from a 901-entry
  table of the cosine of 0 to 90 degrees (`0x007704cf`, `round(cos * 65536)`, kept in the source as the exe has it:
  `costable.inc`), mirrored for each quarter. The angle is brought into 0 to 3,600 by adding or taking off 3,600
  (an angle above 3,600 that's a whole number of turns becomes 3,600, the same as 0). Returns the cosine.
- **`VFX_fixed_mul(a, b, &result)`** (`0x0077139b`, never called; preserved): bits 16 to 47 of `a * b + 0x8000`;
  returns it too.
- **`VFX_point_transform(in, out, origin, angle, xScale, yScale)`** (`0x007713c1`): the point scaled and turned about
  the origin. Each offset from the origin is shifted to 16.16 in 32 bits (one past 32,767 pixels wraps, kept),
  multiplied by its scale keeping the high 32 bits rounded, then by the cosine and sine as `VFX_fixed_mul`:
  `x' = xc - ys`, `y' = yc + xs`, plus the origin. Returns the last product (`ys`).
- **`VFX_shape_transform(pane, table, shape, x, y, buffer, angle, xScale, yScale, flags)`** (`0x0076e42d`, never
  called; preserved). Its `angle` is in tenths of a degree, as `VFX_Cos_Sin`'s is. Unscaled and unturned it is `VFX_shape_draw` (`VFX_shape_translate_draw` with flags bit 0)
  and returns its result. Otherwise the shape is drawn into `buffer` (a window of the shape's width and height)
  with its least corner at 0, after the buffer is wiped to 255 (bit 1: neither, the buffer already holding it; bit 0:
  through the lookaside). Its four corners are turned about its origin by `VFX_point_transform`, moved to (x, y) and
  by the pane's corner (as it is), and the quad between them filled from the buffer as `VFX_map_polygon` mode 2
  does, with its own copy of the code (`0x76e763` on): 255 left clear, the four texel steps, v's rows in 16 bits.
  The differences: the corners are in the window's pixels and clipped to the box in them; u and v are whole texels,
  so their edge steps are worked out as x's (cut to 16 bits); an edge that runs up is taken, first or later (no
  stop); a span's left cut moves u and v by `(step * (cut << 16)) >> 16`. Returns -1 or -2 as the other routines,
  else 0 (the original returns what its registers held; nothing reads it).
  FIX (A): a texel outside the buffer reads as 0; corners all below row 32,767 draw nothing (the original's top
  corner is left unset). FIX (bug): an edge or span whose step overflows (a scale of thousands) stops the draw
  where the original stops on a divide error.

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
- `test_polygons.py` (`diff_polygons`): 3,000 polygons (random, convex, crossing themselves, points, slivers, flat
  edges, all on one row, repeated vertices, 1 and 2 vertices, coordinates up to 2^30, edges and spans whose steps
  overflow) through random panes in windows of random pixels, each drawn by all six routines (the map in its four
  modes, through the lookaside), the whole window compared; where the original stops on a divide error the rows
  before are compared. Then 300 `PolygonElement`s built and drawn on both sides (with and without a texture and a
  table, every flag), `Element`'s float depths and `PolyElementData::init`. Textures sit in zeros on the original's
  side, which is what the port reads past them.
- `test_vfx_math.py` (`diff_vfx_math`): `VFX_Cos_Sin` on every angle over 20 turns and random ones to the 32-bit
  extremes; 300,000 `VFX_fixed_mul` and `VFX_point_transform` calls from every class of number.
- `test_ellipses_scroll.py` (`diff_ellipses_scroll`): 20,000 ellipses (all four routines; radii 0 to thousands, both
  signs, lopsided; random `AlphaTable` and `SpecialColor`), scrolls (both modes, moves past the pane and at the
  32-bit edges, buffers compared) and row copies, into random panes of windows of random pixels.
- `test_shape_transform.py` (`diff_shape_transform`; `_all` for all 65,775 tables, about 30 minutes, the default the
  first 3,000): three random shapes of each shape table turned and scaled
  (angles all the way round, scales 0 to 4, negative and of thousands, every flag), window and buffer compared;
  a shape of each recolored in place, the table compared.

## What the rest of VFX holds, and the order

With MC1-35 every routine of `vfx.lib` is ported (here, the fonts' in `docs/fonts.md` and the pictures' in
`docs/pictures.md`), and `Color.cpp` but `cycleColors`. The order the stories took it:

1. ~~**Fonts and text**~~: done in MC1-29 (`docs/fonts.md`).
2. ~~**The game's C++ shape drawing**~~: done in MC1-30 (`docs/sprites.md`): `vfx_translatedraw.cpp`,
   `vfx_transform.cpp`, `fastshp.cpp`, `vfx_map_polygon.cpp`, `vfxtile.cpp`, `encode_vfx.cpp`, `AlphaPalette.cpp`
   and `sprite/vfxshape.cpp`.
3. ~~**Polygons**~~: done in MC1-33 (above): the seven `vfx3d.asm` routines and the draw list's `PolygonElement`.
4. ~~**Ellipses and the rest**~~: done in MC1-34 (above): the ellipses, `VFX_pane_scroll`, `VFX_line_to_pane`,
   `VFX_shape_remap_colors`, the math and `VFX_shape_transform`.
5. ~~**Pictures**~~: done in MC1-35 (`docs/pictures.md`): the GIF, PCX and IFF readers and `Engine/Writegif.cpp`.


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

## The VFX functions' comments (`src/Vfx/` routines and structs, MC1-141)

Struct fields (the offset and what the header says the field holds):

### WINDOW (`vfx.h`)

| Field | Offset | Meaning |
|---|---|---|
| `x_max` | +0x04 | wnd_x1: the width less 1 |
| `y_max` | +0x08 | wnd_y1: the height less 1 |

### FONT (`vfx.h`)

| Field | Offset | Meaning |
|---|---|---|
| `version` | +0x00 | "1." and two zeros |
| `char_count` | +0x04 | the offsets' count (140, 280 or 770); not read by the drawing |
| `font_background` | +0x0c | not read by the drawing |
| `char_offset` | +0x10 | (the drawing reads 256, past the table when it is shorter) |

### SCRNVERTEX (`vfx3d.h`)

| Field | Offset | Meaning |
|---|---|---|
| `w` | +0x14 | (not read) |

Functions not named above:

- `VFX_shape_resolution` (0x00771f30): The width in the high 16 bits, the height in the low.
- `VFX_shape_minxy` (0x00771f64): xmin in the high 16 bits, ymin in the low.
- `VFX_character_draw` (0x007714bb): The character with its top left at (x, y) in the pane, clipped to it. With a translation table each pixel is looked up in it and an entry of 255 is left out; without, every pixel is copied, 0 included. Returns the character's width, drawn or not (the step to the next), or -1 or -2.
- `VFX_string_draw` (0x0077164e): Each character at x, x moved on by what VFX_character_draw returns. Returns the last one's result. The first byte is drawn before the end is checked, so an empty string draws character 0 (kept). FIX (bug): it stops there; the original goes on to the byte after the string's end, and draws on until a 0 (docs/fonts.md).
- `(VFX_describe_driver` (0x007a80cc): set only by VFX_register_driver, which nothing calls; they are all null in the game.
- `_VFX_shape_scan` (0x0076f151): is in Vfx/sprites.h)
- `AG_pixel_write` (0x006b6ed0): A pixel at (x, y) in the pane, only strictly inside it: a pixel on the pane's own edges is left out. The window isn't checked (FIX (A): a pixel outside its buffer is dropped, docs/sprites.md).
- `DrawTransparent` (0x006b6f20): The top left width by height of `source` copied into the pane at (x, y) from its corner (as clipped to 0), each byte but 255 (transparent). Returns 0, or 1 when the block is wholly outside the pane. The original has an MMX loop (Processor 2) and a 4-byte one; both copy the same pixels (docs/sprites.md).
- `AG_shape_transform` (0x006b7220): The shape filled into tempBuffer (as large as the shape: nothing is drawn for one of 360 by 360 or more), then CopySprite'd to (x, y) at full size or half, mirrored or not.
- `AG_shape_translate_transform` (0x006b73f0): (AG_shape_translate_transform): as AG_shape_transform, recolored through lookaside.
- `CopySprite` (0x006b75c0): A width by height block of `source` blended into the pane at (x, y) from the pane's corner (its corner as clipped to 0, not its own), each pixel AlphaTable[source * 256 + screen]: at full size, or every second pixel of every second row (half size), mirrored when `flip`. docs/sprites.md for its clipping and quirks.
- `AG_shape_translate_draw` (0x006b83d0): As AG_shape_draw, each pixel through lookaside.
- `VFX_nTile_draw` (0x006b89b0): A terrain tile with its origin at (x, y) from the pane's corner (as clipped to 0). `table` picks how: 0 copies the pixels, -1 fills them with color 0x10, anything else is a recolor table (the haze palettes). Returns 0, or 0xcdcf0001 when the tile is wholly outside the pane.
- `InitAlphaLookup` (0x006b51b0): Each listed color's row: for each screen color j from 10 to 245, the palette color nearest screen * destination + source color * source alpha; or, when both alphas are 0, 255 * screen / (255 - source color) (a "light"). Screen colors 0 to 9 and 246 to 255 become 255. Rows 0 and 255 leave the screen as it is; a color not listed becomes itself. `palette` is in 6-bit steps.
- `FindClosest` (0x006b55d0): The palette color from 10 to 245 nearest (r, g, b), weighing red 39, green 51 and blue 10; the first of equals.
