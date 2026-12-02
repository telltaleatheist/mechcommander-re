# The terrain

A mission's ground: the map read from the game's files, and the questions the rest of the game asks of it (how high
the ground is at a point, how steep, which way it faces, whether a unit can cross it, what each side has seen). The
original's `L:\mcx\Terrain\` (`Terrain.cpp`, `Vertex.cpp`, `TerrTxm.cpp`), `G:\mcx\Engine\Bitflag.cpp` and the
scenario map's data in `G:\mcx\ai\Move.cpp`. Ported in MC1-43: `src/Terrain/`, `src/Engine/bitflag.*`,
`src/ai/move.*`. The drawing is MC1-46's (below, "What comes next").

## The files

Each map is a name (`Achilles`, `m0506`) and a set of files in `TERRAIN.FST` under `data\terrain\` (73 maps: 46 of
6 blocks a side, 26 of 9, one of 12), plus the tile pictures, loose in `data\tiles\`.

- **`<name>.fit`**: `[TerrainData]`: `VerticesBlockSide` (20 on every map), `BlocksMapSide` (6, 9 or 12),
  `MetersPerElevLevel`, `MetersPerVertex` (128: a vertex is a square 128 meters a side), `VisibleVerticesPerSide`,
  `NumberOfWindows` (4), `TerrainHeapSize`. `[TileData]`: `TerrainTileHeapSize` (3,072,000) and `TerrainTileFile`
  (`GTiles`, `Tiles` or `tiles`). Any line missing: `Terrain::init` stops with the FIT's error.
- **`<name>.elv`**: a packet file, one packet a block: its 20 × 20 vertices, 8 bytes each (`PrecompVertex`: the
  height in levels at +0, a tile at +4, an overlay tile at +6; +1 and +2 aren't read by this part). Two file sizes,
  `0x23318` and `0x4f2ec`, are the old format, which is fatal (" Old Map format.  Resave in Teditor! ").
- **`<name>.dat`**: the scenario map, read by `Scenario::init` through `ScenarioMap::init(File*)`: three longs (rows,
  columns, the base height in levels), then a cell of 8 bytes a vertex, row after row:
  - word 0 bits 7–12: the vertex's height, in levels above the base;
  - word 0 bits 14 + 2k: whether movement cell k can be crossed (each vertex is 3 × 3 movement cells, k = row × 3 +
    column; a cell is 42.7 meters a side);
  - word 1 bits 0–6: what lies on it (0x25 to 0x28: a bridge's deck).
- **`<name>.pre`** (67 of the 73 maps): longs, the tiles to read into the cache as the map loads.
- **`data\tiles\<file>.pak`** and **`<file>90.pak`**: the tile pictures, a packet each. `TILES.PAK` and `GTILES.PAK`
  hold 8028; a tile below half that number is read from the `90` file (4014 packets), the rest from the other.

## Loading a map: `Terrain::init(name)` (`0x0073b360`)

1. The block lists cleared, the name kept, the `.fit` read (each error returned).
2. `terrainHeap`: `(verticesBlockSide² × 8 + 4) × blocksMapSide² + 0x18 + TerrainHeapSize / 100` bytes (stored back
   in the terrain's +0x1c). In it, a long a vertex for the screen positions (x filled with `0x11111111`, y left as
   it is) and each block's first vertex.
3. The tile cache (`TerrainTiles::init`, its own heap of `TerrainTileHeapSize`) and the `.pre`'s tiles read into it
   (`preload`, stamped frame -1 so they are kept: below, "Tiles").
4. The sizes: blocks a window sees (`VisibleVerticesPerSide / 20`, rounded, made odd, at least 3), meters a block and
   a map, `1 / metersPerVertex`, a movement cell's side (`metersPerVertex × 0.33333334`), the map's top left corner
   (x `-metersMapSide / 2`, y `+metersMapSide / 2`).
5. What each side sees now and has seen: two `ByteFlag`s (a byte a vertex) and two `BitFlag`s (a bit a vertex), each
   the map's vertices a side squared, in a heap of its own.
6. The windows: `NumberOfWindows` `TerrainWindow`s (0x34 bytes, empty, window number -1), made with the plain `new[]`.
7. The blocks (`MapBlockManager::init`): the whole `.elv` read into a heap of its own, `blocksMapSide² + 1` blocks.
   The last is read from a packet the file doesn't have, so it stays zero: the spare block `blockPtr` gives for a
   block off the map. Then the drawing's lists in `terrainHeap`, and the file closed. The map's top left corner
   takes the first vertex's height.
8. The windows' pools (`VertexManager`: 0x18 bytes a visible vertex a window; `TerrainTileManager`: 0x1c), each a
   heap with a table of the windows' stretches at its start.
9. The objects on the map (`ObjectBlockManager::init`) and the tactical map (made, `init(0, 0)`, handed to the
   interface at +0x9c, added to the screen's window and drawn): step 5's, hooks here (below).
10. The view's angle: sin and cos of 30 degrees at the terrain's +0x24 and +0x28, and the top left corner turned by
    it (`mapTopLeft2d100`) and both at half scale (`mapTopLeft3d50`, `mapTopLeft2d50`).

A `new` that fails returns `0xbaaa0010`. `Terrain::destroy` (`0x0073bdb0`) undoes it all, in that order.

## Heights, slopes and facing

Each vertex is split into two triangles by its diagonal from the top left to the bottom right. A point nearer the
vertex's top edge than its left edge (strictly: `|dx| > |dy|`) is over the upper right triangle (corners top left,
top right, bottom right), any other over the lower left one (top left, bottom left, bottom right). The corners'
heights are the scenario map's cells (level plus the base, times `MetersPerElevLevel`).

- **`newTerrainElevation`** (`0x00748fa0`, what `Terrain::getTerrainElevation` asks): the height of the triangle's
  plane at the point. 0 off the map, and also on the map's last row and column (the next row or column is needed).
  On a bridge's deck (the vertex's overlay 0x25 to 0x28): level with its highest corner, or one level higher when
  all four corners are level.
- **`ScenarioMap::getTerrainElevation`** (`0x006ba540`): the same plane, with the vertex held inside the map (off it,
  the nearest edge vertex's plane, carried on) and no bridge decks. A vertical triangle is fatal (" Vertical Terrain ").
- **`MapBlockManager::terrainAngle`** (`0x00748620`): the angle between the ground's normal and straight up, in
  degrees, and the normal. Quirk (kept): the normal is the edges' cross product taken the way that points down, so
  level ground is 180 degrees and a slope less; and a normal with no height (which can't happen on a real map)
  answers the corner's height instead of an angle.
- **`MapBlockManager::terrainNormal`** (`0x00748ae0`): the normal, length 1, turned to face up.

The four are the same code written out four times in the original; the port shares it (`terrainCorner`,
`terrainTriangle` in `src/Terrain/vertex.cpp`), with each one's own arithmetic order kept (the tests compare them).

## The scenario map's lookups

- `worldToMapPos` (`0x0064fd80`): a world position's vertex (row, column) and its movement cell in it.
  `worldToMapTilePos` (`0x006515e0`): the vertex only. Quirk (kept): the row and column are cut to 16 bits.
- `worldCoordToMapCell` (`0x006b8f70`): the movement cell, counted from the map's top left.
- `cellPassable` (`0x006b9ad0`): whether the movement cell under a position can be crossed.
- `getTile` (`0x006c3950`) and `inBounds` (`0x006c3920`).

`init(File*)` (`0x006b9840`) also fills the world-position tables of the vertices' and cells' rows and columns
(`tileRowToWorldCoord` and the rest) and the sizes (`MetersPerCell`, `MapCellDiagonal`, `HalfMapCell`). The rest of
`Move.cpp` (the path finding, the path locks, line of sight, placing objects, `restorePreservedMap`) is step 5's.

## Tiles

`TerrainTiles` (`TerrTxm.cpp`) keeps a table of 8 bytes a tile (the picture's address in the tile heap and the frame
it was read) and reads a tile's picture into the heap when asked (`readTile`, `0x00747bc0`):

- Quirk (kept): it doesn't look whether the tile is there already; the drawing does. Read again, a tile is read into
  a new block (the old one stays taken until the heap fills) and stamped with the frame, so a preloaded tile read
  again loses its keep mark (-1).
- A tile with no picture (a packet of size 0) is marked `0xffffffff` and answers none.
- When the heap is full, `dumpLRU` (`0x00747b60`) lets go every tile read before this frame (those stamped -1 kept),
  and the read is tried once more; still full, it answers none.
- Quirk (kept): the check lets tile `numTiles` through (`tile > numTiles`); it has no entry (below, FIX (A)).

## What each side has seen

`markSeen` (`0x0073c3d0`) marks on a side's `ByteFlag` (1 the Inner Sphere's `terrainVisibleBits`, any other value
the Clans') a circle round the vertex a unit stands in, as many vertices across as `visualRangeTable` gives for the
highest of its four corners' levels (the table is the mission's). Only a look all round (arc 360) marks anything;
the facing and the range passed aren't used. `markRadiusSeen` (`0x0073c600`) marks a circle of the given range in
meters. `RevealAll` (`0x0073b1f0`, a cheat's) marks 10,000 meters round the map's middle for the Inner Sphere.

The flags (`Bitflag.cpp`): a `ByteFlag` is a byte a vertex, drawn on with VFX's ellipse fill; a `BitFlag` a bit a
vertex. Quirks (kept): a `BitFlag` row is `columns / 8` bytes, rounded down, so on a 9-block map (180 vertices a
side) a row's last four vertices share their bits with the next row's first four; `getFlag` lets the column one past
the last through; `setGroup` checks its end against `rows × columns + n` and skips the first byte of a whole-byte run.

## Hooks (step 5)

`terrainHooks` (`src/Terrain/terrain.h`): `ObjectBlockManager::init`, `destroy` and `updateAllObjects`, and the
tactical map's making (constructor, `init(0, 0)`, the interface and the screen) and destroying. Unset, each does
nothing and succeeds. `Terrain` is a `BaseObject` in the original; until that is ported its first fields are kept as
plain fields at their offsets.

## The port

- **Objects in the heaps** (`docs/heaps.md`, "Objects in a heap"): the tables the original keeps in its heaps hold
  32-bit heap addresses here, as there (the tile table, the blocks' table, the pools' tables), so each heap's memory
  is the original's byte for byte. The C++ objects it made in them (`MapBlockManager` 0x3c, `VertexManager` and
  `TerrainTileManager` 0x24, `TerrainWindow` 0x34, `ScenarioMap` 0x978) are bigger here: the heap gives a block of
  the original's size and the object lives beside it.
- **FIX (A), reads and writes past our memory:** the scenario map's cells off the map read as empty (the lookups
  assert first; the original read past its cells); the world-position tables indexed past their ends read 0; a map
  of more rows or columns than the tables hold is cut to them; the flags' reads and writes past their bytes give 0
  and are dropped (the original had a page's slack after them); `readTile` of tile `numTiles` or a negative one
  answers none (the original wrote its marks past the table, into the heap's block headers); `clearList` with a size
  past the list is cut to it; a failed `new` of the windows' pools returns `0xbaaa0010` (the original read address
  0).
- **`systemHeap`'s layout isn't the original's yet:** the original's `File`, `FullPathFileName` and `PacketFile`
  take their memory there (the files' images, names, seek tables); the port's still take it from the C++ heap until
  the startup that makes `systemHeap` is ported (`docs/heaps.md`). What the terrain itself puts there (the blocks'
  table, the scenario map's cells and `pathMap`) is compared by its contents.

## Tests

`tests/differential/test_terrain.py` (three maps: 6, 9 and 12 blocks, the three tile files) and
`test_terrain_all.py` (every map), on `tests/differential/terrain.py`: the original's `Terrain::init` and
`ScenarioMap::init` in the emulator on its own heaps (the port's heaps given the same addresses), the files through
the FastFiles. Compared: the init's result, the terrain's fields and statics, where each thing went in the heaps,
every heap's memory byte for byte, the blocks' table, the scenario map's cells, globals and tables, the windows, the
flags; then the lookups at random points on and off the map and on the vertices' corners and edges, the tiles (get
and set), `blockPtr`, the cells, the marks and `RevealAll` (the flags' memory after), the block lists, and the tile
cache read until the heap fills; last `destroy`, and `systemHeap` as it was before the map, on each side. Not
compared: the FIX (A) cases above.

## What comes next

1. **MC1-46**, seeing the battlefield: `TerrainWindow::init`, `update` and `render`, `MapBlockManager::update` and
   `makeLists`, `TerrainBlock`, `Terrain::update`, `newWindow`, `killWindow`, `projectTerrain`, `render`,
   `renderHaze`, `drawTopView`, `drawVertices`, `drawLines`, and the camera's core, with a debug start that loads a
   map and scrolls round it.
2. **Step 5**, the game world: `ObjectBlockManager`, `TacticalMap` (with the interface), `BaseObject`, the rest of
   `Move.cpp` (`getOverlayWeight`, the path finding and its locks, line of sight, placing objects,
   `restorePreservedMap`), and the callers of `markSeen` and the lookups.
