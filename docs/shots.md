# Shots

The shots weapons fire: bullets and missiles, laser beams (and PPC bolts) and projectile lasers. The original's
`Bullet.cpp`, `Laser.cpp` and `Prjlase.cpp` (`L:\mcx\Object\`), ported in MC1-77 to `src/Object/bullet.cpp`,
`laser.cpp` and `prjlase.cpp`. They are made as any object is, by `createObject` from their type's packet in
`object2.pak` (`docs/objects.md`; kinds 8, 6 and 0x11), connected to what fired them, and kept on `weaponList` until
their update answers 0. Their hit and miss effects are the effects of `docs/effects.md`.

## The objects

| Class | Size | vtable | Class id | Heap | Its appearance |
|---|--:|---|--:|---|---|
| `Bullet` | 0x124 | `0x0077cfa0` | 0x12 | `objectCache` | an `ArmAppearance` (+0xa0), when its type has one |
| `Laser` | 0xd4 | `0x0077e8fc` | 0xe | `objectCache` | none: drawn as quads |
| `ProjectileLaser` | 0x130 | `0x0077f4f0` | 0x1a | `objectCache` | an `ArmAppearance` (+0xa0), when its type has one |

Each type's `createInstance` runs the object's inline constructor, then `init(type)`, then gives it its id. The
constructors leave some fields as the heap block held them: a bullet's shots and flight, a laser's shot's attacker and
entry angle, a projectile laser's shot and points. A projectile laser's constructor resets its frame to the world's and sets its axes again. A bullet or projectile laser makes its type's smoke trail and light
with it, and lets them go with it. A shot's hit, miss and smoke types are read and kept with it, even when its type has no block of its own (`BulletData`, `ProjectileLaserData`).

`connect` gives a shot its owner, the owner's hot spot it starts from and the spot it flies at (`targetPosition`,
made on first use); the weapon then sets its target, if it has one, and its shot (`_WeaponShotInfo`: the attacker,
damage, hit location and entry angle). A shot's damage passes through the difficulty setting when it is set: on
the player's side, or fired by a mech, vehicle, elemental or turret.

Every shot is drawn in front of its owner (depth -150), or behind it (150) when the owner is a mech facing more than
90 degrees from the map's x axis. The angle is the C runtime's `acos` for a bullet and `frame_of_ref::my_acos` for a projectile laser, the same function after the same clamp.

## Bullets

The first update plays the type's sound and starts the bullet at its owner's hot spot. Each update it flies its
type's `Velocity` (per second) towards its target's hot spot (a turret's: hot spot -1), or the target position. It has
arrived once it is no nearer across the ground than the update before (its height is not counted). Then it hits its
target with each of its shots (up to 5), through `handleWeaponHit` (0 in single-player, 1 on a multiplayer server, none on a client), makes its hit effect at the target (`targetHotSpot`) or its miss effect
where it landed, and answers 0. A miss on the ground makes a crater (type 6) and sets off a mine on the cell it lands
in (`MineExplosion`, `MineSplashDamage` and `MineSplashRange`), marking the cell's mine fields as gone off.

Its position stays its owner's hot spot; where it is in flight is a field of its own (+0x110), which the smoke trail
and the light follow. A smoking bullet answers 1 while its smoke runs, and arrives with its smoke stopped. It is drawn when on camera 1 and, with an appearance, inside its bounds, seen this turn.

## Lasers

A beam runs through its type's stages, each for its `StageDuration`: the home side's owner (alignment 1) the `FLaser`
stages, anyone else's the `ELaser` ones. After the last it hits its target and answers 0. A laser's init answer is dropped: a laser always inits. Past the last stage a beam's time is -1 and its colors 0. Its shot is dealt once: 0 in single-player, 1 on a multiplayer server, none on a client (the laser is marked dealt all the same). A beam is drawn from its
owner's hot spot to its target's (or the target position), from its second update while its owner lives: a quad of
`PixelWidth` across, and a second, half as wide, over it when the stage's hot color isn't its cool one. The angle, in radians, is multiplied as if it were in degrees before its cosine and sine. Both quads
take the cool color.

Over the first stage the end grows out from the owner, by the `ELaser0` stage's time (whatever the owner's side) less
the time left, times the distance. The hit or miss effect is made once, at the first render after the first stage,
with a crater (type 7) for a miss. The original orders the ends by x and tests them against the view, but does not use the answers.

A laser type with a `LaserEffectShape` is a PPC: its update steps the shape's frames every `LengthPPC` seconds, hits
at frame `HitPPC` and answers 0 at `NumPPCFrames`. Its frame is drawn into the laser buffer (`laserEffectBuffer`,
0x10000 bytes from `systemHeap`, made at the first PPC drawn, with its pane and window of `LPPC`..`RPPC` by
`TPPC`..`BPPC`), which is then mapped onto a quad as a texture. The buffer is not cleared, so each frame is drawn over the last ones, and the texture is the window's x_max wide (one less than its rows), so the picture is read sheared. A picture that reaches past the buffer is drawn and read past it in the original; nothing is drawn here. No object file on the disc has a PPC type, so this is
reached only by a mod. Its pane and window are the original's 20-byte blocks, their pointers the heap's addresses.

## Projectile lasers

A bolt flying at its type's `Velocity` from `ProjectileLength` ahead of its owner's hot spot, drawn as two quads: its head, a side of its bulge
(`BulgeWidth` across, `BulgeLength` back), its tail (`ProjectileLength` back) and the bulge's middle. It arrives as a
bullet does, or, with a smoke trail, once its tail is within a step and `CloseDistance` of the target (its smoke
stopped). It hits with its one shot; its miss makes a crater of type 7 and sets off a mine. Without an appearance it is not seen.

The head takes the type's `f0Color` when its owner is on a side (alignment not -1), else `e0Color`; the other corners
always take the `e` colors. The original tests for no owner where it meant an owner, and its projection rounds each step as the original does. The head steps on toward the target by a step each update and
keeps its least distance across the ground.

## Quirks kept

- A beam's angle across the screen is in radians, but is multiplied as if it were turned to degrees before its sine
  and cosine are taken, so a beam's width turns the wrong amount.
- The beam's end grows by the `ELaser0` stage's time for every owner, also those on the home side, whose stages are
  the `FLaser` ones.
- The laser buffer is never cleared: each PPC frame is drawn over the ones before. The texture is read as the window's
  `x_max` wide, one less than its rows, so the picture is sheared.
- A projectile laser's smoke flight (+0xf8) is moved with the smoke each update and never read.

## Bounds (FIX (A))

Where the original reads or writes through address 0 or past its memory, the port stops (`docs/fixes.md`):

- A world with no mission: no sound system, crater manager, map, object list, camera, element list or terrain.
- A shot with no owner or no target position (never connected) flies at 0, 0, 0.
- A bullet told to hit with more than 5 shots hits with its 5; the original read on past them.
- A smoke type that makes no `Smoke` (none on the disc) gets none of `Smoke`'s calls.
- A spot off the map sets off no mine; the original read past the map's cells.
- The laser buffer with no `systemHeap`, or a heap too full for it or its pane and window: nothing is drawn. A PPC
  window larger than the buffer (over about 255 x 255 pixels) isn't drawn; the original drew and read past it.
- A PPC's shape is registered with the port's drawing code when it is read, as every shape table is
  (`docs/sprites.md`), and forgotten with its type or the types' heap.
- An arm appearance whose owner has no type is drawn as one with no owner (its crash-report type "unknown").

## Tests

- `diff_shots` (`tests/differential/test_shots.py`): the original's shots in Unicorn beside the port's, on
  `diff_effects`'s world. Every shot packet made twice, then 3,000 random rounds: `createObject`, `connect`, updates
  with random fields (stages, timers, shots, flights), render passes (the draw lists compared), deletes; each object's
  bytes, its smoke and light, the answer and the random seed compared after each; the craters, the mined cells and
  the laser buffer's blocks every 50 rounds, the heaps every 500.
- `shots_*` (`tests/test_shots_bounds.cpp`, plain and under the address sanitizer): each bound above, and a PPC read
  from its files and drawn into a buffer that fits.
