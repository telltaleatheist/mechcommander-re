# Movers

`Mover` is the base of every unit that moves: mechs (`BattleMech`), vehicles (`GroundVehicle`) and elementals
(`Elemental`). The original's `Mover.cpp` and the inline functions of `mover.h` (`L:\mcx\Object\`). Its core is ported
in MC1-87 to `src/Object/mover.cpp` and `mover.h`: the class laid out, `init` and `destroy`, its part id, place,
team, group and pilot, its status changes, its facing, and its lines of fire and sensors. MC1-88 adds how it picks
where to go, asks the pathfinders for the way, and locks the cells ahead. The weapons are a later story's.

## The object

0x8a0 bytes, vtable `0x0077d7ac`, object class 8 (the three kinds set their own). Each unit type's `createInstance`
makes one in `objectCache`. The port lays out every field at the original's offset after `BigGameObject`'s (+0x84),
so the differential test copies a mover field by field between the two sides (`docs/class-layouts.md`). The size is
where the subclasses' own fields begin: `BattleMech::init` and `calcAttackChance` write +0x8a0 first.

What it holds, by where it sits:

| Offset | What |
|---|---|
| +0x88 to +0xc4 | the ground's normal where it stands, its velocity, its frame of reference (the world's at first) |
| +0xc4, +0xc8 | the interface's name for it (a `systemHeap` copy) and its own name |
| +0xf8 to +0x120 | its body locations, armor, inventory (other items, then weapons, then ammo) and ammo types' totals, each from `objectCache` |
| +0x124 to +0x13a | its pilot, sensor, the jammer and ECM trackers it has on its team's lists, and their inventory places (0xff none) |
| +0x13c to +0x14c | its weapons' shortest range, its longest-range weapon's inventory place, its optimal range |
| +0x178 | its top speed, the pathfinders' costs |
| +0x17c to +0x184 | set by `shutDown`, `startUp` and `disable` for the frame |
| +0x188, +0x194 | its group and its commander's id |
| +0x1c4 to +0x1cc | its appearance, control and dynamics |
| +0x1d4 to +0x1dc | a network game's player name (0x100 bytes from `objectTypeCache`), its local and roster ids |
| +0x1e0 to +0x790 | its network messages: status, move, weapon fire, critical hits, radio |
| +0x79c | whether `setPosition` tells its type when it's off the map |
| +0x7c0 | when it last stood on a bridge or ford (`updateHustleTime`) |
| +0x7d0 to +0x7e0 | its crash avoidance: the lock's radius where it stands and the steps ahead it locks, a yield time |
| +0x7e4, +0x7e8 | the steps its range lock holds, and their cells (10 records of tile row, column, cell row, column) |
| +0x888 to +0x898 | its overlay weight class, the time its selection clears, its salvage roll |

`numMovers` (0x007e36f4) counts the live ones. The first `init` makes `Mover::sortList` (0x007e36f8, 100 entries)
and the last `destroy` lets it go. The list itself comes from the C library's `malloc`, its entries from
`objectCache`, and its `destroy` frees those to `systemHeap`, so they are never given back (kept; `docs/heaps.md`).

The movers' roster, `MoverRoster` (0x007dfec0), holds one per part id from 0x200 to 0xfff. `setPartId` puts the
mover in its slot. `setPartId(squad, group, mover)` makes the id `0x200 + (squad * 32 + group) * 12 + mover`.
`getMoverFromPartId` answers from the roster for ids 1 to 0xfff. The original writes and reads outside the roster for
other ids; the port doesn't (below).

## Its side

`setTeam` takes the team's alignment, moves its sensor to the team, and puts the ECM and jammer it carries on the
team's lists (`Team::addECM`, `addJammer`, `docs/teams.md`). It never takes the old ones off the old team's lists.
A unit that changes sides keeps jamming for its old side as well as its new one for as long as it lives. The
old side's ECM check finds it first if it was the first working one in range (`Team::getECMEffect`).

`destroy` takes its current trackers off its current team's lists. In the original the old team's trackers stay,
naming the freed block, and `getECMEffect` reads that block until the heap hands it out again. What it finds there
depends on what was written into it since, so the result is undefined. The port's `destroy` first takes every
tracker naming the mover off all three teams' lists (FIX (A), always on: the read of freed memory can't match the
original, and the port's object is gone). While the mover lives, play is the original's.

The differential test takes the same stale trackers off the original's lists just before its `destroy` (`tidy_trackers`
in `test_mover.py`), so both sides leave the same lists.

A mover's sensor goes back to the sensor manager in `destroy` (`SensorSystemManager::freeSensor`), still naming its
team and still on that team's sensor table: the next mover to take it moves it on.

## Where it stands

`setPosition` keeps the mover inside the map's square: each coordinate past half the map's side is clamped, in the
caller's own vector too. When it isn't clamped, it is checked against the diamond the map is drawn in: `|y - x|` and `|x
+ y|` within `(vertices per side * meters per vertex) / 2 - 1300`, whose corners lie 1300 units in from the middle of
each side of the square. A mover with `checkMapEdge` set that was clamped or lies outside the diamond has its type's
`handleDestruction` called. The object map then moves it, if it is on the map.

`setAwake(1)` wakes it. A shut-down mover (status 5) with a pilot also has its pilot ordered to power up.

`shutDown` (status 4) does nothing to a disabled mover or one shut down or shutting down (5 or 4); `startUp`
(status 3) nothing to a disabled one or one starting or running (3 or 0); `disable` (status 1) nothing to a disabled
one. Each sets its flag for the frame.

## Disabled

`disable(cause)` tells the pilot (alarm 6), sets status 1, and sets the side's "destroyed" cue: friendly if its
alignment is the home team's, else enemy. In a single-player game an enemy mech rolls once, the first time it's
disabled, whether it's left whole for salvage: a percent die against `MechSalvageChance` (0x00790e3c, 100 unless the
mission changes it, so always whole). Then, unless the mission says salvage can't be blown (`CantBlowSalvage`):

- destroyed by causes 2 or 3: one not left whole has every body location destroyed (status 2); one left whole (or
  any, when salvage can't be blown) is added to the salvage;
- any other cause: one not left whole has every body location destroyed (status 2) and is taken off the salvage.

Its sensor is disabled last.

## Facing

The mover faces along its frame's -j turned 45 degrees about k (`turnEighth`, pi/4 in the original's double).

- `relFacingTo(goal)` is the angle from that facing to the goal, in degrees, negative clockwise (`GameObject`'s, from
  the mover's own frame). `relViewFacingTo` is `GameObject`'s, from the screen's up.
- `relFacingDelta(a, b)` is how far apart the two goals' angles are, capped at 180 only when they're on opposite
  sides.
- `getTerrainAngle` is the ground's slope where it stands; `getVelocityTilt` the angle between the turned j and the
  ground's normal; both in degrees.
- `getFireArc` is the class's `FireArc` entry (mech, vehicle, elemental, 0x007dfea4, set by the units' files), else 45.

## relativePosition

`GameObject::relativePosition` (`src/Object/gameobj.cpp`) finds the point `distance` meters from the object along an
angle, then steps back along the line in sixths of a vertex until the step's movement cell changes its line-of-fire
bit. With flags bit 1 it walks from the far end toward the object while the bit is set; otherwise it walks from the
object outward while the bit is clear. The answer is the last point before the change, on the ground.

The mover's own differs in where the far end is and in its precision:

- flags bit 0: the angle is in radians in the world (as `GameObject`'s); otherwise it's in degrees from the mover's
  facing, plus 45, the frame turned by it.
- the reach (`worldUnitsPerMeter * distance`) is rounded to a float before it's used; `GameObject`'s isn't.
- the step (a third of a vertex, halved) isn't rounded between the third and the half, and the x part of the
  direction stays unrounded on the x87 stack.

The walk reads the map's cells between the two ends. Off the map, the original reads past the cells' memory, and the
port's cell lookup answers an empty cell there (`ScenarioMap::cellAt`, FIX (A), `docs/pathfinding.md`). The
differential test keeps both ends on the map.

## Lines of fire and sensors

- `lineOfFire(target)` clears the target's own cells, asks the map (`ScenarioMap::lineOfFire`) from the mover's
  position to the target's, then puts them back. `lineOfFire(point)` asks for the point. Both find the target's map
  cell first and never use it.
- `lineOfSensor(target, terrainBlocks, objectBlocks)` asks the map from 10 meters above the mover to 10 meters above
  the target, both taken out of the way meanwhile. After, both are in the way again, whatever they were before.
- `lineOfSight` asks its team (`Team::lineOfSight`).

## Move goals

`calcMoveGoal` (0x00688310) picks where to stand to reach a goal, or to attack a target there. With params bit 0x20 the
goal is the answer as given. With bit 0x400 it takes a point a vertex and a half from where it stands toward the
goal and hands that to `calcOffsetMoveGoal`. With no target, the goal goes to `calcOffsetMoveGoal` too.

Otherwise it scores every movement cell of the 13 by 13 tiles around the goal's tile in `goalMap` (0x007de670, 39
by 39 ints, cleared first):

- Attacking (the pilot's order, +0x964, 0x10 or 10), a box around the goal for its longest weapon's reach (+0x19
  each), unless the move is the player's or the pilot's range setting (+0xa4c) is 0, 1 or 2. The pilot's attack
  distance (+0x1e14) sets the diamond's radius; a box inside its shortest range (`minRange`) is marked down (-0x20d).
- A diamond at that radius from the goal (+500 a cell), or radius 2 when not attacking.
- The goal's own 3 by 3 (+100), unless the player ordered the move; with params bit 8, where it stands (-10000).
- Every cell loses its distance (rows plus columns) from where it stands.
- Each groupmate's goal cell (-100), when the groupmate's pilot has one (+0xe83, the goal at +0xe90).
- Cells off the map or that can't be crossed (-10000), and each cell's overlay weight for its weight class.

The best 20 (`addGoalCandidate`) are tried in order for a line of fire from the cell to the goal, the target taken
out of the way meanwhile; the first with one wins, else the 20th. The answer is that cell's middle, on the ground,
passed through `calcOffsetMoveGoal` from where it stands.

`calcOffsetMoveGoal` (0x00688090) walks from the goal back toward the start in steps of half a movement cell until a
cell can be crossed, or the start's distance is reached, and answers that point on the ground.

## Move paths

- `calcMovePath` (0x00688f60), type 1, a short path: `PathFindMap` (0x007e36f0, the `MoveMap` the scenario makes,
  `docs/pathfinding.md`) is set up over the tiles around the start (`SimpleMovePathRange` each way: 7 by the exe's
  default, 10 from `gamesys.fit`, `docs/pilots.md`; held at the map's top and left edges). Any other type: the start's sector of the long-range map (`GlobalMoveMap`'s
  `sectorDim`, sector-aligned). A clear cell costs 50 times the seconds it takes to cross it at `maxMoveSpeed`
  (+0x178); a mover with no speed, or a cost under 1, gets no path (0). `pathJump` adds the mover's own jump
  (`getJumpRange`) when the computer runs it on one machine; an elemental near its pilot's last target doesn't jump.
  It sets `DebugMovePathType` to the type, calls `MoveMap::calcPath`, then clears `JumpOnBlocked`.
- `calcEscapePath` (0x00689360): the same block with `FindingEscapePath` set, `MoveMap::calcEscapePath`;
  `escapeGoal` is where the way out leads, -999999 each until one is found.
- `calcMovePath`'s door overload (0x0068b110, vtable +0x280, MC1-101): a long route's step, from `start` across
  `area`'s sector of the long-range map to its `door`. Fatal with no `PathFindMap`. The sector's corner comes from
  the area's record (`sectorRow`, `sectorCol` times `sectorDim`), read before the path is cleared; the speed and cost
  checks are the other overload's (0 for no path). `MoveMap::setUp`'s door overload sets the block up over the
  sector with the door's cells as the goal (toward `wayPoint`, the route's end); -1 from it (no goal cell) clears
  `JumpOnBlocked` and answers -999. Else `MoveMap::calcPath` writes the path, the goal and the cell reached. Only
  `Mover` has it: the mech and the vehicle use it as is. The pilot's `calcMovePath` calls it for each step of a
  route but the last.

## Path locks

A movement cell's lock bit is `word1` bit 15 + k of its tile (`docs/pathfinding.md`). `getPathLocked` and
`setPathLock` work on the cell (radius 1) or the nine around it (radius 3); radius 5 does nothing, and any other is a
Fatal ("Bad PathLock Radius", "Bad PathLock Diameter"). `getAdjacentCellPathLocked` looks at a cell's neighbor in
one of eight directions (`adjCellTable`, 0x007de5c0 area). `updatePathLock` locks or frees where the mover stands
(`crashBlockSelf`'s radius) and, freeing or with the pilot's +0x1dc4 at -1 or below, the steps ahead
(`crashBlockPath`); a mech in a jump does nothing. `setPathRangeLock` frees the steps it locked, then locks its path's
next steps, recording each in `pathLockList` (10 records); a step already locked stops it with -1, the ones before it
kept. `getPathRangeLock` and `getPathRangeBlocked` ask the pilot's path (`MovePath::isLocked`, `isBlocked`).

`bounceToAdjCell` moves a stuck mover to the first of the eight cells around it that's free and can be crossed (an
overlay weighing over 9999 can't), on the ground's 0, and pauses its pilot's path. `updateHustleTime` notes the time
when it stands on a bridge or ford overlay.

`getFireRange`: 0 to 2 the weapon ranges, -1 its optimal range, -2 its longest-range weapon's long range, -3 zero,
-4 `DefaultAttackRange`.

## The weapons

The inventory (+0x114, from `objectCache`) is the other items, then the weapons, then the ammo, as the counts at
+0x118 to +0x11a say. Each item is 0x1c bytes in the original:

- its master id (+0x0) and health (+0x1);
- broken (+0x4) and faces forward (+0x8);
- its amount at the start and now (+0xa, +0xc), its ammo type (+0xe);
- +0x10, +0x14;
- a weapon's effectiveness (+0x16);
- a weapon's range ratings (+0x18, 31 eight-byte entries from `objectCache`).

The port's item is 0x20 bytes, because the ratings pointer is 8 bytes; the block in `objectCache` keeps the
original's size (`heapObjectNew`). Ported with the elementals (MC1-109):

- **`calcAmmoTotals`** (`0x0068ba50`) builds the ammo totals (+0x11c, their count +0x120). Each weapon's ammo type appears once, as a row of three words: its master id, then the shots now and the most. A weapon that fires no missiles (missile type 0) starts at 9999 shots; any other starts at 0. Each ammo item's amount is then added to its type's row. The table is built on the stack (100 rows), then copied to a new block from `objectCache`; an earlier table is never freed.
- **`getWeaponShots`** (`0x0068b760`): -1 for an index that isn't a weapon, 9999 for a weapon with no missiles, else its ammo type's shots. A weapon with no ammo type (-1) reads the word before the totals: their block's header, its size word.
- **`calcLongestRangeWeapon`** (`0x0068bf70`) looks at the working weapons with shots:
  - the one with the longest long range (+0x140);
  - the one with the shortest short range (+0x141; a NaN range counts as shorter);
  - the largest minimum range (+0x13c).

  0xff means none. It answers the first.
- **`calcWeaponEffectiveness`** (`0x0068b820`) times each weapon's effectiveness by the pilot's gunnery × 0.02 (a float; 1 with no pilot), and adds them up through `_ftol`.
  - With setMax, every weapon counts, and the sum goes to +0x144.
  - Otherwise only the working weapons with shots count, and the sum goes to +0x148. The pilot radios 0x23 at none and 0x22 under half the most.
  - Either way, the scenario time is stamped at +0x1b4.
- **`calcWeaponRangeRatings`** (`0x0068b950`, vtable +0x2b0, MC1-136) fills each weapon's 31 range ratings. For each
  range k × `RangeRatingIncrement`: the pilot's gunnery, less 1000 when the weapon can't hit at that range (its short
  range isn't below it, or all of the others are), then damage × that × 10 ÷ the recycle time.

The shared fire rules (MC1-162):

- **`weaponInRange`** (`0x0068b390`, slot 0x294): the weapon's four ranges (+0x68 of its master part). 0 when the distance is within the first (the minimum), else 2, 3 or 4 by the next three, 0 past the last.
- **`isWeaponReady`** (`0x0068c1e0`, slot 0x2cc): 0 for a broken item, else 1 when its ready time (+0x10) is not past the scenario time.
- **`reduceAmmo`** (`0x0068c3f0`, slot 0x2e0): takes the amount from the ammo items of that master id in order, then from the ammo type's total; a total under 1 becomes 0 and runs `calcLongestRangeWeapon`, `calcWeaponEffectiveness(0)` and `calcOptimalRange(0)`. Answers the amount.
- **`deductWeaponShot`** (`0x0068c4f0`, slot 0x2f4) and **`reduceAntiMissileAmmo`** (`0x00687290`, slot 0x54) call it with the weapon's (or the first anti-missile item's) ammo master id when the shots are above 0.
- **`fireAntiMissileSystem`** (`0x006872e0`, slot 0x58): each anti-missile item (count at +0x150, indices after it) with ammo shoots down 1 + a roll of 6 missiles times the system's first figure (`AntiMissileSystemStats`, `0x007918cc`: the Clan system's master id is `MasterClanAntiMissileSystemID`), and sets the shot to (a roll of 6 + 1) times its second. Answers the missiles left, at least 0.
- **`calcAttackChance`** (`0x0068c770`, slot 0x300; `attackChanceExact` is the value the x87 holds on return, which `fireWeapon` truncates; the float is its rounding): -9999 for an index outside the weapons, or with neither target nor point. The pilot's gunnery, changed by `applyDifficultySkill` (`0x0072fc60`: `GameDifficulty` 0 scales by the player's or enemy's first percent, 2 by the second) when there is no network game and a home team. The range classes from `WeaponRange`; -1 outside the weapon's ranges; the modifiers add the range's, the aim's against a mover (class 2), and for the other movers (2, 3, 4, 8) the stationary bonus (`MaxStationaryTime`, `WeaponFireModifiers[23]`), else `WeaponFireModifiers[6]`. The answer is (modifiers + 100) × 0.01 × the skill.
- **`MechWarrior::updateAttackerStatus`** (`0x006a3060`) keeps (part id, time) pairs, up to 50, at +0x128 (count +0x2b8); **`MoverGroup::handleMateFiredWeapon`** (`0x00668c00`) raises alarm 0xd on each member's pilot through `triggerAlarm` (`0x00668b60`).

## Each frame

The AI's controls call `updateDamageTakenRate` (vtable +0x1f8); the network's call the three chunk functions
(+0x244, +0x248, +0x24c, each with list 1) before the pilot thinks (`docs/objects.md`, "Control").

- **`updateDamageTakenRate`** (`0x006873d0`): once the check time (+0xf0) is past (a NaN time counts as past), the
  damage tally (+0xec) per `DamageRateFrequency`, cut to a whole number, above 10 raises the pilot's alarm 2 with
  that number as its cause; the check time moves on one frequency and the tally starts again.
- **`updateWeaponFireChunks`** (`0x00687760`): each shot in list 0 or 1 (+0x270, 0x80 words a list, the count at
  +0x268) is unpacked into `CurMoverWeaponFireChunk` (its hit location -1 until `unpack` sets one). A weapon the
  unit has not got (`isWeaponIndex`, slot +0x2c8) is skipped. `TargetRolo` takes the target type. Type 0 finds its
  target in MPlayer's roster, types 1 and 2 by their part id in the object list; none found is an Assert (a dump is
  written first, the texts say Mover, Terrain or Special target) and the shot is still fired at none. Type 3 fires
  at the middle of its map cell, with the ground's height there (`GameMap`'s `getTerrainElevation`, `0x006ba540`).
  The original passes the point's z from its stack slot `[ebp-0x10]`: after a list's first cell shot it holds the
  last shot's height (stored at `0x006879a4`), before that stale stack; `0x006ba540`'s first touch of the slot is a
  write (`0x006ba84a`), so it has no effect. The shot goes through `handleWeaponFire` (slot
  +0x32c) with the entry angle from a table (0, 180, -90, 90 degrees; none for a cell). The list is emptied.
- **`updateCriticalHitChunks`** (`0x00687b70`): empties the list (+0x670). A mech's own (`0x0067f0d0`) is for the
  mechs.
- **`updateRadioChunks`** (`0x00687c90`): a unit this machine runs (+0x1d8 not negative) says each message in the
  list (+0x778 the count, +0x780 the messages); the list is emptied. **Quirk, kept:** the second list's messages start
  7 bytes after the first's, not 8.

## Quirks

- `setVelocity` copies the other way: the mover's velocity into the caller's vector. The mover's own is unchanged.
- Unselecting a mover another machine runs (`localMoverId` negative) only starts a one-second timer
  (`timeToClearSelection`); it stays selected until then.
- `getVitalInfo` answers the size of the mover's vital-information record (`BigGameObject`'s, its names, 28 bytes for
  each inventory item and nine more, 8 for each critical space of a mech's eight locations), but writes only
  `BigGameObject`'s part.
- `destroy` frees the network player name's block but leaves the pointer, and of the inventory frees only the
  non-weapon items' and the weapons' blocks (the ammo's are never made).
- `setPilot` sets the sensor's range again to its own.
- `setGroup` with a pilot clears the pilot's current tactical order.
- `calcMovePath` type 1 writes the path's goal cell to a local, not the caller's `cellReached`; `calcEscapePath` never
  uses its `cellReached`.
- `calcOffsetMoveGoal` tests each cell before the step after it, so its answer is one half-cell step past the first
  cell that can be crossed.
- `calcMoveGoal`'s 0x400 point takes the ground's height at the offset itself (near the map's middle), not at the
  point, plus the mover's own height. The diamond's row and column carry on from one side to the next. The
  `minRange` box has no lower limit (a negative one marks nothing). The best-20 list puts any cell of the goal map's
  first 20 in its 20th place whatever it held, so the fallback is often the map's top row.
- `calcMoveGoal` looks up the target's facing and each groupmate's pilot's last target, and uses neither.
- `setCellPathLocked` shifts its value in whole: one over 1 sets the bits above too.
- A NaN position or distance can take a different branch here than in the original in three places (the x87's
  compares and ours order a NaN differently): `calcOffsetMoveGoal`'s loop, `pathJump`'s elemental distance and the
  jump check at `0x00688f60`/`0x00689360`. Only a NaN reaches them; left as they are.

## Refit (MC1-108)

- **`needsRefit(ammoOnly)`** (`0x0068c310`, slot 0x2f8) answers 1 for a mech (class 2) with no refit under way
  (+0x7cc none) that is short of something: armor or structure in any location (not with `ammoOnly`), or any ammo
  type under its most. A destroyed arm (locations 4 and 5, state 2) doesn't count. Others answer 0. A location past the body list has
  its armor checked only (`0x68c34d`).
- **`calcOptimalRange(target)`** (`0x0068bc40`, slot 0x2b8) works out the range the unit likes to fight at, from the
  target (none: its pilot's last): 10 meters inside the unit's own range when the target is a mover (classes 2, 3, 4, 8) that
  can fire and whose own range is shorter; else each rating's total over the working weapons with shots (the first
  figure of the pair), the best rating, ties broken by the second figure, then by the highest; times
  `RangeRatingIncrement` (30). None (0) when no weapon works. It answers 1 when the range changed. The scenario time
  is stamped at +0x1b8. The compare is made on the x87's wider product, before it is rounded to a float.
- The Refit globals (`RefitRange`, `RefitCostArray`, `RefitTime`, `RefitAmount`) are set from the game system file by
  the game's setup, not yet ported; they are 0 until then (as the original's, which the system file sets). `DoRefit` is in `docs/pilots.md`.
- The body location (`MoverBodyLocation`) holds its structure and its maximum, and its state (0 sound, 1 hurt, 2
  destroyed); the armor locations (`MoverArmorLocation`) the armor now and most. A refit vehicle's points are its
  fifth armor location's (`docs/vehicles.md`).

## gamesys.fit's mover settings (MC1-114)

`loadMoverGameSystem(file, float)` (`0x00683e00`, `Mover.cpp:409`; the float is never read) reads nine blocks of
`gamesys.fit` into globals of `Mover.obj`, `Warrior.obj`, `Mech.obj`, `Contact.obj`, `Move.obj` and `mission.obj`. Its
one caller is `Scenario::init` (`0x007307d9`), which isn't ported, so nothing in the port calls it yet. Each global
sits in `mover.h` (or the header it was already in) with its address; the table has the key each takes.

| Block | Keys, in the order read (a global that was already in the port has its header) |
|---|---|
| `Pathfinding` | `LongRangeMovementEnabled` (3 flags), `SimplePathTileRange` (`SimpleMovePathRange`), `DelayedOrderTime`, `MoveTimeOut`, `MoveYieldTime`, `GroupMoveTrailLength` (twice), `GroupOrderGoalOffset`, `MoveMarginOfError`, `OverlayCellCosts` (3375 words, `OverlayWeightTable`) |
| `OptimumRange` | `NumRangeRatings`, `RangeRatingIncrement`, `MinRangeIncrement`, `MinRangeModIncrement`, `MaxWeaponRangeMod` |
| `Mover:General` | `BlockCaptureRange`, `RefitTime`, `RefitRange`, `RefitAmount`, `RefitVehicleArmorCost` (`RefitCostArray[0][0]`), `RefitVehicleInternalCost` (`[1][0]`), `RefitVehiclePointsToAmmo` (`[2][0]`), `RefitBayArmorCost` (`[0][1]`), `RefitBayInternalCost` (`[1][1]`), `RefitBayAmmoCost` (`[2][1]`) |
| `Mover:FireWeapon` | `WeaponFireModifiers` (30), `FireArc`, `AimedFireAbort`, `AimedFireHitTable`, `DisableAttackModifier`, `DisableGunneryModifier`, `SalvageAttackModifier`, `MaxStationaryTime` |
| `Mover:Damage` | `HitLevel` (`hitLevel`), `PilotingCheckFactor` |
| `Components` | `ClusterSizeSRM`, `ClusterSizeLRM`, `InnerSphereAntiMissile` (`AntiMissileSystemStats[0]`), `ClanAntiMissile` (`[1]`) |
| `Warrior` | `DefaultAttackRadius`, `WarriorRankScale`, `ProfessionalismTable`, `DecorumTable`, `AmmoTable`, `PilotCheckHalfRate`, `PilotCheckModifiers`, `DamageRateFrequency`, `AttitudeEffect`, `MovementUpdateFrequency`, `CombatUpdateFrequency`, `CommandUpdateFrequency`, `ContactUpdateFrequency`, `PilotCheckUpdateFrequency`, `FireOddsTable`, `SkillIncreaseCap` (`IncreaseCap`), `SkillMax` (`MaxPilotSkill`), `SkillMin` (`MinPilotSkill`), `JumpSkillMod` (`PilotJumpMod`) |
| `Sensors` | `AutomaticSuccess` (`SensorAutomaticSuccess`), `SensorSkillMoveRange`, `SensorSkillMoveFactor`, `SensorModifiers` (`SensorModifier`), `BaseSensorRollTarget` (`SensorBaseChance`), `SensorSkillFactor`, `BlockingObjectModifier` (`SensorBlockingObjectModifier`), `ShutdownMech` (`SensorShutDownMechModifier`), `SensorRangeModifier`, `SizeModifier` (`SensorSizeModifier`), `SensorMasterIDs` (read, kept nowhere), `BlockingTerrainModifiers` (`SensorBlockingTerrain`) |
| `Skills` | `Skill Attempt` (`SkillTry`), `Skill Success` (`SkillSuccess`), `WeaponHit`, `KillSkillValues` (`KillSkill`), `Sensor Contact Skill` (`SensorSkill`) |

How it answers:

- A failed read or block answers its code at once (`0x68486e`), and what it had read stays written. All 0 is a full read; the
  answer is the last read's.
- Four reads fall back instead: `MoveTimeOut` to 30.0, `MoveYieldTime` to 1.5, `DefaultAttackRadius` to 275.0 and
  `GroupMoveTrailLength` to 0 and 1.
- Missing, `Mover:General` and each of its keys, and `SkillIncreaseCap`, `SkillMax`, `SkillMin` and `JumpSkillMod`, are
  Asserts that go on (the last four report the read's code); the `Skills` block's is a Fatal that goes on.
  `WeaponFireModifiers` missing isn't an error: it goes on without its copy below.
- The game's globals hold the exe's values until it runs (`mover.cpp`'s initial values), as the original's memory does.

What it does with what it reads:

- `LongRangeMovementEnabled`: each flag is 1 only for a 1 in the file.
- `OverlayWeightIndex[i]` is set to `9 * i` (75 entries) before `OverlayCellCosts` is read.
- `WeaponFireModifiers` words 7 to 22 are copied, four a row, into columns 1 to 4 of
  `RankVersusChassisCombatModifier` (4 rows of 5, `0x00790c64`).
- `FireArc`'s three are halved (`float(double * 0.5)`).
- `ClusterSizeSRM` and `ClusterSizeLRM` are set to 2 and 5 right after each is read, over what the file said (the shipped
  file says 1 and 5). **Quirk, kept.**
- `GroupMoveTrailLength` is read twice. **Quirk, kept.**
- The three `Warrior` tables are read through a 12-byte local and copied: 10 bytes each to `ProfessionalismOffsetTable` and
  `DecorumOffsetTable`, 4 to `AmmoConservationModifiers`; `AttitudeEffect` is 36 bytes. `SensorRangeModifier` (8 floats) and
  `SizeModifier` (6) are read to a local and copied.
- `AutomaticSuccess` is 1 only for a 1.

## Chunks, weapon summaries and MoverGroup's orders (MC1-189)

- The chunk lists (`wchunk` is the wire side): `grabWeaponFireChunks` copies the first n dwords, does not shift the list,
  subtracts n from the count and answers n; the critical and radio grabs answer the count. `addCriticalHitChunks` and the
  fire list's add Fatal at 0x80 and answer the new count. The radio lists have a stride of 7 (`+0x780 + 7*which`), so the
  second list starts inside the first's 8 bytes (kept).
- `getWeaponsReady`/`Locked`/`InRange` fill a list (or only count, with a null one) from the roster; `getWeaponsInRange`
  ignores its distance argument and measures to the last target. `getMaxFireRange` is `getFireRange(-2)` (0x68c150, the
  11 bytes checked against the exe). `sortWeapons` ranks by `calcAttackChance` (weapon id -1 gets -999).
- `Mover +0x1bc` is the challenger. `enemyRevealed` uses the opposite bit set from `isRevealed`.
- MoverGroup: `add`, `remove`, `disband`, `setPoint`, `addToGUI` are free functions behind `groupHooks` (defaulting to the
  real ones; test_teams logs them with stand-in movers). The interface calls they make (`InterfaceObject::setPoint`
  0x6d3180, `addMech` 0x6d0450) are `groupHooks.interfaceSetPoint`/`interfaceAddMech`, null by default.

## Tactical orders (MC1-203)

- `Mover::handleTacticalOrder` (0x686ca0, vtable +0x1e8, the order by value, then priority and pack): a packed order
  is packed once; in a network game that is not the server the order is packed and unpacked again (the copy is dropped).
  Code 2 delays the order by `field18c * DelayedOrderTime` when the mover has a place in the lance's delays; codes 2, 3,
  6 and 7 give the radio message 0x1f when the mover is disabled and cannot move (`canMove`, +0x338); codes 4 and 5 (a
  jump) answer message 0x1b when the mover cannot jump (only a mech, class 2, can: not onto its own team's target, not
  past `getJumpRange`, not onto an impassable cell) or cannot move; code 0x10 with attack kind 1 becomes a jump (code 5)
  at the target's place; the codes with no work (1, 8 to 15, 0x11 to 0x13, 0x15 to 0x19) pass; any other is the
  Assert and answer 1. Then the pilot is told the radio message, the order takes its id in a network game, and goes to
  `setPlayerTacOrder` (origin 0; queued by `addQueuedTacOrder` when packed, setting `fieldd7c`), `setGeneralTacOrder`
  (1) or `setAlarmTacOrder` (2).
- `MoverGroup::handleTacticalOrder` (0x667f40, `+0x34` of the group's table): the same code changes for 0x10 and 5; codes 2
  and 3 sort the awake members by distance from the goal (the sort list) and number them 0, 1, 2... in `field18c`
  (the group's point 0), codes 4 and 5 hand out jump goals (`goals`, or `calcJumpGoals`'s), -2 to a member with none
  (`x <= -99000`); then each awake member that is not -2 is given the order with its own delay, goal and id, the way
  `Mover::handleTacticalOrder` hands it to its pilot, and `field18c` is -1 again. `GroupMoveOffsets` (0x78fa00) and the
  start indices (0x78f9ec) are the followers' places for the sort (their `relativePositionToPoint` is computed and
  dropped, as the original does).
- `CalcJumpGoals` (0x667a60, and `MoverGroup::calcJumpGoals`, 0x667f10, for the group's count): the nine tiles about
  the goal as 81 cells (-1 free, -2 blocked, a bridge's sides, a mech's cell), then each mover takes the free cell
  nearest the goal on the 81-step spiral `CellSpiralIncrement` (0x78fa50); a mover with none gets -99999 in all three.
- `MechWarrior::addQueuedTacOrder` (0x6a25e0): the order's id, first way point and pack words go in the queue's next
  place; the first one in is carried out at once unless the player's order is under way.
- Tests: `tests/differential/test_tacorders.py` (`diff_tacorders`): `test_mover_paths.py`'s world with some movers on the
  mech lists; orders of every code, origin and pack, in a network game or not, given to a unit and to a lance (members
  in and out of range, jumping and not, goals given or worked out, bridges about the goal, a target of another class),
  the jump goals alone, and every MoverGroup order function (which `test_mover.py` leaves out: it has no path manager).
  Compared: the answers, the goals, the Assert and Fatal reports, then everything the world compares. Every block of the
  four functions runs in the original except those the test lists with a reason (a unit that cannot move needs a mech or
  vehicle; a full sort list; the two dead wraps of the mech-list walks).
- Guards (FIX (A), `tests/test_mover_bounds.cpp`, `tests/test_warrior_bounds.cpp`): no pilot, target or map; a null
  member; a group count over 12; no sort list or one smaller than the awake members; a goal off the nine tiles;
  an overlay past the bridge table; no places for goals; a queue that is missing, full or has a count past its places.

## What isn't ported yet

The pilot is ported (MC1-96, `docs/pilots.md`): a mover calls its pilot's `setTeam`, `setVehicle`, `pausePath`,
`onHomeTeam` and `getMovePath` and reads its fields directly. The pilot's own orders, alarms and last target (its
parts 2 and 3) are `warriorHooks` (`warrior.h`): unset, each does nothing and answers 0. The empty virtual stand-ins of `mover.h` (the functions the kinds override) are ported as written.

## Guards (FIX (A))

Each is listed in `docs/fixes.md` and tested in `tests/test_mover_bounds.cpp` under the address sanitizer:

- `destroy`: the stale trackers on every team (above); no team, no sensor manager or no contact manager (only in
  tests): nothing read through 0.
- `setPartId`: an id outside 0x200 to 0xfff writes nothing (the original wrote `0x007df6c0 + 4 * id`, another
  table's memory). `getMoverFromPartId`: ids 1 to 0x1ff answer none (the original read the 0x7fc bytes before the
  roster).
- `getAmmoType`, `getAmmoTypeTotal`, `getAmmoTypeStart` and `getWeaponShots` (`ammoWord`): an index outside the
  table reads on through `objectCache`'s memory, as the original (an unmatched ammo type, -1, reads the block's own
  8-byte header: `getWeaponShots` answers its second word); only a word outside that heap, or no table, answers 0.
  `calcAmmoTotals` counts no more than 100 types, and with no room for the table copies nothing (its count stays);
  `Elemental::init` then matches no ammo types (`tests/test_elementals_bounds.cpp`).
- No team (`setTeam`, `lineOfSight`), no pilot (`setPilot`, `isWithdrawing`), no home team (`disable`: an enemy), no
  interface name (`getVitalInfo`), no type (`setPosition`): nothing read through 0.
- `calcMovePath`'s door overload: no long-range map (only in tests): no path (0); an area outside its list is in
  sector 0, 0 (the original read through 0, or past the list).
- `getAdjacentCellPathLocked` and `bounceToAdjCell`: a movement cell or direction outside `adjCellTable`'s 9 by 8
  answers not locked (-1 for the bounce). No place on the map (`objPosition` 0): `updateHustleTime` and
  `bounceToAdjCell` do nothing.
- `setPathRangeLock`: no more than the ten records are written or read; the original wrote on over
  `overlayWeightClass` and the fields after (past the mover with a long enough range).
- No pilot: `updatePathLock`, `bounceToAdjCell`'s pause, `pathJump` and `calcMoveGoal` read its fields as 0.
- `updateDamageTakenRate`: no pilot, no alarm (the original raises it through 0). `updateWeaponFireChunks`: no
  network game, an index outside MPlayer's table or no object list names no target: the Assert, then a shot at none
  (the original read through 0, or past the table: its +0xc4 table); no `GameMap`, a cell's ground is at 0.
- `getFireRange(-2)`: no inventory, an index past it, or a component id past the list answers -1.
- `MoverGroup::getMovers` copies no more than the 12 it holds.
- `ScenarioMap::setCellPathLocked` and `getCellPathLocked` on a tile outside the map's memory write nothing and answer
  not locked. A column past the edge still runs on into the next row (kept).

- Chunk lists past the two, full lists, a radio count past 7, a group over 12, a null mover in a group, a status past the table's nine and bad event codes: `tests/test_mover_bounds.cpp` (MC1-189's five).

## Tests

- `tests/differential/test_mover.py` (`diff_mover`): 300 worlds on Achilles, each with three teams, four pilots, a
  commander and its groups, and one to eight movers made on both sides, then 60 random calls on them (every ported
  function, the vtable's), comparing every mover field, the hooks' log, the teams' lists and the heaps byte for byte
  after every tenth. Each mover is destroyed and its block freed at the end. What's masked: blocks the port keeps
  beside the heap (trackers, commanders, groups), each whole block (the heap hands out a larger block when the rest
  is too small to split, and its slack holds what each side left there), and the sort lists' entries.
- `tests/differential/test_mover_paths.py` (`diff_mover_paths`): 200 worlds on Achilles, built on `test_mover.py`'s,
  with a `MoveMap` at `PathFindMap` and the mission's long-range map (its `.gmm`) on both sides, and the
  object map. Each world's movers get paths, pilots and goals, then 60 random calls: the path locks (every radius,
  the Fatal), the range locks, the hustle time, bounces, fire ranges, both move goals, `calcMovePath` (types 0 to 2)
  and `calcEscapePath`, and the door overload (slot +0x280) on its own: a real area with doors, one of them, a
  start in the area's sector. It compares the answers, the goal cells and escape goals, the map's cells, `goalMap`, the
  pathfinder's globals and tables, `getPathCost`'s calls, and the heaps. Not every search finds a way (a mover with
  no speed, a goal it can't reach); about one path in eight and one escape in six do.
- `tests/differential/test_mover_gs.py` (`diff_mover_gs`, about 2 minutes): `loadMoverGameSystem` on the disc's `gamesys.fit` (read through the fast file as the game reads it), on a copy of it with each key line taken out, each block renamed and each key's numbers drawn anew (three times over) in turn, and on 300 copies with a few keys taken out and numbers drawn anew. Before the first load, and after each: every global it sets (all 69 listed in `probe_mover_gs.cpp`), the answer, and the Assert and Fatal reports.
- `tests/test_mover_gs_bounds.cpp`: a `gamesys.fit` of the test's (every value different), then keys and blocks missing, the defaults and where the read stops, and the flags, plain and under the address sanitizer.
- `tests/differential/test_mover_frame.py` (`diff_mover_frame`): the four per-frame functions on a stand-in mover
  (`probe_mframe.cpp`) with random lists, a real pilot with a radio that says nothing (its alarm record and the radio's
  timestamps are compared), a network roster and an object list holding some of the shots' parts. It compares the answer,
  every question and shot in order (a cell's point and the angle within a tolerance), the asserts, the dumps,
  `CurMoverWeaponFireChunk`, `TargetRolo`, the mover's tally, check time and counts, and the pilot. Not run: a bad
  target type (the two bits name only four), the guards above, a pilot's radio speaking.
- `tests/test_mover_bounds.cpp`: the guards above.
