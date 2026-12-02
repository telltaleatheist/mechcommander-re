# The draw list

Each frame the game gathers everything it draws on the map (shapes, lines, ellipses, polygons, text) into one list,
sorts it by depth and draws it back to front. The original's sources are `L:\mcx\Engine\Ceglist.cpp` (the list),
`Celement.cpp` (elements and their pool), `celine.cpp`, `cellip.cpp`, `cepane.cpp`, `cevfx.cpp`, `cepoly.cpp`
(`docs/vfx.md`, "Polygons") and `scale.cpp`. The port: `src/Engine/ceglist.*`, `celement.*`, `elements.*` and
`cepoly.*` (MC1-36; polygons MC1-33).

## A frame

At startup (`0x0072ff50`) the game reads `ElementHeapSize`, `MaxElements` and `MaxGroups` from its settings, then calls
`ElementPool::init(ElementHeapSize)` and `ElementList = new ElementBuffer` with
`init(MaxElements * 2, 0, MaxGroups * 2)`. In multiplayer, the pool size is doubled and the two counts are multiplied by 4.
Each frame (`0x006af420`):

1. `ElementPool::reset()` and `ElementList->reset()`;
2. each renderer opens groups (`openGroup(depth, sortable)`, e.g. at -50000 and 20000000) and adds elements made with
   `new` (`Element::operator new` takes them from the pool);
3. `ElementList->sort()`, then `ElementList->draw()`.

## ElementPool (`0x007f0960`..`0x007f096c`, all static)

One `HeapManager` block, handed out from its end down. `addElement(n)` moves the edge down by `n` and counts one more
element **even when the pool has run out**, then returns null if the edge went below 0. `Element::operator new`
(`0x006b1930`) calls `Fatal(0xeeeb0003)` on null. `reset` sets the count to 0 and the edge to the size. `init` returns
0, the heap's error, or 0xeeeb0002 when the `HeapManager` can't be made.

**The port (FIX (A)):** the port's elements are larger than the original's, since pointers are 8 bytes. The pool
keeps the original's sizes and offsets, so its bookkeeping matches byte for byte. Its block is twice the size, and an
element at offset `e` lives at `2e` rounded down to 8 bytes. Each class says its original size (`ELEMENT_SIZE`), and
a `static_assert` checks that each fits in twice that, less 7. Rounding keeps the elements aligned when the settings
give a pool size that isn't a multiple of 4.

## ElementBuffer (0x24 bytes) and ElementGroup (0x2c bytes)

One `HeapManager` block holds three things, in this order:

1. the element list (`maxElements` pointers);
2. the groups (`maxGroups` of them);
3. the groups' order (`maxGroups` pointers).

`reset` opens group 0 and makes it the first in the order.

- **`add(e)`** (`0x006b15b0`): nothing for a null element or a full list. Otherwise the element joins the open group.
  The group's `last` (+0x18) takes the depth when the depth is greater than it. Otherwise `first` (+0x14) takes it
  when the depth is less. So while adding, `first` is the least depth and `last` the greatest, starting from whatever
  the group held before (see `reset` below).
- **`openGroup()` / `openGroup(depth, sortable)`** (`0x006b17f0`, `0x006b1850`):
  - A list of one group does nothing.
  - Otherwise the open group is sorted, then the next group is opened. Its count is 0, it is sortable, and its depth
    is 0, or `depth`; `first` and `last` take that depth too.
  - When all the groups are used, `MaxObjectsDrawn` (`0x007f0954`) is set to 1 and the open group stays open, so
    the elements that follow join it.
- **`ElementGroup::sort`** (`0x006b14b0`):
  - Only a sortable group with elements.
  - Greatest depth first, by exchange: each place, in turn, swaps with every later element deeper than it.
  - This isn't stable: elements of equal depth can come out in a different order than they went in. The test checks
    the order it leaves against the original's.
  - Then `first` is the first element's depth (the greatest) and `last` the last's (the least), the opposite of how
    `add` uses them.
  - It sorts only while `sortQueue` (`0x007f0958`) is null, and nothing ever sets it.
- **`ElementBuffer::sort`** (`0x006b16e0`):
  - The open group is sorted.
  - Then the groups' order is bubble-sorted by depth, greatest first: adjacent pairs swap when the first is
    strictly less.
  - It stops after a pass with no swap, or after as many passes as there are groups.
- **`draw`** (`0x006b1610`): the groups in that order, each group's elements in theirs, through each element's
  `draw`. Every element drawn adds one to `numElements` (`0x007f0950`), which nothing resets.
- **`ElementGroup::reset`** (`0x006b1540`): count 0, depth 0, sortable, starting at the list's count. `first` and
  `last` keep what they held, from an earlier frame or zero at first.
- **`init(maxElements, unused, maxGroups)`** (`0x006b1640`):
  - The block holds `(maxElements + maxGroups * 0xc) * 4` bytes.
  - It returns 0, the heap's error, or 0xeeeb0003 when the `HeapManager` can't be made.
  - It means to treat 0 groups as 1 (`if (groups == 0) maxGroups = 1;`), but sets `maxGroups` to the 0 given on the
    next line.
  - With 0 groups, the block has no room for group 0: `reset` writes it past the block's end, and the order's one
    entry lands on group 0's count. The game always gives `MaxGroups * 2`.
  - **The port (FIX (A)):** room for one group. Such a list keeps one group: every `openGroup` only sets
    `MaxObjectsDrawn`.
  - The port's block holds its own sizes (8-byte pointers, its own `ElementGroup`).
- `operator new` / `delete` (`0x006b1570`, `0x006b1590`) go through `systemHeap`; `free` (`0x006b1770`) deletes the
  `HeapManager` (and `sortQueue`, never set).

## The elements

Every element has a vtable at +0, its depth (a float) at +4 and a 1 at +8. Depth comes from an integer as is
(`0x006b18d0`), or from a float rounded down and **cut to 16 bits** (`0x006b18f0`: `floor`, `_ftol`, `movsx`): a depth
past 32767 wraps to a negative one.

| Element | Size | Made by | Draw |
|---|---|---|---|
| `LineElement` `0x006b1a60` | 0x28 | from, to (`vector_2d`), color, table, depth, `drawn` | `0x006b1ab0`: only when `drawn` is -1. With a table, `VFX_line_draw` mode 1 (translated through it). Otherwise mode 0 in the color. The points go through `_ftol` (truncated). |
| `EllipseElement` `0x006b1b40` | 0x20 | center, axes, color, depth | `0x006b1b80`: `AG_ellipse_draw` (colors past 255 blend through `AlphaTable`). |
| `PaneElement` `0x006b1bc0` | 0x28 | pane, x, y, left, top, width, height; depth -y | `0x006b1c10`: `DrawTransparent(globalPane, pane's window, x - left, y - top, width, height)`. **The game never makes one** (ported and tested, never called). |
| `DeltaElement` `0x006b1c40` | 0x2c | table, x, y, frame, flip, recolor table, two ints; depth -y | `0x006b1c90`: only a "1.10" table. A frame with no shape after it becomes the count less 2, kept in the element. Then shape 0, and shape frame + 1 over it, at (x, y), plain or recolored. The flip and the two ints aren't read. |
| `VFXElement` `0x006b1ee0`, `0x006b1f40` | 0x3c | table, x, y, frame, flip, recolor table, `direct`, a scale; depth -y; the caller copies an 8-byte name and type in at +0x2c, +0x34 | `0x006b1fd0`, described below the table. |
| `PolygonElement` `0x006b1d40` | 200 | `docs/vfx.md` | `docs/vfx.md` |
| `FontElement` `0x00644870` (`cfont.cpp`) | 0x24 | font (+0xc), position (`vector_2d`, +0x10), text (+0x18, not copied), depth | `0x006448b0`: with a font and a text, `aFont::writeString` into `globalPane` at the position through `_ftol` (truncated), no width limit. The game asks the pool for 0x24 bytes; the last 8 are never written. |

**The VFX element in more detail:**

- **Its constructors:** a frame at the table's count or past it becomes the last. The float constructor rounds x
  and y down and cuts them to 16 bits, as the depth.
- **Its draw** (`0x006b1fd0`):
  - It first copies the name and type to `CurrentVFX` and `CurrentVFX2` for the crash report.
  - With `direct` 0, the shape goes through `scaleDraw`.
  - Otherwise it is drawn at full size, from a "1.10" table only: plain or recolored, or through the transform
    (mirrored) when `flip` is set.

**The names for the crash report** (`CurrentVFX` `0x007f0984`, 8 bytes; `CurrentVFX2` `0x007f098c`, 0x1c bytes up to
`gamePalette`):

- The original copies each name with `strcpy`. A name with no 0 runs on into the type, and the type's own copy then
  overwrites the same bytes, so the result is the same.
- A type with no 0 reads on past the element into whatever the pool holds next, and can write past the block.
- **The port (FIX (A)):** each copy stops at the element's end and at the block's end. The 0x24-byte block is one
  array, as in the exe.

**`scaleDraw`** (`0x006b4bc0`, `scale.cpp`):

- **Size:** half size when the view is zoomed out (`eye`'s +0xe0 is 1), else full. The size replaces the last
  argument.
- **Frame:** clamped to the last.
- **The shape is drawn only when** its width and height:
  - aren't 0;
  - differ by at most 256 (in 32 bits; the width read signed, so a "negative" one passes);
  - and are each below 401.
- **How it is drawn:**
  - Full size and not mirrored: a plain draw.
  - Otherwise: through the transform, into `tempBuffer` (`0x007f09bc`, 0x1fa40 bytes from `systemHeap` when first
    needed).
  - With a table, recolored.
- **Too big:** a shape whose area passes 0x1fa3f stops the game, with `Fatal(-1, " Sprite too damned big ")`.
- **Returns:** the bounds (width << 16 | height), or -1.
- **`eye` (`0x007f0918`):** the Camera, not ported yet. Until it is, the port keeps it as a pointer to a block, and
  reads the field at the same offset.

## Tests

- **`diff_drawlist`** (`tests/differential/test_drawlist.py`, about 15 seconds):
  - The pool, the list and every element on both sides, against the original in the emulator.
  - Each round makes a pool and a list of random sizes (some too small to hold a frame), then draws frames as the
    game does: elements of every kind made and added, groups opened at depths from a small set (so they tie), the
    list sorted and drawn.
  - **After every call:** the pool's and list's bookkeeping (every group used, the order, the elements by their place
    in the pool) and the two counters.
  - **After every draw:** the window, each element's fields and the names' block.
  - Then `scaleDraw` alone on every frame of each table, its result and pixels compared.
  - The FIX (A) names' guard is checked on the port's side alone.
- **`FontElement`** is checked in `diff_gui` (`tests/differential/test_gui.py`, `gui.md`), which has the fonts on
  both sides: made and drawn from random places, with and without a font or a text, in every font.
- **`drawlist_no_groups`, `drawlist_pool_sizes`, `drawlist_names_unterminated`** (`tests/test_drawlist.cpp`, in
  `mcgtests`, run under the address sanitizer too): the three FIX (A) cases, with every pool, list and window an
  allocation of exactly its size.
