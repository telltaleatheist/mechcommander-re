# Pilots

Every unit has a pilot: the original's `MechWarrior` (`L:\mcx\Object\Warrior.cpp`, 0x1e5c bytes, made beside its
block in `systemHeap`). The pilot holds the unit's orders and the path it is following, and decides where its unit
goes. The original's file has 138 functions. MC1-96 (part 1) ported the pilot's core and its movement to
`src/Object/warrior.cpp`. Parts 2 (orders, tactical orders, alarms) and 3 (the decision trees, combat, the brain)
follow.

## What part 1 ported

| What | Functions |
|---|---|
| Making a pilot | `operator new` `0x006a17d0` (systemHeap; FIX (A): none with no heap), `operator delete` `0x006a17f0`, `lobotomy` `0x006a1810`, `init` `0x006a1850` (the fields), `init(file)` `0x006a1b60` (the profile), `destroy` `0x006a2450` |
| The unit and side | `getGroup`, `getPoint`, `onHomeTeam`, `underHomeCommand` (`0x006a2b10` to `0x006a2b70`), `setTeam` `0x006a2e00`, `setVehicle` `0x006a2e20`, `getVehicleStatus` `0x006a3050`, `isJumping` `0x006a36e0` |
| The move orders | `_MoveOrders::init` `0x006a2160`, `clearMoveOrders` `0x006a3380`, `setMoveGoal` `0x006a3410`, `pausePath`, `resumePath`, `rethinkPath`, `getMoveDistanceLeft` (`0x006a3520` to `0x006a3660`), `getMovePath` `0x006a3700`, `setMoveWayPath`, `addMoveWayPoint`, `setMoveGlobalPath`, `requestMovePath` (`0x006a38c0` to `0x006a3a00`), `calcMovePath` `0x006a3a30`, `getNextWayPoint` `0x006a4ce0`, `calcWithdrawGoal` `0x006a5840`, `movingOverBlownBridge` `0x006a5b40`, `setMoveSpeedType` `0x006a84f0`, `setMoveSpeedVelocity` `0x006a8500` |
| Helpers | `vectorOffset` `0x006a55a0` |
| The pilots' list | `MechWarriorManager::init` `0x006ab610`, `set` `0x006ab660`, `get` `0x006ab680`, `destroy` `0x006ab560` |

### The TacticalOrder subset (part 2: don't port these again)

A `TacticalOrder` (0x138 bytes, `warrior.h`; its 15 way points at +0x24) is part 2's. The pilot holds several
(its current, last and three queued orders), so part 1 ported only what the pilot's own functions need:

- `init` `0x006c54e0` and `init(origin, code, unitOrder)` `0x006c5510`;
- `getWayPoint` `0x006c5650` and `setWayPoint` `0x006c5690` (FIX (A): an index outside the 15 reads the origin and
  writes nothing);
- `isMoveOrder` `0x006c5780` and `isWayPathOrder` `0x006c57a0`;
- `destroy` `0x006c7a30`;
- the copy constructor `0x00602ea0`.

The rest of `TacticalOrder` is still to port, in part 2.

## Calls still to come (`warriorHooks`, `warrior.h`)

The pilot's calls into parts 2 and 3 are hooks, unset doing nothing (0, or "none queued"):
`enableTacOrderQueue` `0x006a25a0`, `clearAlarm` `0x006a7440`, `calcRank` `0x006ab190`, `_AttackOrders::init`
`0x006a2250`, `orderPowerUp` `0x006a9610`, `clearCurTacOrder` `0x006a66e0`, `handleAlarm` `0x006a7310`,
`triggerAlarm` `0x006a72c0`, `getLastTarget` `0x006a3180`, `peekQueuedTacOrder` `0x006a27f0`, `setAlarmTacOrder`
`0x006a7160`, `radioMessage` `0x006a2280`. Mover's calls into the pilot go straight to the port where the function is
ported (`setTeam`, `setVehicle`, `pausePath`, `onHomeTeam`, the fields), and through these hooks otherwise.
`contactHooks.pilotSensorSkill` and `radioMessage` in the contact code are left for part 2.

### Swapped by MC1-72

The long-range map (`GlobalMap`, MC1-72) isn't merged yet, so `calcMovePath` reaches it through `warriorHooks`. MC1-72
replaces each with the direct call:

| Hook | The original's |
|---|---|
| `globalCalcPath` | `GlobalMap::calcPath(startArea, goalArea, path)` `0x006bfef0` on `GlobalMoveMap` |
| `globalDoorWorldPos` | `GlobalMap::getDoorWorldPos(row, col, cell)` `0x006bf830` (the pilot passes -1, -1) |
| `areaClosed`, `areaType` | the area table, `GlobalMoveMap` +0x34: an area's closed flag (+0x19) and type (+0x08) |
| `doorOpen` | the door table, `GlobalMoveMap` +0x38: a door's open flag (+0x07) |
| `calcGlobalStepPath` | the unit's vtable +0x280 (`Mover`'s `0x0068b110`; the mech's and vehicle's own after MC1-72) |

## calcMovePath

`calcMovePath(selectionIndex, moveParams, initPos)` finds the path to the pilot's move goal. The path goes in
`movePath[0]` when the unit is following none, else in `movePath[1]` (the next). It is one of three kinds:

- an escape path (move params bit 13);
- a short path, when the goal is within `SimpleMovePathRange` tiles, or when the team's long-range routes are off
  (`LongRangeMovementEnabled`), toward a point that far along the way. A short path not found falls to the long
  route when the team has them;
- otherwise a long-range route through the long-range map's areas, a step at a time. Each step's path runs to the
  door out of its area. The last step's path runs to the goal.

Its settings are the exe's defaults until `loadMoverGameSystem` (`0x00683e00`) reads `gamesys.fit`'s
`[Pathfinding]` block over them. The shipped file (in `MISSION.FST`) sets:

| Setting | Address | Exe's default | `gamesys.fit` | What it is |
|---|---|--:|--:|---|
| `SimpleMovePathRange` (`SimplePathTileRange`) | `0x0079482c` | 7 | 10 | the short path's reach, in tiles each way (and `PathFindMap`'s size, `2n + 1`) |
| `MoveMarginOfError[2]` | `0x00790e34` | 5.0, 10.0 | 3.0, 4.0 | [0] a path step's (the movers'), [1] the goal's: within it, the unit is there |
| `GroupMoveTrailLen[2]` (`GroupMoveTrailLength`) | `0x007932fc` | 0, 1 | 1, 3 | a group's trail: [0] steps taken off per [1] places in the selection |

**Quirk (kept, when ported):** the loader reads `GroupMoveTrailLength` twice. The differential tests use the exe's
defaults, as the original's memory holds them.

Failing, it puts its answer in `LastMoveCalcErr` and raises alarm 0xf with it:

| Answer | Why |
|--:|---|
| -1 | no goal |
| -2 | the goal object is gone |
| -3 | the vehicle's `calcMoveGoal` failed (never: `Mover`'s always answers 0) |
| -4 | already there (within `MoveMarginOfError[1]`; a NaN distance counts as there), or a group's trail left no steps |
| -5 | no escape path, or no short path |
| -7 | no long-range route |
| -8 | a step's path wasn't found (-12 when the search gave up, its -999) |
| -11 | the door ahead is shut: the route is dropped and asked for again |
| -13 | no way from where the unit stands (no area under it, its area closed, or the route search failing): the goal goes back to the pilot as an alarm move order (`setAlarmTacOrder`) |

## vectorOffset

From a crossable start it answers that point with the ground's height. Otherwise it walks half-cell steps (from
`from` toward `to`, or back from `to` when reversed) through uncrossable cells, and answers a step past the first
crossable one. **Quirk (kept):** the cell tested is the one before the step. It stops once the walk covers the whole
distance (from `from` to `to`, heights included). FIX (A): it also stops at the first tile past the map's memory,
where the original read on past the map (`docs/fixes.md`).

## calcWithdrawGoal and the x87 NaN

`calcWithdrawGoal(range)` walks the unit away from the enemy along the enemy team's escape vector, half a cell at a
time, stopping at the map's edge, at a tile with no crossable cell, or once it has gone `range`. **Quirk (kept):** the
original's compares test one x87 flag (`test ah, 0x40` after the length's `fcomp`; `test ah, 1` in the walk), and a
NaN sets it too. A NaN length happens when a unit of the other side stands exactly on this one (0/0 in
`calcEscapeVector`). The original then counts the length as zero and answers the unit's own place. A NaN range walks
on. The port reads both as the original does (`!(len < 0 || len > 0)`, `!(gone >= range)`).

The same single-flag compares are kept in two more places:

- `setMoveGoal` (`0x006a3434`, `0x006a34cd`): a goal under -10 high is put on the ground, and so is one whose height
  is NaN (`test ah, 1`).
- `vectorOffset`: a NaN length isn't divided by (`0x006a560a`, `test ah, 0x40`); a NaN step answers `from`
  (`0x006a5655`), so a NaN or infinite x or y never reaches the walk; and a NaN distance walks on (`0x006a5743`,
  `test ah, 1`). The distance includes the heights, so a NaN height walks on to a crossable cell, past `to` if it
  must. The first of these can't change the answer on its own: a NaN length comes from a NaN step, which the
  second answers with `from` either way.

## The pilots' list

`MechWarriorManager` keeps the pilots by index. The original's list (in `systemHeap`, 4-byte entries) holds each
pilot's block. The port keeps that list for the heap's sake, and a second list of its own beside it with the pilots
themselves. FIX (A): with no room for the list the manager is left empty; an index outside it reads none and writes
nothing.

## Units and their pilots' paths

`Mover::updatePathLock` asks its pilot for its path (`getMovePath`) and throws the answer away. The call still
matters: when the path the unit is following is finished, `getMovePath` moves on to the next one. The port had
skipped the call (MC1-88, before the pilots were ported); MC1-96 restored it.

`MovePathManager` (`docs/pathfinding.md`) now reads its pilots' fields directly. A request record keeps its pilot's
block address (`_PathQueueRec.pilotBlock`) for the original's layout: a free record can outlive its pilot, and
storing the manager in the original's layout read the freed pilot through the old pointer.

## Fixes

Each is a row in `docs/fixes.md` and guarded in `tests/test_warrior_bounds.cpp` (under ASan too), except `heapCopy`
(a name or file copied with no room), which is reached only from `init(file)` and checked by reading the code.

## Tests

- `tests/differential/test_mover.py` and `test_mover_paths.py`: the units' pilots are real `MechWarrior`s, made and
  init'd on both sides and compared field by field. `test_mover_paths` steps through `calcMovePath` (every answer
  but -3 reached), every other ported pilot function and the manager, in worlds with a MoveMap and the long-range
  map stood in for (`tests/differential/warrior.py`, `tests/probe_warrior.cpp`).
- `tests/differential/test_move.py` and `test_movemap.py`: the path manager with real pilots. `diff_move`'s units are
  stand-ins with no vehicle, so its pilots never reach `calcMovePath` (the original's is stubbed to fail if they do);
  `diff_mover_paths` covers it.
- `tests/test_warrior_bounds.cpp`: the FIX (A) cases.
