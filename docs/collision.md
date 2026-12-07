# Collisions

Which objects touch, and what their types do about it: the original's `L:\mcx\Object\Collsn.cpp`, ported in MC1-73
to `src/Object/collsn.cpp` and `src/Object/collsn.h`. Collsn.obj runs from `0x00656ad0` to `0x00658290`, 28
functions: `CollisionSystem`, `CollisionGrid` and `GlobalCollisionAlert`. It calls only the base library, the object
queue and the object map (`docs/pathfinding.md`).

## The system

The scenario makes one `CollisionSystem` (0x24 bytes in `systemHeap`, `collisionSystem` at `0x007dd05c`) and reads
its settings from the mission file's `[CollisionSystem]` block:

| Key | Read into | Used |
|---|---|---|
| `XGridSize` | `xGridSize` | squares across, and down too |
| `YGridSize` | `yGridSize` | never (the grid is square) |
| `GridRadius` | `gridRadius` | a square's side, in world units |
| `MaxObjects` | `maxObjects` | overwritten with 1200 (0x4b0) at once |
| `MaxCollisions` | `maxCollisions` | the records, and the pair check's limit |
| `MaxPending` | `maxPending` | never |
| `WarningDist` | `warningDist` | the alerts' range, against a squared distance |
| `AlertTime` | `alertTime` | never |
| `NumAlerts` | the alerts' count | the alerts' table |
| `CollisionHeapSize` | a local | overwritten with 0xffff at once |

The first key missing ends `init` with the FIT file's error. Then `init` makes the system's own heap,
`collisionHeap` (a C-library `UserHeap` of 0xffff bytes), the records (`maxCollisions` of 0x10 bytes in it), the
grid (0x48 bytes in it) and the alerts (0x0c bytes from the C library, their table in `systemHeap`).

The disc's missions (`MISSION.FST`) all have `MaxPending` 40, `WarningDist` 250, `AlertTime` 2.5, `NumAlerts` 20
and `CollisionHeapSize` 16383:

| Missions | `XGridSize`, `YGridSize` | `GridRadius` | `MaxObjects` | `MaxCollisions` |
|--:|---|--:|--:|--:|
| 55 | 24, 24 | 200 | 300 | 100 |
| 43 | 36, 36 | 200 | 300 | 100 |
| 4 | 24, 24 | 200 | 300 | 30 |
| 2 | 36, 36 | 640 | 300 | 15 |
| 1 | 24, 24 | 640 | 600 | 15 |
| 1 | 24, 24 | 640 | 300 | 15 |
| 1 | 48, 48 | 200 | 300 | 100 |

The editor's `EDITSCEN.FIT` has a block of 200 squares with no `WarningDist`, `AlertTime` or `NumAlerts`, so its
`init` stops at `WarningDist`.

## Each frame

`checkObjects` clears the grid and the records, then walks `objectList`'s first three lists: the default list and
the two sides' mechs. The terrain blocks' lists after them are never walked. Each object with a type goes into the
grid (if it can collide, +0x24) and has its `handleStaticCollision` run. The artillery strike's and the explosion's
handlers check them against the objects on the terrain blocks' lists around them through `detectStaticCollision`.
Then `createGrid` checks every pair that might touch.

`detectStaticCollision` and `checkExtents` read nothing of the system they are called on, so a strike or explosion
checks its pairs even with no collision system (`collisionSystem` 0, a world with no mission): the original called
them through address 0 and they ran all the same. The port has both as static functions, so it does the same.

The grid is `xGridSize` squares on a side, each `gridRadius` world units, centered on the world's 0,0 (half a square
more each way). An object wider than a square goes on the giants' list. Any other goes into the square under it,
held to the grid's edge: x and y are counted from the grid's corner, in squares, x stored to a float on the way and y going to floor as the x87 holds it; the radius is `gridRadius` as an unsigned integer stored to a float. A grid node (an object in a square, or in the giants' list) is 8 bytes. `gridOrigin` is kept and not read, and `ySize` is `xGridSize`, as written. The pairs checked are:

- the giants among themselves;
- each object in a square against the giants, the rest of its square, the square to its right, the one below right
  and the one below.

The square below left is never checked. Pairs of classes that never meet are skipped (0x1d with 0x1d, 5 with 5,
and 0x1e and 0x1f among themselves). The check stops at `maxCollisions`, but `numCollisions` never counts, so it
never stops unless `MaxCollisions` is 0. Then nothing is checked.

`detectCollision` decides whether a pair meets:

- Two movers (classes below 5) meet when they stand in the same movement cell.
- Any other pair meets when their circles overlap across the ground.

`detectStaticCollision` adds a rule for a mover (classes 2, 3, 4) or class 8 against anything but classes 0x15 and
0x18: they don't meet when the mover's movement cell can be crossed.

A pair that meets goes to `checkExtents`. Each object's type is told (`handleCollision`). An object whose type says
yes, and then says it is destroyed (`handleDestruction`), is taken off its list and deleted (`removeFromObjectList` tries `objectList`'s lists in turn until one lets the object go, `ObjectQueueNode::remove`, which deletes it; the deferred form keeps the delete for the pass's end). Both objects' `getObjectType` and `getExtentRadius` are asked where the original asks them, the answers not read, and the count kept per list while walking them is not read. No type in the game
says yes to both: the ones that take a collision (buildings, terrain objects, turrets, gates, trees) aren't
destroyed by it. So a collision never deletes anything in play.

## The alerts

`checkCollisionAlerts` predicts when two mechs or vehicles will be nearest:

- both must be of class 2 or 3, on the same side unless one is of class 3;
- their squared distance across the ground must be under `warningDist` (250: about 16 units).

It asks each mover's `getStopInfo` (`Mover`, `0x0065b810`) for its stopping time. If they will overlap by then, it
adds an alert (0x10 bytes). Nothing in the game reaches it:

- `detectCollision`'s own check can't pass, since its movers never get there;
- `checkAlarums`, which checks every pair on a side, is never called;
- `findAlert`, the only reader, is never called;
- `getStopInfo` is empty, so the two times are whatever the stack held.

`processCollisions`, `findNextPending`, `addPendingCollision`, `removeCollisions` and `timeToImpact` are never
called. The pending list stays empty.

## Hooks

`collisionHooks.getStopInfo` defaults to the mover's own `getStopInfo` (`0x0065b810`), which is empty: the original's
alert check compares against two stack floats nothing set, and the port's stay 0. The differential test sets it to give
each object's own numbers.


## The port

- **The layouts are the original's** (`docs/class-layouts.md`, "The collision classes"). The system lives in
  `systemHeap` and the grid in `collisionHeap`, beside blocks of the original's sizes (`heapObjectNew`). The tables
  the original filled with pointers (the squares, the nodes, the records, the alerts) are the port's own arrays
  beside their blocks. Each change is written into the block as the original's words (`storeNode`, `storeSquare`,
  `storeRecord`, the alerts' `addRecord`), so both heaps hold the original's bytes.
- **The float math is the x87's at 53 bits.** Each product and sum is a double, rounded to a float where the
  original stores one.
- **FIX (A):** what the original reads or writes outside its memory is guarded (`docs/fixes.md`):
  - no `objectList`, no `systemHeap` for the alerts;
  - a mover with no record on the object map;
  - a static check with no record, no map, or a tile off the map;
  - a grid whose size passes 32 bits;
  - a grid whose tables weren't made (too big for `collisionHeap`, as the editor's 200 squares): `checkObjects`
    stops the game with the Fatal "The mission's collision grid is too big" (units passing through each other would
    be a broken mission that looks like it works). Past the Fatal (a test's ignore) the grid holds nothing;
  - an object a collision destroys. It is taken off its list at once, but deleted when the outermost collision
    call ends, since the original went on reading it after deleting it.
- **FIX (bug) (the switch):** an object with no type among the three lists sent the original back to its list's
  head. The objects before it went into the grid again and again until its nodes ran out (the Fatal
  "No More Collision Nodes"), or, if none of them could collide, for ever. With the bug fixes on it is stepped past.

## Tests

`tests/differential/test_collision.py` (`diff_collision`) loads 3 maps on both sides: Achilles (24 squares of 200),
Bakwoods (36 of 640) and m0506 (48 of 200), each with its own mission's settings. Beside each it makes a map of
random size (2 to 40 a side) with random cells and random settings.

On each map it stands up a world on both sides:

- 6 types, answering yes or no at random;
- 28 objects of random classes, sides and sizes, around 4 centers, on the object map;
- `objectList`'s 5 lists, the objects dealt among them;
- the system, after a failed `init` with a key missing half the time.

Then it runs 300 rounds (150 on the made-up map). Each round moves about half the objects, deals the lists again,
and makes 1 to 5 random calls to every function above. About a third are `checkObjects`. For the alerts, pairs
of mechs are put close together. After each call it compares:

- the answer, the asserts and Fatals;
- every `handleStaticCollision`, `handleCollision`, `handleDestruction`, `getStopInfo` and delete, in order, and
  every `getExtentRadius` (each pair the grid checks asks it, so a pair checked on one side only shows);
- the lists, the system's and grid's fields, the statics, the alerts and their records;
- `collisionHeap` byte for byte, and `systemHeap` every 25 calls.

`test_collision_all.py` (`diff_collision_all`) does the same on all 73 maps, 40 rounds each.

`tests/test_collision_bounds.cpp` (`collision_*` in `mcgtests`, and under ASan) runs each guarded case. Each test
fails with its guard taken out: the original's read through address 0, its writes past the grid, (under ASan) its
use of the deleted object, or, for the two grids with no tables, the missing Fatal.
