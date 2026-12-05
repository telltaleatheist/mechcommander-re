# The map units move on

The ground every unit walks and the paths laid over it: the base of the original's `G:\mcx\ai\Move.cpp` (MCLib's
`Move.cpp` in MechCommander 2), ported in MC1-70 to `src/ai/move.cpp` and `src/ai/move.h`. The map's loading,
heights and first lookups were MC1-43's (`docs/terrain.md`, "The scenario map"). Of the two path searches that
fill the paths, the short-range one (`MoveMap`, MC1-71) is below ("The short-range search"); the long-range route
(`GlobalMap`, MC1-72) comes next, then collision (MC1-73).

Move.obj runs from `0x006b8eb0` to `0x006c5190`, 148 functions. MC1-70 covered 84 of them, and three of its
functions the linker put in other objects (`worldToMapPos`, `worldToMapTilePos`, `MoveChunk::init`); MC1-71 adds
MoveMap's 20:

- `ScenarioMap`;
- `ObjectMap`, `MoveChunk`, `MovePath` and `MovePathManager`;
- the free helpers: `isLRBlocked` (`0x006bdf80`), `cellFacing` (`0x006c1470`) and `MovePath::setDestination`
  (`0x006c39b0`), which sit among MoveMap's and GlobalMap's functions.

## The cells

A cell (`MapTile`, 8 bytes) is a terrain vertex; each vertex holds 3 by 3 movement cells, numbered k = cellRow * 3 +
cellCol. `move.h` gives the bits:

- word0 has the height, the "saved" mark, and a crossable and a see-through bit for each movement cell.
- word1 has the overlay (a road, a bridge, a gate), the two sides' mine layouts, a path-lock bit for each movement
  cell, and the sensor-blocking mark.

A world position becomes a vertex and a cell in two ways:

- `worldToMapPos` floors.
- `worldCoordToMapCoord` cuts toward 0.

Both use the tables `tileRowToWorldCoord`, `tileColToWorldCoord` and `cellToWorldCoord`. Every init fills these
tables, up to 240 vertices.

### Objects on the cells

`spreadState(cellRow, cellCol, depth)` marks a cell and those around it as not crossable, depth cells out.

- `placeObject` turns an object's radius into a depth. A radius of half a cell to one counts as one.
- `placeObjects` places each object of a list that is in use and has a type.
- `updateMovingObjects` places both sides' mechs with `PreserveMapTiles` set. Each vertex's word0 is saved before
  its first mark (bit 13 says it is saved), and `restorePreservedMap` puts the saved words back.
- `lineOfSight` places the mechs for its own walk and takes them off after.

The original keeps 300 saved cells (`numPreserved` at +0x10, the list at +0x14) and has no check. A 301st goes on
over `pathMap` and then the heap after it. The port keeps the extra cells in a list of its own (FIX (A)).

### Lines and lookups

- `getLOS`: whether a cell can be seen across.
- `getLOF`: above the ground and crossable. Never called.
- `lineOfSight`: every cell from one point to the other, a third of a cell at a time.
- `lineOfFire`: the same on the flat plan, without the mechs.
- `lineOfSensor`: two cells at a time. It counts the vertices whose ground rises above the line and the objects on
  the way.
- `getInnerSphereMine`, `getClanMine`: the mine layouts (`mineLayout`).
- `getOverlayWeight`: what a unit of a weight class pays to cross an overlay. It reads `OverlayWeightIndex` and
  `OverlayWeightTable`, which the mission's setup fills (a later story). A gate counts as its side sees it
  (`GateOverlayTable`), and one closed to it costs 20000.
- `isLRBlocked`: a vertex with a full row or column of uncrossable cells.

`relativePositionToPoint` gives the point a distance away at an angle. Without flag 2 it walks back toward the
start while the cells can't be crossed; with flag 2 it walks out while they can. The height comes from
`getTerrainElevation`.

## The object map

`ObjectMap` (0x10 bytes) keeps a list of records for each row of the map, sorted by column. A record
(`_ObjectPosition`, 0x24 bytes in `systemHeap`) holds:

- the object;
- its vertex and its cell in the vertex;
- its cell counted from the map's top left;
- links to the records before and after it in the row.

`addObject` makes a record and links it in. `updateObject` moves the record to the object's new row and sets its
cells. An object off the map is taken off, with an assert when it is a mover (class 2, 3, 4 or 8).

`getNumObjects` and `getNumSensorBlockingObjects` count a tile's records. Every class blocks sensors except 0x15.

## Paths

A `MovePath` (0x1610 bytes) holds 200 steps of 0x1c bytes. Each step has a vertex and a cell, the distance to the
goal, the cell's middle and the direction from the step before. Around the steps sit the goal, the counts,
`marked` and the long-range route's step (`globalStep`).

- `mark` and `unmark` count the path's vertices in `GameMap`'s `pathMap`.
- `lock` sets the steps' lock bits.
- `isLocked`, `isBlocked`, `crossesBridge`, `crossesTile` and `crossesClosedGate` (and the Clan and Inner Sphere
  versions) look at a run of steps from `start`, where -1 means the current step. `crossesBridge` answers with the
  long-range map's area.
- `setMoveChunk` makes a path from a chunk another machine sent.
- `setDestination` sets one step's middle.

### Chunks

A `MoveChunk` (0x58 bytes) holds up to 4 steps, as they go over the network.

- `build` starts with where the mover stands. When the mover isn't next to its path's current step, that step is
  used instead. Then come up to 3 of the path's steps. When the path ends there and `path2` is the next part of the
  route, the chunk also takes `path2`'s first step.
- `pack` makes the word, from the top: the first step's map cell row (10 bits) and column (10), numSteps - 1 (2),
  run (1), then the 3 directions (3 bits each).
- `unpack` makes the steps back from the word, each one the neighbor of the step before in its direction
  (`adjCellTable`). `MoveChunkUnpackErr` says what was wrong: 1 numSteps, 2 a step past 3, 3 a direction past 7.
- `equalTo` compares two chunks. When they differ, it writes both out with `DebugMoveChunk`.

### The path manager

`MovePathManager` (0x2a3c bytes) keeps 300 requests (`_PathQueueRec`, 0x24 bytes) in a queue, highest priority
first, with the unused ones on a free list.

- `request` takes out the pilot's earlier request and queues the new one.
- `calcPath` takes the front request and has its pilot find the path (`MechWarrior::calcMovePath`), when the pilot
  has a unit.
- `update` does this for up to 5 requests a frame.

## The short-range search

`MoveMap` (0x88 bytes, `0x006c0c60` to `0x006c5190`) finds a unit's way around what stands near it: an A* search
over the movement cells of a small block of vertices. `Scenario::init` makes the one the game uses (`PathFindMap`)
and gives it `SimpleMovePathRange * 2 + 1` vertices each way: 15 by 15 (45 by 45 cells) with the exe's default 7,
21 by 21 with `gamesys.fit`'s 10 (`docs/pilots.md`). `Mover::calcMovePath` sets it up and
runs it for each path.

### The block and its costs

`setUp` places the block (its upper-left vertex, rows and columns), the start and the goal, then gives each cell a
cost:

- `clearCost` when the cell can be crossed, 10000 when it can't (10000 and over is a wall);
- what the vertex's overlay adds, from the unit's weight class's row of `OverlayWeightTable`; a gate closed to the
  unit's side adds 20000;
- with move parameter 0x80, `clearCost * 8` on each cell a path has locked (the door version: `clearCost`);
- the unit's side's danger (word1 bits 25..28): `clearCost` shifted by the level;
- the side's mines (bits 11..14) at levels 1 and 3, unless the unit is a vehicle that skips them: the cost drops
  by twice `clearCost` shifted by the level, to no less than 1;
- a vehicle that seeks the vertices' middles finds each middle cell `clearCost * 16` cheaper.

With `ClearBridgeTiles`, the bridges' weights drop by 10000 for the search and go back after it. With move
parameter 0x40, `placeMovers` marks the cells of the mechs standing still (their path done): 20000 more to cross,
except an Inner Sphere mech on a bridge, which adds 0xd05, and a Clan one on a bridge, which adds nothing.

`Mover::calcMovePath` puts the block's upper-left vertex at the unit's vertex less 7, held at 0 on the top and
left. Nothing holds it on the bottom and right, so near those edges the block hangs off the map. `setUp` skips
the vertices off the map, and their cells keep whatever costs the block held (below, "Quirks kept").

### The search

`calcPath` runs the A* search from the start cell. The open list is a `PriorityQueue` of 5000 (made the first
time, kept after), keyed by g + h. The guess h is the number of rows plus columns to the goal. A cell whose guess
is `MaxHPrime` or more is left out: 2.5 times the start's distance, at least 500.

From each cell taken off the list, the search tries `numOffsets` steps of `cellShift`:

- the 8 around (the default); a jumping mech tries more, rings out to 12 cells, 104 steps in all;
- a diagonal step needs one of the two straight steps beside it open (`adjacentCellOpen`: in the block, no
  standing mech, nothing of the other side's on it, cost under 10000);
- a diagonal step costs the cell's cost and a half; a step past the 8 costs the cell's plus `jumpCost`, or
  `jumpCost` alone with `JumpOnBlocked`.

A cheaper way to a cell already open changes its key. A cheaper way to a closed cell goes on to every cell
reached through it (`propogateCost`, recursive; `calcPath` has its first level inlined).

The search ends at the first goal cell taken off the list, or when the list is empty (no path, 0). The path is
written from the goal back: each step's direction, its cell, its world position and its distance to the goal
(`cellShiftDistance`, worked out the first time). With a door for a goal, one more step goes through the door to
the cell beyond it. `goalCell` gets the cell reached (its row and column), and `goalWorldPos` its position.

### Doors and escapes

`setUp`'s second version sets a door of the long-range map as the goal (`setGoal(area, door)`). The goal cells
are the door's cells on the near side, except those a mech stands on, each costing `clearCost / 2` more for every
cell it lies from the door's middle (`markGoalCells`). When the unit is headed to a cell just across the door,
that one alone is the goal. No free cell: `setUp` answers -1, and `Mover::calcMovePath` doesn't search.

`calcEscapePath` (with `FindingEscapePath` set) searches to the nearest of many goal cells: every vertex in the
goal's area, or in an area the long-range route reaches from it (`markEscapeGoalCells`). Every guess is 10, so the
search spreads evenly and stops at the nearest goal cell.

`writeDebug` (never called; preserved) draws the search as text: each cell's parent, its cost, and the path.
`init(FitIniFile*)` (never called; preserved) reads a MoveMap file's vertex costs.

## Quirks kept

- **Equal priorities go newest first.** `request` walks back from the queue's end past every request of a priority
  at or below the new one's, so the new one goes in front of the requests it ties with.
- **`spreadState` walks every path.** From each cell it goes all 8 ways with depth - 1. A cell is visited once for
  every walk that reaches it, and the work grows as 8 to the power of the depth. Only the result counts, and it is
  the same.
- **`relativePositionToPoint` stops a step short.** It answers the last point before the cells change, not the
  first point after.
- **`pack` doesn't mask a direction of -2** (a step not next to the one before). The direction is or'd in whole,
  so its high bits spill into the fields above it.
- **`build` can start the chunk on the path's current step** instead of the mover's own cell, when the mover isn't
  next to that step. The receiving machine's unit then starts from that step.
- **`addObject` leaves the record's map cell** (+0x14, +0x18) as the heap block held it, until `updateObject` sets
  it.
- **`getNumObjects` and `getNumSensorBlockingObjects` read `GameObjectMap`**, whichever object map they're called
  on.
- **`lock` shifts its setting in whole,** so a setting over 1 sets the bits above too.
- **`DebugOpenList` starts at the queue's sentinel** (`[0]`) and lists `numItems` nodes, so the last item is left
  out.
- **`setMoveChunk` with no steps** reads the goal from the path's own counts, which are zeros there.
- **Only `ScenarioMap::init(File*)` fills `numPreserved`'s neighbors.** No init sets `numPreserved` itself, so it
  holds whatever its heap block held. In the game the map is new, so it is 0 there. The port starts it at 0
  (FIX (A)), and the test zeroes the original's.

MoveMap's:

- **Nothing resets a cell's cost.** `clear` resets the parent, the flags and the guess, not the cost or g, and
  `setUp` sets costs only on the map. A block that hangs off the bottom or right edge keeps its old costs there,
  and the search crosses those cells. After earlier searches the old costs are theirs, all positive. A block
  fresh from the heap holds the heap's 0xff fill: cost -1, which crosses at a profit. Two such cells side by side
  make a loop that `propogateCost` follows without end, until g goes negative (its Fatal) and the stack runs out.
  Whether a game's first search ever reaches such cells is open; the test gives a new block positive costs.
  The port leaves the loop as the original's. Its Fatal doesn't return unless the player chooses to go on in the
  error dialog: "quit" ends the game there, before the stack runs out (`movemap_negative_g_quits`).
- **A step's cost replaces the cell's own.** When `propogateCost` finds a cheaper way to a closed cell, the cell's
  cost becomes the step's (a diagonal's is half again as much), so it can grow with each new way found.
- **`setUp`'s first `init` swaps the sizes.** `init` takes (width, height) and `setUp` gives it (rows, columns).
  Square blocks, the game's, don't notice.
- **`adjacentCellOpen` asserts on the map's vertex at the block's cell numbers** (a cell row and column, not a
  vertex), and reads that vertex's side bits.
- **`writeDebug`'s MAP drawing repeats the cell before** for a cell of cost 256 to 9999 other than `clearCost`.
- **`init(FitIniFile*)` swaps the height and width,** as `setUp` does, and doesn't free its buffer when the costs
  can't be read.
- **An Inner Sphere mech standing on a bridge adds 0xd05 to its cell, a Clan one nothing** (off a bridge both add
  20000).
- **`goalCell` and `MovingObject` are used unchecked:** `calcPath` writes the goal cell through its pointer, and
  `setUp` and `adjacentCellOpen` ask `MovingObject` its side. The game always gives both.

## Hooks

`moveHooks` (`move.h`) answers what this module reads of the parts still to come, the movers and the pilots:

- a mover's name and weight class;
- a mech's can't-run flag and jump;
- the debug files, `mvchunk.dbg` and `openlist.dbg`.

The pilots are ported (MC1-96): the module reads a pilot's run order and request directly, and `calcPath` calls
`MechWarrior::calcMovePath` when the pilot has a vehicle. Unset, each hook answers as a world without those parts would. Its comment in `move.h` gives the original's field.
The integration wires the hooks to the real classes when Mover, MechWarrior and BattleMech are ported.

The objects' own fields the module reads, `objPosition` and the position, are `GameObject`'s and need no hook. So
are the virtual calls on a `GameObject` (the alignment, the type, the pilot).

`GlobalMoveMap` is a `GlobalMap` with only the fields read so far (its size, its areas and its doors), until MC1-72
ports the class.

## The port

- **The layouts are the original's** (`docs/class-layouts.md`, "The path classes"), since the tests compare their
  bytes:
  - `MoveChunk` and `MovePath` live in their heap blocks.
  - `ObjectMap`, its records and rows, and `MovePathManager` live beside blocks of the original's sizes, with
    their pointers as C++ pointers. Each change is written into the block as the original's words: records,
    rows and links as the original's block addresses (`storeRecord`, `storeRows`, `storeObjectMap`,
    `storeManager`). So `systemHeap` holds the original's bytes.
- **FIX (A):** reads and writes the original makes past its memory are guarded. `docs/fixes.md` lists them:
  - cells outside the map's memory;
  - the world-position, overlay, gate, mine and `tileMulMAPCELL_DIM` tables past their ends;
  - steps past a path;
  - chunk words past the chunk;
  - `pathMap` off the map;
  - the object map's rows off the map;
  - the 301st saved cell;
  - null lists, maps, pilots and types;
  - a full manager going on after its Fatal;
  - the chunk dump's text past its buffers.

  Each guarded case reads 0 or writes nothing. The tests keep the original clear of them.
- **`cellAt` reads `map[width * row + col]`,** as the original does once it has asserted the cell is on the map.
  A column past the edge runs on into the next row. Only outside the map's memory is the cell empty.
- `placeTerrainObjects` (`0x006ba2a0`, never called) makes and updates each block's terrain objects. It needs
  `ObjectBlockManager` and `createObject` (later stories), and isn't tested.
- **MoveMap** lives in its heap block, with the original's constructor (inlined in `Scenario::init` at
  `0x00733125`) as its defaults; each change is written into the block (`storeMoveMap`). Its nodes (0x18 bytes
  each) are a `systemHeap` block of the original's layout. Its FIX (A) guards (`docs/fixes.md`):
  - a node past the allocation (a block bigger than `init`'s) reads as a wall, and a write to it is lost;
  - weights outside `OverlayWeightTable`, overlays past the index table and sides outside the gate table;
  - more steps than `cellShift`'s 104;
  - a door outside the long-range map's list (zeros), a door's way outside `setGoal`'s table (-1, no way), door
    cells past `doorCellState`;
  - no `MovingObject` (side 0, not a vehicle), no long-range map (area -1), no mech lists;
  - a null `goalCell` or start position;
  - a parent outside `cellShift` when the path is written;
  - the "Bad Move Goal" message and `writeDebug`'s rows, longer than the original's buffers.

## Tests

`tests/differential/test_move.py` (`diff_move`) loads 3 maps on both sides: Achilles, Bakwoods and m0506. Beside
each it makes a map of random size (2 to 40 a side) with random cells.

On each map it stands up a world on both sides: 14 movers, 20 pilots, the mech lists, the long-range map's areas,
an object map, a path manager, 4 paths and 3 chunks. Then it makes 1500 random calls (750 on the made-up map) to
every function above. After each call it compares:

- the answer, the asserts and Fatals, the debug file's text and the `calcMovePath` calls;
- the globals, the cells, `pathMap` and the saved cells;
- each record and request, and each path's and chunk's bytes;
- `systemHeap` byte for byte, every 50 calls.

`test_move_all.py` (`diff_move_all`) does the same on all 73 maps, 800 rounds each.

The tests keep the original inside its memory. Outside it, the original goes past its data, where the port is
guarded:

- steps and tiles on the map, cells 0 to 2;
- at most 300 saved cells;
- sides -1 to 1 and overlays under 75;
- chunks of at most 4 steps for `setMoveChunk`;
- `addObject` only on the map;
- `build` only for movers with a pilot and paths on the map;
- a record taken out of the queue also cleared from its pilot, as `calcPath` does;
- on a made-up map, heights only off its last row and column of vertices. `getTerrainElevation` holds the corner
  to the terrain's 240 vertices, not the map's.

Two kinds of byte are left out of the heap comparison:

- what lies past each object in its block;
- a new record's map cell, until `updateObject` sets it.

These bytes are what the block held before. Nothing reads them, and the two sides' free blocks differ.

`relativePositionToPoint`'s height is compared within 1e-5 of the corners' heights, as `test_terrain.py` compares
`getTerrainElevation`. The made-up maps' random levels make steep triangles that lose digits.

`tests/differential/test_movemap.py` (`diff_movemap`) runs MoveMap on both sides over the same worlds, on the 3
maps and a made-up one beside each (46 to 60 rows, 16 to 60 columns), 600 rounds each (300 on the made-up ones).
Each world also has its mechs placed on the object map, a path for each pilot and 40 doors on the long-range map;
`globalPathCost` answers from a random table.

Each round sets the globals (the unit moving, the one rammed, the flags) and runs `setUp` (either version) and a
search, or one of the other functions. The blocks are of random size and place, part off the map now and then,
with random weights, clear and jump costs, steps tried and move parameters. After each call it compares:

- the answer, the asserts and Fatals, `openlist.dbg`'s text, and the `globalPathCost` calls;
- the globals, `cellShiftDistance`, `doorCellState` and `OverlayWeightTable`;
- the MoveMap's 0x88 bytes and every node;
- the paths' bytes and `systemHeap`, as `test_move.py` does.

`test_movemap_all.py` (`diff_movemap_all`) does the same on all 73 maps, 300 rounds each.

The open list's entries past its items are left out of the heap comparison. No search reads or writes them, and
they hold what the heap held before the list was made. The two sides' freed memory differs there: the map before
(m0203's) keeps its fields in its heap block on the original's side only.

Where the original goes past its memory, the test keeps clear:

- a new block gets positive costs, and its first `setUp` (which allocates it) stays on the map ("Quirks kept");
- goals, door cells and points the search reads under itself stay on the map or in the nodes;
- door ways 0 to 3; overlays under 75;
- more than 32 steps only on blocks of 16 vertices or fewer (the recursion grows fast with them);
- `calcPath` only after a `setUp` that answered 0, as the game does;
- no block wider than the nodes' rows. The game's block is always its allocation's size; a wider one runs its
  rows into each other in memory, and the walk back from the goal can meet a node no search reached, whose parent
  of -1 the original reads `cellShift` by;
- no negative step direction in a path before a search (the test's random paths have them; `calcPath` writes 0 to
  103). With a jump for the goal step, `calcPath` adds the distance of the step after the last by its direction,
  and a negative one reads the float before `cellShiftDistance`;
- a block `setUp` allocates (after `destroy`) leaves g and fPrime as the heap held them, which differs between the
  sides; no search reads them before it writes them, so the port's are set to the original's;
- `propogateCost` as `calcPath` calls it: a closed cell the search reached, a cheaper way by a little. From a deep
  cut it spreads through every cell reached, and as each cheaper way replaces a cell's cost with the step's, the
  costs grow on each revisit; the test's first sweep ran into millions of calls. Whether `calcPath`'s own calls
  can ever do this is left for when `Mover` is ported.

`tests/test_move_bounds.cpp` (mcgtests, plain and under the address sanitizer) runs each guarded case on the port
alone:

- the 301st saved cell and more;
- overlays, sides and weight classes outside the tables;
- an object off the object map;
- a full path manager;
- a chunk built for a mover with no pilot;
- steps off the map and past the path;
- no mech lists and no long-range map;
- a long name in the chunk dump;
- MoveMap's: a search with no unit moving and no long-range map; doors outside the list and ways outside the
  table; more than 104 steps; no goal cell; a block bigger than its nodes; a goal far off the block (the long
  message); no start position; a negative g (going on, and quitting); `init(FitIniFile*)`; `writeDebug` on a block
  180 cells wide; a walk back that meets a node the search never reached (a block wider than its nodes' rows); a
  jump for the goal step with a negative direction after it.
