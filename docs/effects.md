# Effects

The explosions, their lights, the falling pieces, the smoke trails and the craters and footprints left on the
ground: the original's `Explode.cpp`, `Light.cpp`, `Debris.cpp`, `Smoke.cpp`, `Smokmgr.cpp` (`L:\mcx\Object\`) and
`crater.cpp` (`L:\mcx\Engine\`), ported in MC1-76 to `src/Object/explode.cpp`, `light.cpp`, `debris.cpp`,
`smoke.cpp`, `smokmgr.cpp` and `src/Engine/crater.cpp`. They are made as any object is, by `createObject` from their
type's packet in `object2.pak` (`docs/objects.md`), and drawn through the draw list (`docs/drawlist.md`).

## The objects

| Class | Size | vtable | Class id | Heap | Its appearance |
|---|--:|---|--:|---|---|
| `Explosion` | 0x9c | `0x0077dbec` | 5 | `objectCache` | a `VFXAppearance` (+0x84) |
| `Light` | 0x90 | `0x0077eacc` | 0x20 | `objectCache` | a `VFXAppearance` (+0x84) |
| `Debris` | 0xd0 | `0x0077d1f8` | 0x13 | `objectCache` | an `ArmAppearance` (+0x88) |
| `Smoke` | 0xb4 | `0x0077f6c4` | 0x11 | the smoke manager's objects' heap | none: its puffs are drawn as shapes |

Each type's `createInstance` runs the object's inline constructor, then `init(type)`, then gives it its id. When
`init` fails the answer is none, but the object's block stays in its heap holding what was written so far (the port's
object, kept beside the block, is let go). A debris piece makes its appearance before it checks its type's class, so
one whose check fails leaves its appearance in the appearances' heap too.

Every effect is drawn only from its second update on (`justCreated`), and only when its `onScreen` saw it on camera 1
this turn (`windowsVisible`). While the game is paused, `render` runs `onScreen` itself.

### Explosions

`update` plays the type's sound at the first update. The blast (`field24`) is on for the one update that passes half
a second, and `handleStaticCollision` then checks everything on the nine terrain blocks around the explosion against
it (`docs/collision.md`). `ExplosionType::handleCollision` hits what the blast touches with the type's damage, in
chunks of `DamageChunkSize`: a mover a chunk at a time at a hit location of its own, a turret or gate a chunk at a
time at location 0 (measured from its edge, nothing past the radius), anything else all at once; not on a
multiplayer client. A turret's damage is asked again (the original kept the distance in its slot); a gate's is the first answer. `update` answers its appearance's update, 0 when the animation ends.

`CreateExplosion` (`0x00660430`) makes one of a type (none for -1) at a place, adds it to the tail of `objectList`'s
first list, and sets its radius and damage only when the radius isn't 0. An explosion type may name a light, made
with it (+0x98) and kept on it at each update.

### Lights

A light is raised by its type's `AltitudeOffset` and animated at each update; a one-shot light is done (+0x8c) when
its animation ends, and then neither updates nor draws. Its update answers 1, always. Drawn at depth -500, under the explosion's -150.

### Debris

A falling piece (a mech's arm blown off). The first update scales the speed it was given by `ArmFallVelMag` plus 0 to
`ArmFallVelRange`-1. It then flies across the ground at that speed (its height never changes) until its animation
ends, and from then slows by `ArmFallDecelRate` along its course each update until it stops. `randomAngle` turns an
angle by `ArmFallYaw`, then by 0 to `ArmFallYawRange`-1 either way; `setPaintScheme` gives its appearance the mech's
colors. Its update answers 1, always, and it is drawn at depth 0 from its second update on.

### Smoke

A smoke trail owns `MaxSmokeSpheres` puffs (0x38 bytes each) from the smoke manager. Until its `Duration` is up it
starts a new puff every 1/`SmokePerSecond` seconds, round the ring, at its owner's hot spot (or the position last set)
give or take `RandomPos`, at its owner's speed slowed by `SlowDownPercent` give or take `RandomVel`, rising at
`ZVelocity`. A puff that comes down to the ground (on a type without rotation) lands: it drifts sideways at random
up to half its rising speed and rises slowly. The sideways speeds are drawn from the rising speed, not `RandomVel`, as the original. A puff off the screen is gone. `render` ages each puff by the frame's
length and steps its shape's frames at `FrameRate`; one past its last frame (its rotation's last, for a rotating
type) is gone. `update` answers 0 once its time is up and no puff is left. A rotating puff's frame faces along its velocity: the angle from the screen's up (`UnitY` turned 45 degrees about Z, reversed) to the velocity, in 32 steps. A shape that isn't VFX `1.10` stops the game (Fatal) and is used anyway. Without a smoke manager no shape is kept. `startSmoking` (0x00693bd0) makes the timing start
again at the next update and deactivates every puff; no file in src calls it yet.

## The smoke manager

`SmokeManager` (0x24 bytes, `smokeManager` at `0x007e3fcc`) reads the mission's `Smoke Manager` block:
`NumSmokeTypes`, `MaxSmokesPerType` and `SmokeSphereHeapSize` (read and never used). It makes two heaps:

- the puffs' heap: 0x40 bytes for each of the scenario's puffs (`totalSmokeSpheres`, `0x00809428`) and the room the
  smoke shapes take (`totalSmokeShapeSize`, `0x0080942c`); the smoke types' shapes go here too;
- the objects' heap: 0x24 bytes a type, 0x50, and 0xbc for each of (`NumSmokeTypes` + 1) x `MaxSmokesPerType`
  objects.

Then it loads seven smoke types and keeps them. Its first error is returned, and the heaps made so far stay. `getSpheres` gives puffs while fewer are asked for than are left, and
takes the count off even when the heap is full (so a full heap loses puffs for good).

## Craters

`CraterManager` (0x2c bytes, `craterManager` at `0x007f09b4`) keeps a ring of craters and footprints (0x14 bytes
each, 0x1c of room) and the crater file's shapes. `init` reads the whole file (`data\sprites\<name>.pak`, then the
CD's) into a heap of its own of each packet's size plus 100 bytes; the mission's `CraterShapeSize` is never used. The
first half of the file's shapes are the full-size ones, the second half (from `halfShapes`) the zoomed-out ones.

`addCrater` takes the ring's next record when the spot is on the map, its terrain type is below 0x2b, its overlay
isn't 0x3e, a corner of its tile has been seen by the home side and its tile's picture isn't water (0xd64, 0xd65).
`render` draws each crater whose spot falls inside the view, in a group under everything else.

### The shapes' table runs past its heap

The shapes' table is the heap's first block, at its top end, with room for 11 entries. `init` writes an entry for
every packet. `crater.pak` has 5, but `feet.pak` has 22: the last 11 entries go on past the table, over the heap's
end marker (entries 12 to 14), and past the heap's end (entries 15 to 21) into the rest of its last page. The original
heap comes from `VirtualAlloc`, which commits whole pages, so those bytes exist, nothing else uses them, and `render`
reads the zoomed-out footprints' shapes back from there. The port's heap is exactly its size, so it keeps the rest of
the page beside it (`CraterManager::slack`) and splits each entry between the two; an entry past the page end, where
the original would fault, is dropped and reads as 0 (FIX (A), `tableByte`).

A crater type from `halfShapes` on, zoomed out, draws an entry past the file's: the original's element reads through
the null (or stray) shape and faults. The port draws nothing (FIX (A), `shapeAt`); the differential test keeps to
the types below `halfShapes`.

## The crater's fields and the functions' comments (`src/Engine/crater.*`, MC1-141)

Struct fields (the offset and what the header says the field holds):

### CraterData (`crater.h`)

| Field | Offset | Meaning |
|---|---|---|
| `type` | +0x00 | its shape in the crater file (and that +halfShapes zoomed out) |
| `frame` | +0x10 | its frame (a footprint's facing) |

### CraterManager (`crater.h`)

| Field | Offset | Meaning |
|---|---|---|
| `craterHeap` | +0x00 | the craters (0x1c bytes each kept, 0x14 used) |
| `shapeHeap` | +0x04 | the crater file's shapes, and their table |
| `shapeHeapSize` | +0x0c | each packet's size and 100 |
| `numCraters` | +0x14 | the ring's size (the mission's NumCraters) |
| `nextCrater` | +0x18 | the record the next crater takes |
| `craters` | +0x1c | the ring, in craterHeap |
| `numShapes` | +0x20 | the crater file's packets |
| `halfShapes` | +0x24 | where the zoomed-out shapes start |

Functions not named above:

- `CraterManager::init` (0x006b4000): count craters' room (0x1c bytes each, filled with 0xff: every type -1), and the crater file (data\sprites\, then the CD's) read whole into a heap of its own: each packet's size and 100. shapeSize (the mission's CraterShapeSize) is never used. The shapes' table, the heap's first block (at its top), has room for 11 but takes every packet: the game's feet.pak has 22, so the last 11 go on past it, over the heap's end marker and past the heap's end into the rest of its page (docs/effects.md, "Craters").
- `CraterManager::destroy` (0x006b4280): The file, both heaps; the shapes' table and counts are left as they were.
- `CraterManager::getCrater` (0x006b42f0): Shape index, read from the crater file when it isn't in the heap yet (never called: init reads them all, and closes the file).
- `CraterManager::addCrater` (0x006b4360): A crater of type at position (frame its frame), taking the ring's next record, when its tile is on the map, its terrain type below 0x2b, its overlay not 0x3e, a corner of its tile seen by the home side, and its tile's picture neither 0xd64 nor 0xd65 (water's). Always 0.
- `CraterManager::render` (0x006b4580): Each crater whose spot falls inside globalPane (on the view's camera, eye), drawn at full size in a group under everything else.

## Tests

- `diff_effects` (`tests/differential/test_effects.py`): the original's smoke manager and objects in Unicorn beside
  the port's on the Achilles map. Every effect packet made twice, then 3,000 random rounds: `CreateExplosion`,
  `createObject`, deletes, render passes (the draw lists compared), and each object's functions with random fields
  and puffs; the object's bytes, the answer and the random seed compared after each, the heaps every 500 rounds. Then
  both crater files: `init`, `getCrater`, 300 steps of marks and craters, renders and the managers compared, the
  rest of the shape heap's page too.
- `effects_*` (`tests/test_effects_bounds.cpp`, plain and under the address sanitizer): the crater table past the
  heap and its page, an empty crater file, a stray table entry and a manager with no world, a smoke manager with no
  puffs' heap, a smoke with no manager and a debris piece with no appearance.
- The shots' test (`diff_shots`, `docs/shots.md`) runs on this world, its hit and miss effects, smoke trails and
  lights compared with this test's code.
