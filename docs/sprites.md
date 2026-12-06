# The game's sprite drawing

The game draws its sprites, terrain tiles and a few interface pieces with its own C++ code (inline assembly in the
original), layered over the VFX library (`docs/vfx.md`). These are the routines, the formats they read and their
quirks. All of them are ported by behavior (`src/Vfx/`, `src/sprite/`) and checked pixel for pixel against the
original in the emulator by `tests/differential/test_sprites.py` (`diff_sprites`).

| Original file | Routines | Port |
|---|---|---|
| `vfx_translatedraw.cpp` | `AG_shape_draw` `0x006b7f00`, `AG_shape_translate_draw` `0x006b83d0`, `AG_shape_lookaside` `0x006b83c0` | `src/Vfx/vfx_translatedraw.cpp` |
| `vfx_transform.cpp` | `AG_shape_fill` `0x006b7930`, `AG_shape_translate_fill` `0x006b7be0`, `AG_shape_transform` `0x006b7220`, `AG_shape_translate_transform` `0x006b73f0`, `CopySprite` `0x006b75c0` | `src/Vfx/vfx_transform.cpp` |
| `fastshp.cpp` | `fastShapeDraw` `0x006b5dd0` | `src/Vfx/fastshp.cpp` |
| `vfx_map_polygon.cpp` | `AG_pixel_write` `0x006b6ed0`, `AG_StatusBar` `0x006b6d00`, `DrawTransparent` `0x006b6f20` | `src/Vfx/vfx_map_polygon.cpp` |
| `vfxtile.cpp` | `VFX_nTile_draw` `0x006b89b0` | `src/Vfx/vfxtile.cpp` |
| `AlphaPalette.cpp` | `InitAlphaLookup` `0x006b51b0`, `FindClosest` `0x006b55d0`, `AlphaTable` `0x007f09d0`, `SpecialColor` `0x008021d0` | `src/Vfx/AlphaPalette.cpp` |
| `sprite/vfxshape.cpp` | `Shape::init` `0x006b4f50` | `src/sprite/vfxshape.cpp` |
| `encode_vfx.cpp` | `VFX_shape_scan` `0x006b5670` and its two helpers (never called; preserved) | `src/Vfx/encode_vfx.cpp` |

The writes all go through `sprites::Canvas` (`src/Vfx/canvas.h`): a pixel outside the window's buffer is dropped
and one read from outside it is 0. Several routines can reach one row or column past their window, or far past it
with odd arguments; the original writes into whatever memory is there. FIX (A), as the standing rule in
`docs/fixes.md` says.

## The blend table (AlphaPalette.cpp)

`AlphaTable` is 280 rows of 256: row `c`, column `s` is what screen color `s` becomes under color `c`.
`InitAlphaLookup(palette)` builds it from `AlphaPal.ini`, opened as a `File` (so the disk or a FastFile).
- **Reading the file:** lines starting with `#`, `;`, a newline or nothing are skipped. The rest are
  `index r g b source destination`; reading stops at a line `sscanf` finds nothing in.
- **Errors:** an index outside 0..279 is fatal ("Invalid index field"), as is a line it can't read ("Invalid data").
  A "light" (both alphas 0) with a component of 255 is fatal too, since it would divide by 0.
- **Rows 0 and 255** leave the screen as it is. An unlisted row maps every color to its own index.
- **A listed row:** screen colors 0 to 9 and 246 to 255 become 255. The others become the palette color nearest to
  `screen * destination + color * source`. For a light, they become `screen * 255 / (255 - color)` instead. The
  palette is in 6-bit steps, times 4, clamped to 0..255 and taken back to 6 bits.
- **`FindClosest`** searches colors 10 to 245, weighing red 39, green 51 and blue 10. It keeps the first of equals
  and stops at an exact match.

FIX (A): after an invalid index the port goes on to the next line. The original's `Fatal` returns in a release
build, and it then writes that line's entry outside the tables.

## VFX shapes drawn by the game (vfx_translatedraw.cpp, vfx_transform.cpp)

These read the VFX shape tables (`docs/vfx.md`): a header (bounds, origin, the box) and rows of RLE tokens. A token
of `2n` repeats the next byte `n` times, `2n+1` copies `n` bytes, 1 skips the next byte's count of pixels, and 0
ends the row. A shape whose rows start with the word 3 is an alpha shape: its pixels blend through `AlphaTable`.

**The clip.** The pane's near edges are taken as at least 0. Its far edges are taken as at most the window's
**width and height**, not its last column and row, so a shape can write one column or row past the window. The
edge tests are unsigned. A shape cut by the pane goes through a slower path that tests each pixel.

**`AG_shape_draw`** draws the shape at `(x, y)` in the window's pixels.
- Alpha shapes are placed one pixel right of plain ones. Their bottom test also counts one row less.

**`AG_shape_translate_draw`** is the recolored draw: each pixel goes through `lookaside`, which
`AG_shape_lookaside` sets.
- **Its right edge** is tested one pixel further in than the plain draw's (`jae` against `ja`).
- **A cut run alternates colors.** When the shape is cut, a run's color is recolored again for each pixel written,
  so the k-th pixel is the color put through the table k times. The cut fill does the same.
- **Alpha runs.** In a recolored alpha shape, only a run's first pixel blends with the run's color. The rest blend
  with color 0, which is AlphaTable's row 0, so they leave the screen as it is. Cut, the color is zeroed only after
  a pixel is written.
- **Cut at the bottom, an alpha shape loses its blending.** The bottom clip of the alpha path jumps into the plain
  path (`0x006b8870` to `0x006b849e`), so the shape is drawn as a plain recolored one.
- **The address test (FIX (A)).** In the cut path, after a skip token, the original goes on only when the screen's
  address is `0x8xxxxxxx`; otherwise it returns. Windows 9x put DirectDraw surfaces there, so there the shape drew
  whole. On Windows NT and later, a recolored shape cut by an edge stops at its first transparent gap. The port
  always goes on, as on the machines the game was made for.
- **No rows (FIX (A)).** A shape of no rows draws nothing; the original's row count runs through 2^32.

**`AG_shape_fill`** and **`AG_shape_translate_fill`** draw like the plain draws, with no alpha, but write their
skips as 0.
- A skip count of 0 writes 256 zeros.
- The recolored fill's far edges are one pixel further in, like the recolored draw's.

**`AG_shape_transform(pane, table, n, x, y, temp, flip, full)`** (and `_translate_`, which recolors) fills the shape
into `temp`, a buffer of the shape's own size, then blends it into the pane with `CopySprite`.
- **Placement.** At full size, the shape's own box is placed at `(x, y)`, or mirrored about `x`. At half size, it
  is placed at half the box's offsets.
- **Size limit.** Nothing is drawn for a shape of 0x1fa40 pixels (360 by 360) or more, the size of the game's
  `tempBuffer`.

**`CopySprite(pane, source, x, y, w, h, flip, full)`** blends a block into the pane, each pixel
`AlphaTable[source * 256 + screen]`.
- **Coordinates** count from the pane's corner as clipped to 0.
- **Half size** takes every second pixel of every second row.
- **A top clip** steps through the source by the width left after the left clip, not by the source's own width.
  At full size with both clips, the rows are read skewed.
- **Mirrored half size** starts from the end of the second row, so it reads the odd rows.

## The interface's blends (vfx_map_polygon.cpp)

**`AG_pixel_write`** writes a pixel only strictly inside the pane: one on the pane's own edges is left out. It
never checks the window (FIX (A): a pixel outside the buffer is dropped).

**`AG_StatusBar(pane, x0, y0, x1, y1, color, fill)`** draws the health and progress bars, in the window's pixels.
- **The frame** is darkened through AlphaTable's row 264.
- **The inside** shows the first `fill + 1` pixels through `color`'s row. The game passes 0x109 and 0x10a.
- **Backward bars.** With `x0` past `x1` the two are swapped and the fill is negated.
- **Clipped frames.** The frame's top and bottom rows are the bar's own, so a bar cut by the pane loses them.
- Nothing is drawn for a bar less than 3 pixels wide.
- FIX (A): a color past the table's 280 rows fills nothing.

**`DrawTransparent(pane, sourceWindow, x, y, w, h)`** copies a block, leaving its 255 bytes.
- It returns 1 when the block is wholly outside the pane, else 0.
- The original has an MMX loop (when `Processor` is 2) and a 4-byte one. Both copy the same pixels; the port has one.
- FIX (A): a block of no width or height draws nothing. With a pane whose far edge is before its near one, the
  original's width goes negative and its loop runs through 2^32.
- FIX (A): a byte outside the source window's buffer is taken as transparent.

## Terrain overlay tiles (fastshp.cpp)

`TerrainBlock::drawOverlay` (`0x00749860`) draws the overlays on the terrain (roads, rubble, cliff edges) with
`fastShapeDraw`, from the tile packets (`data\tiles\*.PAK`). It draws only items that start `"DNAH"`.

**The format.** An item is a table: `"DNAH"`, a count (always 1), and an offset per shape (4 bytes, from the table;
16). The shape at that offset holds:
- `"DNAH"`;
- the origin, as two signed 16-bit numbers;
- the rows (16 bits), then the width less one (16 bits);
- a 16-bit offset per row, from the shape, two more than the rows;
- the rows.

A row is tokens. A byte below 0x80 is a run: that many pixels of the next byte, where 255 leaves them. A byte from
0x80 is a literal: that many less 0x80 bytes. A row ends when its pixels reach the width plus one.

A shape whose first row starts with the word 1 is an alpha shape: its pixels blend through `AlphaTable`. None of
the game's 2,343 overlay tiles is one; the test draws a third of them again made into one.

`fastShapeDraw(pane, table, n, x, y, recolor, unused)` places the origin at `(x, y)` from the pane's corner (as
clipped to 0), recolored through `recolor` when it isn't null. Its quirks:
- **The rows are taken one late.** The row offsets advance a row behind: the first row drawn is drawn twice, every
  later row shows the row above it, and the last row's data is never used. Kept.
- **A shape cut on the left isn't cut on the right.** Only one side is clipped. A wide shape running off both sides
  of the pane writes past its right edge, to the window's edge and on into the next row.
- **Recolored literals** leave 255 after recoloring. Plain literals have no transparent color.
- **The recolored literal across the left edge** is written one pixel right, with no transparent color, and the next
  token then writes over its last pixel.
- FIX (A): a literal of no pixels draws nothing; the original's plain and alpha loops count down through 2^32. A row
  whose data runs past its end stops there.

Each of the two zoomed packets (`GTILES90.PAK`, `TILES90.PAK`) holds one empty item: a table of one shape whose
offset is the item's own end. Drawing it would read past the item. The test leaves it out, and whether the game ever
draws it is for the terrain story.

## Terrain tiles (vfxtile.cpp)

`TerrainBlock::draw` (`0x007495e0`) draws the ground with `VFX_nTile_draw(pane, tile, x, y, mode)`, from the same
tile packets (every item that isn't a DNAH one: 13,975 of them).

**The format.** A tile holds:
- four bytes: the origin x and y, the rows and the width;
- a 4-byte offset per row (from the tile), and one more;
- each row: its x offset (a byte), then its pixels.

**The mode** picks what is drawn:
- 0 copies the pixels;
- −1 fills them with color 0x10;
- anything else is a recolor table (the game's haze palettes).

The tile is placed from the pane's corner (as clipped to 0). It returns `0xcdcf0001` when the tile is wholly
outside the pane, else 0.
- **Clear of both side edges**, the rows are read one after another from the first visible row's offset, and none is
  clipped sideways.
- **Otherwise** each row is found by its own offset and clipped to the pane.
- FIX (A): a pane whose bottom is above its top draws nothing; the original's fast path counts its rows down through
  2^32. A recolored row of one byte (no pixels) draws nothing; the original's loop counts down through 2^32.

## Shape::init (sprite/vfxshape.cpp)

`Shape` holds a shape table for the sprite manager. MechCommander 2's names: `frameList` +0, `stupidHeader` +4,
`lastTurnUsed` +8, `next` +0xc, `owner` +0x10.

`init(block, owner, size)`:
- **Where the table is.** A block starting `"1.10"` is the table. Otherwise the block is kept as `stupidHeader` and
  the table starts 6 bytes in.
- **The result.** A count of 0 returns −1, with the table kept and the owner not set. Otherwise the owner is set,
  then the first offset is checked:
  - past the block's size: the table is dropped, −3;
  - not `8 * count + 8`: the table is dropped, −4;
  - otherwise 0.

## Shapes whose offset is 0

The game's shape tables hold 22,229 entries whose offset is 0, in 1,159 tables, all in `SHAPES.PAK` and
`SHAPES90.PAK` (plus one in `railsmoke.shp`). Most are tables where only shape 0 is real. Such an entry's header is
the table's own `"1.10"`, count and first offsets, and its rows are the table's bytes; 104 of them are larger than
the test's window.

**Does the game draw them?** The draw path never looks at the offset, so it draws whatever entry it is asked for:
- `VFXElement::draw` (`0x006b1fd0`) draws shape `frame`, clamped to the table's count less one when the element is
  made (`0x006b1ee0`).
- `DeltaElement::draw` (`0x006b1c90`) draws shape 0 and shape `k + 1`, clamped to the count less two.
- The frame is the appearance's: `VFXAppearance::update` (`sprite/Actor.cpp`) advances it up to the frame count of
  the object's current state, from the object's data, then wraps it or holds it on the last frame.

So an offset-0 entry is drawn exactly when an object's state has more frames than its table has real shapes.
**Settled (MC1-44, `appearance.md`, "Shapes whose offset is 0"):** 36 states reach one, each time the table's last or
only entry: three VFX appearances for sure (shape packets 476, 477, 596), and vehicles and a building whose
animation MC1-48 ports and confirms. `tools/analysis/appearance_frames.py` lists them.

The port draws these entries as the original does: the same pixels inside the window (`diff_sprites_all` draws every
one of them), nothing outside it.

## Damaged shapes (MC1-37)

The original reads a shape table as its offsets and tokens say, and never checks them against the table's size: a
shape whose data lies past the table, whose rows have no end, or whose box is wrong reads on through whatever memory
follows the table, and its rows paint where the tokens say, past the shape's box and the window. The game's own
tables hold such shapes: placeholders whose offset is the table's end or whose header is its last 24 bytes
(`docs/vfx.md`, Shapes), and a few whose header claims thousands of rows (`test_shape_transform.py` counts them).
On the game's memory that reads garbage; in ours it can only crash. So, FIX (A), in every reader of shapes and tiles
(the VFX routines, the game's own `AG_shape_*`, the overlay and terrain tiles, the shape helpers):

- **Reads stay inside the table.** Whatever loads a table registers its block, `sprites::registerTable(base, size)`
  (`Vfx/canvas.h`, `Vfx/shapetable.cpp`), and each reader reads through a `TPtr`: a position in the registered range
  holding the table pointer, which reads 0 outside it. Past the table (or before it) every row is empty, so a draw
  stops there; a table nobody registered reads as all 0s and draws nothing, which shows up at once as a missing
  sprite, not a crash. Tiles are registered the same way.
- **Writes stay inside the window's buffer** (`sprites::Canvas`, as the game's routines already did, MC1-30), and
  inside the table for the routines that write into it (`VFX_shape_set_colors`, `VFX_shape_remap_colors`).
- **Counts stay inside the table:** `VFX_shape_colors`, `_list` and `_palette_list` copy or list only the entries
  inside it, so a damaged count can't run through the caller's array.
- **`AG_shape_transform`:** a box whose area wraps in 32 bits draws nothing (it passes the original's size test).

On every intact shape the pixels are the original's (the sweeps below compare every shape the game ships).

**Holding a table.** `sprites::TableHold` registers a block and forgets it when it is released or destroyed, so a
free without a forget is hard to write: `Shape` holds its file block from `Shape::init` (released when `init` drops
the table, or with the `Shape`), and the loaders still to come (the tile and sprite caches) hold theirs the same way.
A block held twice (two holders of one table) stays until both let go. A range registered over one still registered
is a block freed without a forget: it is reported on stderr, counted (`sprites::staleTables()`), asserts in debug
and sanitizer builds, and replaces the old one. The last range found is kept, since a frame draws many shapes from
one table; a forget clears it.

**The tests.** `tests/test_shape_bounds.cpp` (`shape_bounds_*`, in `mcgtests`, run under the address sanitizer too):
damaged shapes, tiles and tables (no row ends, runs past the box, boxes of 2^31 rows, offsets past and before the
table, counts of 2^32, a header cut short, a 65,536-by-65,536 box), then 3,000 randomly damaged ones, through every
path; each table, window and caller's array an allocation of exactly its size. And the registry itself. The
differential sweeps (`diff_vfx_shapes`, `diff_sprites`, `diff_shape_transform`, `diff_vfx`, `diff_vfx_unused`) hand the
port each table in a buffer of exactly its size, registered; the original's still has zeros after it, which is what
the port reads there. Before MC1-37 both sides had 64 KB of zeros after each table, which hid the port's reads past
it.

## The sprite encoder: VFX_shape_scan (encode_vfx.cpp), never called

`VFX_shape_scan(pane, background, x, y, out)` (`0x006b5670`) is the original's own sprite encoder, with its row
encoder (`0x006b5973`) and its writer (`0x006b5bdb`). Nothing in the exe calls it and no pointer to it is stored. It
is ported for preservation (MC1 ports every function in the exe; the lead, MC1-30). As the original's way of
making shapes, it is a candidate for the mod tools later (custom sprites, decision 24); a working version would go
there, under `src/upgrades/`.

**What it does.** It finds the box of the pane's pixels that aren't `background`. Into `out` it writes:
- a 24-byte header: the pane's size, the origin `(x, y)`, and the box from the origin;
- the box's rows as VFX shape tokens. Three equal pixels make a run (two at a literal's start). The background makes
  a skip, in chunks of up to 255. A row's trailing background is dropped.

With `out` null it only counts. It returns the size in bytes, −1 for a window of no width or height, or −2 for a
pane with nothing of the window in it.

**It doesn't work.** The writer changes the row encoder's read pointer (`esi`) and doesn't restore it, while the
encoder's remaining count (`ecx`) is restored. So after each piece written, the row is read on from the writer's
place, not from where the encoder was:
- **After a run or literal,** that place is the end of what was written. The pixel that ended the piece is read
  again, and the row's last pixels are never read.
- **After a stretch of background,** it is the start of the stretch, which is read again as color. The next piece
  written then has a negative length.
  - A negative run writes a garbage token.
  - A negative literal makes the original copy about 4 GB, and it crashes.
  - Counting only, it completes with a wrong size.

On most pictures it crashes; it probably never worked, which may be why the game doesn't use it. The port keeps all
of this. FIX (A): a negative literal copies nothing when writing.

`tests/differential/test_shape_scan.py` (`diff_shape_scan`) encodes random pictures built to drive every state,
through random panes, writing and counting:
- where the original finishes, the size and every byte must match;
- where it crashes in its literal copy (`0x006b5d74`, the only place it may), the port must return.

**vfx.lib's encoder works.** `vfx.lib` has its own `VFX_shape_scan` (`0x0076f151`, also never called; MC1-32), in
assembly: the box pass, `ScanLine` (`0x0076f466`, the row encoder) and `FlushPacket` (`0x0076f5ef`, the writer).
The C++ one is a copy of it, token for token, but the assembly writer keeps its own start pointer in a global
(`0x007a8121`) and leaves `ScanLine`'s `esi` alone, so it never loses its place. The C++ copy's writer works on the
encoder's `esi` itself, which is where its bug came from. The port has one encoder for both, with a flag for the
copy's bug (`VFX_shape_scan_lib`). The test runs the same pictures through vfx.lib's: every result and byte matches,
and it never crashes.

## The test

`tests/differential/test_sprites.py` runs the original's code in the emulator and the port side by side, on the same
random screens, the same random AlphaTable and recolor tables, and compares whole windows. `diff_sprites_all`
(`test_sprites_all.py`, about 30 minutes) draws all of the following; `diff_sprites` (a few minutes) draws every 16th
shape table and all the rest:
- **Every shape** of every shape table in the game's files: whole and cut by panes on random sides, plain and
  recolored, filled, and transformed (mirrored or not, full or half size, plain or recolored). Shapes larger than
  the window are drawn in a pane the window's size.
- **Some random placements** across the window's edges.
- **Every terrain tile**, copied, filled and hazed; and **every overlay tile**, plain and recolored, whole and cut.
  A third of the overlay tiles are drawn again made into alpha shapes.
- **4,000 `AG_pixel_write`s** and **9,000 `CopySprite`s** across random panes, and **3,000 status bars** and **3,000
  `DrawTransparent`s**. Those last panes are upright, since the original's runs away on inverted ones (above).
- **`Shape::init`** on a share of the tables, at several sizes, with and without the 6-byte head.

`tests/differential/test_alpha_palette.py` (`diff_alpha_palette`) builds AlphaTable from the game's own
`AlphaPal.ini` (from `MISC.FST`; 50 colors listed) for each of the game's palettes and for random ones:
- random ones in 6-bit steps, as the game's are, and in 8-bit ones past them, which reach the clamps;
- AlphaTable and SpecialColor compared after each;
- 300 `FindClosest` calls per palette, in and out of range.

The emulator first runs the C runtime's `__cfltcvt_init` (`0x0075f92b`), which the runtime's startup would. It
sets up `sscanf`'s `%f`; without it, the runtime reports R6002.

`SPRITES_ALONE=1` redraws a failing window's pieces one by one, to find which one differs. A number on the command
line stops after that many tables and tiles.

## The sprite and shape code's comments (`src/Vfx/` shapes and canvas, MC1-141)

## The shape reader's comments (`src/sprite/vfxshape.*`, MC1-141)

Struct fields (the offset and what the header says the field holds):

### Shape (`vfxshape.h`)

| Field | Offset | Meaning |
|---|---|---|
| `frameList` | +0x00 | the shape table |
| `stupidHeader` | +0x04 | the file's own start when a 6-byte head comes before the table |

Functions not named above:

- `Shape::destroy` (0x006b4f00): Its owner forgets it, then its block goes back to the shape heap: the whole block when a 6-byte head came first. Quirk (kept): a table init dropped (-3, -4) frees nothing, its block staying taken.
