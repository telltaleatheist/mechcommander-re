# The map units move on

The ground every unit walks and the paths laid over it: the base of the original's `G:\mcx\ai\Move.cpp` (MCLib's
`Move.cpp` in MechCommander 2), ported in MC1-70 to `src/ai/move.cpp` and `src/ai/move.h`. The map's loading,
heights and first lookups were MC1-43's (`docs/terrain.md`, "The scenario map"). Of the two path searches that
fill the paths, the short-range one (`MoveMap`, MC1-71) is below ("The short-range search"), and the long-range
route (`GlobalMap`, MC1-72, in `src/ai/globalmap.cpp`) after it ("The long-range map").

Move.obj runs from `0x006b8eb0` to `0x006c5190`, 148 functions. MC1-70 covered 84 of them, and three of its
functions the linker put in other objects (`worldToMapPos`, `worldToMapTilePos`, `MoveChunk::init`); MC1-71 adds
MoveMap's 20, and MC1-72 GlobalMap's 43 (with `GlobalMap::calcArea`, which the linker put in bridge.obj at
`0x00654ca0`):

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

- `worldToMapPos` floors, and cuts its vertex's row and column to 16 bits (the original keeps them in shorts).
- `worldCoordToMapCoord` cuts toward 0. `worldCoordToMapCell` and `mapCellToWorldPos` count the cell from the map's top left, and `mapCellToWorldPos` gives its middle.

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
`getTerrainElevation` (as `newTerrainElevation` finds it, `docs/terrain.md`, "Heights"): it holds the corner to the terrain's 240 vertices, not the map's (in the game the scenario map is the land's size, so the corner is inside it), and skips bridge decks; a vertical triangle is fatal.

### ScenarioMap (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `map` | +0x000 | height rows of width cells |
| `height` | +0x004 | rows |
| `width` | +0x008 | columns |
| `baseElevation` | +0x00c | levels added to each cell's |
| `pathMap` | +0x974 | a byte a cell: how many marked paths cross it |

- `ScenarioMap::operator_new` (0x006b9660): From systemHeap, a block of the original's 0x978 bytes (docs/heaps.md, "Objects in a heap").

- `ScenarioMap::init` (0x006b96a0): An empty map of numRows by numColumns (the editor's). Never called; preserved.

- `ScenarioMap::init` (0x006b9840): The terrain's .dat: rows, columns, the base height, then the cells, row after row.

- `ScenarioMap::init` (0x006ba060): Never called; preserved.

- `ScenarioMap::write` (0x006b9a80): The .dat as init reads it (the editor's). Never called; preserved.

- `ScenarioMap::print` (0x006bb290): A debug picture of part of the map into a text file: "." for a vertex with a cell that can be crossed, "X" for one without. Never called; preserved.

- `ScenarioMap::cellPassable` (0x006b9ad0): Whether the movement cell under a world position can be crossed.

- `mapTileCellToWorldPos` (0x006b93f0): A movement cell's middle.

- `calcTileTypeFromIndex` (0x006b9b40): A terrain tile's type from its index in the tile set (the editor's). Never called; preserved.

- `calcOverlayTypeFromIndex` (0x006b9e80): An overlay's type from its tile index (the editor's). Never called; preserved.

- `ScenarioMap::placeTerrainObject` (0x006ba290): Empty in this game.

## The object map

`ObjectMap` (0x10 bytes) keeps a list of records for each row of the map, sorted by column. A record
(`_ObjectPosition`, 0x24 bytes in `systemHeap`) holds:

- the object;
- its vertex and its cell in the vertex;
- its cell counted from the map's top left;
- links to the records before and after it in the row.

`addObject` makes a record and links it in. `updateObject` moves the record to the object's new row and sets its
cells. An object off the map is taken off, with an assert when it is a mover (class 2, 3, 4 or 8), and `updateObject` returns 0.

`getNumObjects` and `getNumSensorBlockingObjects` count a tile's records. Every class blocks sensors except 0x15.

### _ObjectPosition (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `row` | +0x04 | its tile |
| `cellRow` | +0x0c | its movement cell in the tile |

### ObjectMap (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `height` | +0x04 | rows |
| `width` | +0x08 | columns |
| `rows` | +0x0c | a list a row (systemHeap) |

## Paths

A `MovePath` (0x1610 bytes) holds 200 steps of 0x1c bytes. Each step has a vertex and a cell, the distance to the
goal, the cell's middle and the direction from the step before. Around the steps sit the goal, the counts,
`marked` and the long-range route's step (`globalStep`).

- `mark` (never called; preserved) and `unmark` count the path's vertices in `GameMap`'s `pathMap`.
- `lock` sets the steps' lock bits (never called; preserved).
- `isLocked`, `isBlocked`, `crossesBridge`, `crossesTile` and `crossesClosedGate` (and the Clan and Inner Sphere
  versions) look at a run of steps from `start`, where -1 means the current step. `crossesBridge` answers with the
  long-range map's area. `isLocked` also sets `reachedEnd` when the run reaches the path's end, and `crossesTile`, `crossesClosedClanGate` and `crossesClosedISGate` are never called.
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
first, with the unused ones on a free list (at `init`, every record is free, in order, the rest of each as the heap had it).

- `request` takes out the pilot's earlier request and queues the new one.
- `calcPath` takes the front request and has its pilot find the path (`MechWarrior::calcMovePath`), when the pilot
  has a unit.
- `update` does this for up to 5 requests a frame.

### MoveChunk (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `stepCoords` | +0x00 | each step's tile row, tile column, cell row, cell column |
| `stepRelation` | +0x40 | each next step's direction from the one before (0 north, clockwise) |
| `numSteps` | +0x4c | 1 to 4 |
| `data` | +0x54 | the packed word |

### PathStep (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `destination` | +0x0c | the cell's middle |
| `direction` | +0x18 | from the step before (0 north, clockwise) |

### MovePath (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `goal` | +0x0000 | the last step's destination |
| `marked` | +0x1608 | its steps counted in GameMap's pathMap |
| `globalStep` | +0x160c | the long-range route's step it is part of, or -1 |

### MovePathManager (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `queueFront` | +0x2a30 | the next to be found |

- `freeObjectList` (0x006bba10): A row's records freed from its end back, each object told it's off the map.

- `MoveChunk::build` (0x006bc5f0): A chunk of the one cell at a position (a jump's). Never called; preserved.

- `MovePath::init` (0x006bca10): The step counts set; the new most steps any path was made for, or -1.

- `MovePath::getDistanceLeft` (0x006bca90): The distance from a position to a step (-1: the current one), in meters, plus that step's distance to the goal.

- `MovePath::getMoveChunk` (0x006bd0d0): Empty in this game. Never called; preserved.

- `MovePathManager::remove` (0x006bd190): A request taken out of the queue and put at the free list's head.

- `MovePathManager::remove` (0x006bd1f0): A pilot's waiting request taken out, or none.

## The short-range search

`MoveMap` (0x88 bytes, `0x006c0c60` to `0x006c5190`) finds a unit's way around what stands near it: an A* search
over the movement cells of a small block of vertices. `Scenario::init` makes the one the game uses (`PathFindMap`)
and gives it `SimpleMovePathRange * 2 + 1` vertices each way: 15 by 15 (45 by 45 cells) with the exe's default 7,
21 by 21 with `gamesys.fit`'s 10 (`docs/pilots.md`). `Mover::calcMovePath` sets it up and
runs it for each path.

### The block and its costs

`setUp` places the block (its upper-left vertex, rows and columns), the start and the goal (a start with no position is -999999), then gives each cell a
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
the cell beyond it. `cellReached` gets the cell it ends on (its row and column), and `goalWorldPos` its position.

### Doors and escapes

`setUp`'s second version sets a door of the long-range map as the goal (`setGoal(area, door)`); its goal cell is the door's middle cell on the near side, with `doorDirection` the way through it. The goal cells
are the door's cells on the near side, except those a mech stands on, each costing `clearCost / 2` more for every
cell it lies from the door's middle (`markGoalCells`). When the unit is headed to a cell just across the door,
that one alone is the goal. No free cell: `setUp` answers -1, and `Mover::calcMovePath` doesn't search. This version has no mines and no vehicle's middles, and its side's danger counts always.

`calcEscapePath` (with `FindingEscapePath` set) searches to the nearest of many goal cells: every vertex in the
goal's area, or in an area the long-range route reaches from it (`markEscapeGoalCells`). Every guess is 10, so the
search spreads evenly and stops at the nearest goal cell, and gives up at a guess of 500.

`writeDebug` (never called; preserved) draws the search as text: each cell's parent, its cost, and the path.
`init(FitIniFile*)` (never called; preserved) reads a MoveMap file's vertex costs.

### MoveMapNode (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `cost` | +0x00 | what stepping onto it costs; 10000 and over, it can't be crossed |
| `parent` | +0x04 | the step (cellShift's index) back toward the start, or -1 |
| `flags` | +0x08 | 1 open, 2 closed, 4 on the path, 8 a goal, 0x10 a mover stands on it |
| `g` | +0x0c | the cost from the start |
| `hPrime` | +0x10 | the guess to the goal, or -1 before the search reaches it |
| `fPrime` | +0x14 | g + hPrime, its key in the open list |

### MoveMap (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `ULr` | +0x00 | the block's top left vertex |
| `cellULr` | +0x08 | its top left cell, ULr * 3 |
| `maxWidth` | +0x10 | init's sizes, in vertices |
| `maxCellWidth` | +0x18 | maxWidth * 3: a row of nodes (only init sets it) |
| `width` | +0x20 | the block in use, in vertices |
| `cellWidth` | +0x28 | in cells |
| `map` | +0x30 | maxCellHeight rows of maxCellWidth (systemHeap) |
| `startR` | +0x40 | the start cell |
| `goalR` | +0x54 | the goal cell |
| `door` | +0x5c | the long-range map's door the goal is (setGoal(area, door)) |
| `areaSide` | +0x60 | 1: the door's area is the one asked for |
| `doorDirection` | +0x64 | 0 north, 1 east, 2 south, 3 west; -1 not a door |
| `clearCost` | +0x74 | a crossable cell's cost |
| `jumpCost` | +0x78 | what a step past the 8 around adds |
| `numOffsets` | +0x7c | how many of cellShift's steps the search tries |
| `calcTime` | +0x80 | (only writeDebug reads it) |
| `overlayWeightTable` | +0x84 | a weight class's overlay costs (OverlayWeightTable's by default) |

- `MoveMap::setTarget` (0x006c11b0): Never called; preserved.

- `MoveMap::setGoal` (0x006c1270): The goal: a world position, and its cell, given or (row -1) found from the position.

## The long-range map

`GlobalMap` (0x58 bytes, `0x006bd370` to `0x006c0c60`, 43 functions) plans a route across the whole map. The map is
cut into sectors of 10 by 10 vertices. Each sector is split into areas, ground one can walk across without leaving
the sector. Between areas lie doors: runs of movement cells along a vertex's edge where one area meets another.
`Scenario::init` makes the one the game uses (`GlobalMoveMap`) and reads it from the mission's
`data\terrain\<name>.gmm` (`init(File*)`). The game never builds one; the map tool did, with `init(ScenarioMap*, ...)`,
and `write` saved it (the records' list addresses are set afresh on reading). Both are ported and tested.

### The build

- **Areas** (`calcAreas`): each vertex of a sector with no area yet starts a new one and floods the sector's
  ground from it (`fillArea`, through the four neighbors). A vertex joins when one of its cells can be crossed, it
  isn't blocked (`isLRBlocked`), it isn't a wall (a 0x3e overlay, a 0x29 or 0x2a type) and, with `BlockWallTiles`,
  it has no 0x3c overlay. Any other vertex is -2, no area. Bridges flood only along their own way, so each bridge
  is an area of its own (`calcBridges` marks it 1 north-south or 2 east-west). On planet 1 (`CurPlanet`) dirt
  roads are left out of the ground's fill.
- **Doors** (`calcGlobalDoors`): sector by sector, each vertex whose neighbor to the east (then the south) is in
  another area marks the movement cells on that edge that cross over. Runs of marked cells to the same area
  become doors, gathered from the sector's last column (or row) back. `addDoor` skips a door already listed at the
  same place, length and way. `endDoorProcessing` moves the list into its own block, with room for two more
  records after the doors: the search's start and goal.
- **Each area's doors** (`calcAreaDoors`): a list of the area's doors and which side of each it is on.
- **Links** (`calcDoorLinks`): for each door and each of its two areas, a link to every other door of that area
  with what crossing the area between them costs (`calcLinkCost`). That cost is a short-range search: it uses
  `PathFindMap` over the area's sector, from the first door's middle cell to the second's, with bridges made cheap.
  It is 9999 when there is no way, and -1 or -2 when a door isn't on the area. On planet 1 the first 0x87 weights of each weight class are cleared first.
- **The area map** stays a word a vertex (`areaMap`, -1 none, -2 can't be crossed), or becomes a byte a vertex
  (`areaMapSmall`, 0xff none) when there are under 256 areas.
- **The cost table** (`calcPathCostTable`): for every pair of areas, how many doors the route between them takes
  (0xff for 255 and over; 0 to itself). `getPathCost` reads it; the short-range search's escapes use it (`markEscapeGoalCells`).

### The long-range search

`calcPath(startArea, goalArea, path)` is an A* search over the doors:

1. `setStartDoor` and `setGoalDoor` fill the two spare records: the start in the start area, the goal in the goal
   area, each linked at cost 1 to its area's doors, and those doors linked back to it.
2. The guess (`calcHPrime`) is the number of sectors across plus down from the middle of the door's two areas'
   sectors to the goal area's sector.
3. The open list is the short-range search's `PriorityQueue` (5000, made by whichever search runs first), keyed by
   g + guess.
4. From each door taken off the list, the search follows its links into the area on the far side of the way it came
   in. A link of 10000 or more, or a closed door (`closeDoor`, `closeArea`), is a wall.
5. A cheaper way to a door already reached is carried on to the doors beyond it (`propogateCost`, recursive).

The route is written from the goal back: for each step, the area it crosses, the door it leaves by and what the
doors after it cost. Its length goes into the cost table as well. `calcPath(vector, vector, path)` finds the two
positions' areas and searches between them.

`openDoor`, `closeDoor` and `closeArea` are how gates and destroyed bridges change the routes. `closeArea` also
clears the area's row and column in the cost table. A falling bridge calls `closeArea` directly (`docs/bridges.md`);
the pilots call `calcPath` and `getDoorWorldPos`, and each step's path is the unit's `Mover::calcMovePath` door
overload (`docs/pilots.md`, `docs/movers.md`).

`print` (never called; preserved) draws the area map as text. `setTempArea` and `calcSectorPaths` (empty) are never
called; preserved.

### DoorInfo (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `side` | +0x2 | which of the door's two areas this one is |

### DoorLink (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `door` | +0x0 | the door it leads to |
| `side` | +0x2 | the area's side of that door |

### GlobalMapArea (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `sectorRow` | +0x00 | its sector |
| `doors` | +0x04 | numDoors DoorInfos |
| `type` | +0x08 | 0 ground, 1 a north-south bridge, 2 an east-west one |
| `field0d` | +0x0d | 1 when made (nothing here reads it) |
| `field11` | +0x11 | -1 when made |
| `closed` | +0x19 | closeArea's 1 |
| `field1d` | +0x1d | 0 when made |

### GlobalMapDoor (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `row` | +0x00 | its first vertex |
| `cellRow` | +0x04 | and movement cell in it |
| `length` | +0x06 | in cells |
| `open` | +0x07 | closeDoor's 0, openDoor's 1 |
| `area` | +0x0b | the areas on its two sides |
| `field0f` | +0x0f | 1 (nothing here reads them) |
| `direction` | +0x13 | 1: the cells run down a column, the areas east and west; 2: along a row |
| `numLinks` | +0x15 | its links into each side's area |
| `links` | +0x17 | DoorLinks |
| `cost` | +0x1f | the search's: what the link to it cost |
| `parent` | +0x23 | the door before it, -1 none |
| `entrySide` | +0x27 | the side the search came in from |
| `flags` | +0x2b | 1 open, 2 closed |
| `g` | +0x2f | the cost from the start |
| `hPrime` | +0x33 | the guess to the goal, -1 before the search reaches it |
| `fPrime` | +0x37 | g + hPrime, its key in the open list |

### GlobalPathStep (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `exitCell` | +0x24 | the door's cell the step ends at (row, col) |
| `costLeft` | +0x2c | what the doors after it cost |

### GlobalMap (`move.h`)

| Field | Offset | Meaning |
|---|---|---|
| `startRow` | +0x00 | init(ScenarioMap*)'s second and third arguments, kept and never read |
| `height` | +0x08 | rows |
| `width` | +0x0c | columns |
| `sectorDim` | +0x10 | a sector's side in vertices (init's 10, the constructor's 12) |
| `sectorHeight` | +0x14 | sectors down |
| `sectorWidth` | +0x18 | sectors across |
| `areaMapSmall` | +0x2c | each tile's area when there are under 256 (0xff none), else null |
| `areaMap` | +0x30 | each tile's area otherwise (-1 none, -2 can't be crossed) |
| `doors` | +0x38 | numDoors, then the search's start and goal doors |
| `doorInfos` | +0x3c | the areas' DoorInfos as the .gmm held them (one block) |
| `doorLinks` | +0x40 | the doors' links as the .gmm held them (one block) |
| `doorBuildList` | +0x44 | the doors while the build finds them |
| `costTableCol` | +0x4c | calcPathCostTable's column (the constructor leaves it; 0 here) |
| `goalSectorRow` | +0x50 | the goal area's sector (calcHPrime's) |

- `GlobalMap::exitDirection` (0x006bf790): The way a door is crossed leaving an area, -1 when the door isn't on it.

- `GlobalMap::getDoorTiles` (0x006bf7e0): A copy of the area's door'th door.

- `GlobalMap::getDoorWorldPos` (0x006bf830): A movement cell's middle (cell[0] its row, cell[1] its column) on the ground; the area and door aren't read.

- `GlobalMap::resetStartDoor` (0x006bfb40): The start's links back taken off the area's doors.

- `GlobalMap::destroy` (0x006c0b20): Everything freed. The areas' door lists and the doors' links are freed one by one only when they aren't in the .gmm's single blocks.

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
- **`cellReached` and `MovingObject` are used unchecked:** `calcPath` writes the goal cell through its pointer, and
  `setUp` and `adjacentCellOpen` ask `MovingObject` its side. The game always gives both.

GlobalMap's:

- **`init(rows, columns)` swaps the sizes.** The first count becomes the width and the second the height, the other
  way from the scenario map, and both sector counts come from the first. The maps are all square.
- **The open list's key is changed by door number.** When a cheaper way reaches a door already on the open list,
  `calcPath` and `propogateCost` change the key of the queue's item at the door's number, not the door's place in
  the queue. Some other door's key changes, and the door keeps its old one. This can change which route the search
  finds first. Past the queue's items, the entry there (a leftover of an earlier search, or what the heap held
  before the list) can rise into the list and come off it as the next door; a door this search never reached has no
  side, and the original reads wild. Only a reopen spreads that far, and the mission maps never reopen (their
  guess never overestimates); the test's reopen case (`reopen_searches`) fills those entries with the start door.
- **A door reached again through its parent gets the wrong side.** `calcPath` passes on its own door's side, not
  the next door's, when it carries a cheaper way through a door whose parent it is.
- **GlobalMap's open-list items leave their row and column unset.** The search fills only the key and the door,
  so `openlist.dbg` prints whatever the original's stack held there (the port's are 0).
- **`calcAreas` makes one area record more than there are,** and leaves +0x15 of each as the heap block held it.
- **An area's door count is a byte.** Over 127 doors its list would go wrong (no real map comes close).
- **`addDoor` has room for 5000 doors** and writes on past them into the heap.
- **`write` makes the cost table afresh** and leaves the old one in the heap.
- **A map written after a search doesn't read back.** A search leaves the start and goal records' link counts at
  its own areas' door counts, not the build's (`setStartDoor` and `setGoalDoor` set them; the resets leave them).
  `write` saves each record's links by its count but `numDoorLinks` as the build counted it, so the file holds
  fewer links than it says. Read back, every door record after the links is out of step, and the next search
  writes past the links' block. Nothing in the game calls `write` (the map tool wrote the `.gmm` files after
  building), so no player meets it; the test reads back only maps written straight after their build.
- **`m0506.gmm` is older than the version word.** 72 of the 73 `.gmm` files start with 0x22569; `m0506.gmm` starts
  straight with the header (`startRow` 0), so `init(File*)` stops the game at its first word ("Bad version number in
  Global Map"). No campaign mission loads it: `mechcmdr1.fit`'s list skips `mis0506`, and the last mission,
  `mis0507` ("Mid 0506"), plays on `m0506m`, whose `.gmm` has the version. Past that Fatal (an ignored one), the
  header is read one word out, `numDoorLinks` comes out 0xfffefffe, and the links are read through the failed
  malloc's 0. `test_globalmap.py` leaves that read out; the map's made-up map is still searched.
- **`print` draws only when there is no word-a-vertex area map,** so the vertices it reads are through address 0.
- **The constructor (inlined in `Scenario::init`) leaves `pathCostTable` and +0x4c** as the heap block held them.
  `destroy` would free that stale table; `init(File*)` always sets it first, so the game never does. The port
  starts both at 0 (FIX (A)).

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

`moveHooks.globalPathCost` stands in for `GlobalMap::getPathCost` when it is set: the tests give the short-range
search a cost table of their own with it. Unset, `GlobalMoveMap`'s own answers.

## The port

- **The layouts are the original's** (`docs/class-layouts.md`, "The path classes"), since the tests compare their
  bytes:
  - `MoveChunk` and `MovePath` live in their heap blocks (from `systemHeap` once it is made, else the C library).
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
  `ObjectBlockManager` and `createObject` (later stories), and isn't tested. Its last step clears word1 bits 7 and 8 of each cell (a buffer nothing fills, or'd in).
- **MoveMap** lives in its heap block, with the original's constructor (inlined in `Scenario::init` at
  `0x00733125`) as its defaults; each change is written into the block (`storeMoveMap`). Its nodes (0x18 bytes
  each) are a `systemHeap` block of the original's layout. Its FIX (A) guards (`docs/fixes.md`):
  - a node past the allocation (a block bigger than `init`'s) reads as a wall, and a write to it is lost;
  - weights outside `OverlayWeightTable`, overlays past the index table and sides outside the gate table;
  - more steps than `cellShift`'s 104;
  - a door outside the long-range map's list (zeros), a door's way outside `setGoal`'s table (-1, no way), door
    cells past `doorCellState`;
  - no `MovingObject` (side 0, not a vehicle), no long-range map (area -1), no mech lists;
  - a null `cellReached` or start position;
  - a parent outside `cellShift` when the path is written;
  - the "Bad Move Goal" message and `writeDebug`'s rows, longer than the original's buffers.

- **GlobalMap** lives in its heap block (`operator new`), with the inlined constructor's defaults; each change is
  written into the block (`storeGlobalMap`). Its records (areas, doors, door lists, links, the area maps, the cost
  table) are `systemHeap` blocks of the original's bytes, and the pointers inside them are 32-bit heap addresses.
  Every read and write of a record goes through the heap (`heapBytes`):
  - **inside `systemHeap`'s committed memory, the original's bytes,** even past the record's own block (a door
    number past the list, `addDoor` past its 5000). The heap is laid out as the original's, so those reads and
    writes land where the original's did, and are kept;
  - **outside it (address 0, a stray address), FIX (A):** reads are 0 and writes are lost.

  Its other FIX (A) guards (`docs/fixes.md`): a division by a sector size of 0; no `PathFindMap` (cost 9999); no
  record or cell to write into or read from; no map (vertex 0, height 0); no open list in `propogateCost`; a queue
  index past the open list; calcGlobalDoors' 120-cell grid (on the original's stack) past its end; the route's
  steps past the caller's 0x50; `print`'s line past 500 bytes.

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

`tests/differential/test_globalmap.py` (`diff_globalmap`) runs GlobalMap on both sides on the 3 maps, with
`test_move.py`'s worlds and `PathFindMap` made as `Scenario::init` makes it:

- **The mission's .gmm**, read into a GlobalMap made as `Scenario::init` makes it, then 300 rounds of: routes
  between areas (some -1 or past the count) and between world positions, the route costs, the doors' ways, tiles
  and positions, the guesses, the start and goal records, `propogateCost` on a search's leftovers, the areas' door
  lists, `calcArea`, doors opened and closed and now and then an area closed.
- **A made-up map** beside each (20 to 40 a side, multiples of 10) with random cells, walls, blocked vertices and
  lines of the four bridge overlays: the build (`init(ScenarioMap*)`) on planet 0 or 1, with `BlockWallTiles` 0 or
  1, then searches on it. Under 121 areas it is also written (the two files compared byte for byte), read back into
  another map and searched.
- **The build's steps alone** on a fresh map: the fills from random vertices, the sector areas, the areas,
  `setTempArea`, `addDoor` (duplicates too) and the door list.

After each call it compares the answer and outputs, the asserts and Fatals, the map's 0x58 bytes, the statics and
the open list's count, and `systemHeap` byte for byte every 25 calls. `test_globalmap_all.py` does the same on all
73 maps, 100 rounds each, and also builds each square mission map of whole sectors from its own cells. The whole
sweep takes over three hours, so the ledger runs it in four map ranges, `diff_globalmap_all_1` to `_4`, each well
under its cap. Each map draws from its own random stream (from the seed and the map's name), so the four together do
just what one run of all 73 would. It prints a line as each map finishes, with each phase's seconds, so a stall
shows the map it's stuck on.

Where the original goes past its memory, the test keeps clear:

- every route gets a steps buffer, as every caller gives;
- the overlay weights are not negative: a negative one makes the links' short-range searches loop
  (`propogateCost`) without end, as in "Quirks kept";
- before a build or the steps, the free blocks get the same random bytes on both sides. The build's blocks are
  read before they are all written, and the two sides' free memory differs;
- the doors' links are zeroed before the steps' map is destroyed (the build always makes them first);
- the fills' random area numbers stay on a map of their own, destroyed before the areas are built;
- the open list's node words after the key and id are left out of the heap comparison, and so are the items' row
  and column in `openlist.dbg`: for GlobalMap's items the original's are what its stack held;
- so are the open list's entries past its items, as in MoveMap's test: no search reads them, and they hold what the
  heap held before the list;
- `m0506.gmm`, the one file without the version, isn't read (see "Quirks kept");
- on a made-up map, `getDoorWorldPos` keeps off the last vertex row and column. A made-up map is smaller than the
  mission's land, so the height's triangle there reaches past its cells, into the heap after them on the
  original's side (the port reads an empty cell, `ScenarioMap::cellAt`'s FIX (A)). In the game the scenario map is
  the land's size and the corner is held a vertex inside it.

`getDoorWorldPos`'s height is compared within 1e-6.

A build on a small made-up map asserts some 225,000 times: the links' short-range searches cover 45 by 45 cells and
ask the map about vertices past its edge (`adjacentCellOpen`'s quirk, above). The two sides' asserts match. A build
on a mission's biggest maps is long: m0503's, 180 by 180 vertices, makes 3,370 link costs (441 areas, 483 doors), well
past the harness's usual 2e9 instructions, so the build gets up to 4e10.

`tests/test_move_bounds.cpp` also runs GlobalMap's guarded cases on the port alone: a route of over 0x50 steps (a
120 by 120 map walled into one snake through its 144 sectors) and one with no steps buffer; no `PathFindMap`; no
cost table (a fresh build's); no record, cell or map; areas past the spare record, whose doors are whatever follows
the block (the differential test asks only for areas inside the block, the spare one on built maps: past it, the
original can follow those bytes out of the heap and crash); no `systemHeap`; no open list in `propogateCost`;
sectors of 50 vertices and of 0; and `print`.
