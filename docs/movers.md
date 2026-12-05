# Movers

`Mover` is the base of every unit that moves: mechs (`BattleMech`), vehicles (`GroundVehicle`) and elementals
(`Elemental`). The original's `Mover.cpp` and the inline functions of `mover.h` (`L:\mcx\Object\`). Its core is ported
in MC1-87 to `src/Object/mover.cpp` and `mover.h`: the class laid out, `init` and `destroy`, its part id, place,
team, group and pilot, its status changes, its facing, and its lines of fire and sensors. Moving, the path locks and
the weapons are later stories' (MC1-88 on).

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
| +0x17c to +0x184 | set by `shutDown`, `startUp` and `disable` for the frame |
| +0x188, +0x194 | its group and its commander's id |
| +0x1c4 to +0x1cc | its appearance, control and dynamics |
| +0x1d4 to +0x1dc | a network game's player name (0x100 bytes from `objectTypeCache`), its local and roster ids |
| +0x1e0 to +0x790 | its network messages: status, move, weapon fire, critical hits, radio |
| +0x79c | whether `setPosition` tells its type when it's off the map |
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

## What isn't ported yet

The pilots, weapons, the three kinds' own functions and the network messages are hooks (`moverWorldHooks`): power up,
team, tactical order, vehicle, alarm, and a pilot's fields at their original offsets. Unset, each does nothing and
answers 0. The empty virtual stand-ins of `mover.h` (the functions the kinds override) are ported as written.

## Guards (FIX (A))

Each is listed in `docs/fixes.md` and tested in `tests/test_mover_bounds.cpp` under the address sanitizer:

- `destroy`: the stale trackers on every team (above); no team, no sensor manager or no contact manager (only in
  tests): nothing read through 0.
- `setPartId`: an id outside 0x200 to 0xfff writes nothing (the original wrote `0x007df6c0 + 4 * id`, another
  table's memory). `getMoverFromPartId`: ids 1 to 0x1ff answer none (the original read the 0x7fc bytes before the
  roster).
- `getAmmoType`, `getAmmoTypeTotal`, `getAmmoTypeStart`: an index outside the table answers 0.
- No team (`setTeam`, `lineOfSight`), no pilot (`setPilot`, `isWithdrawing`), no home team (`disable`: an enemy), no
  interface name (`getVitalInfo`), no type (`setPosition`): nothing read through 0.

## Tests

- `tests/differential/test_mover.py` (`diff_mover`): 300 worlds on Achilles, each with three teams, four pilots, a
  commander and its groups, and one to eight movers made on both sides, then 60 random calls on them (every ported
  function, the vtable's), comparing every mover field, the hooks' log, the teams' lists and the heaps byte for byte
  after every tenth. Each mover is destroyed and its block freed at the end. What's masked: blocks the port keeps
  beside the heap (trackers, commanders, groups), each whole block (the heap hands out a larger block when the rest
  is too small to split, and its slack holds what each side left there), and the sort lists' entries.
- `tests/test_mover_bounds.cpp`: the guards above.
