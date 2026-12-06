# Appearances: how every unit looks, frame by frame

An object on the map (a mech, a vehicle, a building, an explosion, a gate) is drawn from its **appearance**: the
frame to show for what it is doing and which way it faces. Each kind of object shares one **appearance type**, read
once from the sprite file and kept while objects use it; the frames themselves are VFX shape tables
(`docs/sprites.md`) read from the shape files when first asked for, and let go again when memory runs short.

This is the original's `L:\mcx\Appear\Apprtype.cpp` and the `L:\mcx\sprite\` files (`Sprtmgr.cpp`, `Actor.cpp`,
`Gvactor.cpp`, `PUActor.cpp`, `Armactor.cpp`, `Bactor.cpp`, `Spritree.cpp`, `Elmtree.cpp`, `Sprite.cpp`), ported in
MC1-44: `src/Appear/` and `src/sprite/`.

## What MC1-44 ports, and what MC1-48 does

MC1-44 was split in two (the lead, 2026-12-02):

- **MC1-44, "Load how every unit looks, frame by frame"** (this): the sprite manager, every appearance type's
  loading, its frame choice (`getShape`, `getGesture`, `setGesture`) and its letting go; checked against the
  original for every appearance the game's objects name.
- **MC1-48, "See vehicles, infantry, buildings and effects on the map"** (below, "Drawing"), and **MC1-52** for the
  mechs: the appearances themselves (`VFXAppearance`,
  `GVAppearance`, `MechAppearance` and the rest: placing one, animating it turn by turn, drawing it, its shadow,
  its effects). If it is still too big when reached, it splits by kind: mechs apart from the rest.

The appearance classes here hold only the fields the types' functions reach: the frame each type clears when it lets
the frame go (`currentShape`, a mech's four parts).

## Drawing (MC1-48)

An appearance (`Appear\Appear.cpp`, `sprite\Actor.cpp` and the other kinds' files) is one object's look: it is made
by its object (`Explosion::init`, `Tree::init`, ...: `Appearance::operator new` from the list's heap, the base's
fields cleared, `init(0, 0)`, then `init` with the type), stepped by `update` in the objects' pass and drawn by
`render` in the camera's (`Camera::render` resets the element list, renders every object, then sorts the list and
draws it). The calls into the game world (the object's place on screen, its facing, class, damage, side) go through
the object's vtable: the real base classes (`src/Object/gameobj.*`, docs/objects.md), with the units still to come
stood in for by `src/Object/objstandin.h` ("The objects drawn", below).

The split, by kind (the lead, 2026-12-03; mechs are MC1-52):

| Kind | Port | Status |
|---|---|---|
| The base (`Appearance`: screen position, select box and brackets) | `src/Appear/appear.*` | ported, checked with VFX |
| VFX (effects, trees, lights, terrain objects) | `src/sprite/actor.*` | ported, `diff_appearance_render` |
| GV (vehicles, train cars, turrets, the camera drone) | `src/sprite/gvactor.*` | ported, `diff_gv_render` |
| PU, pop-up (gates, pop-up turrets) | `src/sprite/puactor.*` | ported, `diff_pu_render` |
| Arm (bullets, lasers, jets, debris) | `src/sprite/armactor.*` | ported, `diff_arm_render` |
| Building | `src/sprite/bactor.*` | ported, `diff_building_render` |
| Line (never made) | `src/Appear/lineappr.*` | ported, never called |
| Elemental (armored infantry) | `src/sprite/lactor.*` | ported, `diff_elemental_render` |
| Mech | `src/sprite/mactor.*` | ported, `diff_mech_render` |
| The camera list and `Camera::render` | `src/Camera/` | after them |

### VFX appearances

- `update` steps the frame by the time passed: the time kept as a float, the frames due (`time × frameRate`) from
  it before rounding, and a count of frames stepped. Looping, holding the last frame, a loop's start and end and
  the delta types' first frame are as the original's. Nothing in the exe sets a loop (`+0x58`/`+0x5c` keep
  `init`'s -1; `Fire::init` only calls `setTypeId(0, 0xff)`), so `update`'s loop code never runs in play. A loop
  with an end and a start of -1 would put the frame at -1, and the original's shape draw then reads the entry
  before the offset table (the file's "1.10") as an offset and faults; the tests give such a loop a start. A sub-state's frames are counted
  at its **state's** frame rate, not its own (`getShape` returns the sub-state's; `update` reads the state's).
- **" Frame Count wrong":** `update` stops the game (Fatal) when the frames already stepped are more than the frames
  due. The time is stored rounded to a float, but the frames due were worked out from the unrounded sum, so a step
  that rounded up to a whole frame can be followed by a frame of no time whose frames due are a hair less: the count
  then exceeds them and the original stops. `diff_appearance_render` reaches it (frames of no time after a rounding
  step) on both sides, in the same call. Whether the game ever runs a frame of no time is step 5's to see.
- `render` turns the frame by the object's facing (its angle from `UnitX`, by `acos`), places the frame, adds a
  delta element (types drawn over a base frame) or a VFX element, then the bars, the flashing box of a captured
  object, the select box (own side, neutral or destroyed) or brackets (the others), and with `drawTerrainGrid` the
  bounds' box.
- `recalcBounds` returns the frame's packed `VFX_shape_resolution` (not 0) when the bounds are off screen. Zoomed
  out, the objects of class 0x15 and 0x1b with a draw offset get full-size bounds: the scale goes back to 1 after
  their offset is applied.
- `drawBars` draws a health bar only for class 0x1b. The fill is worked out from the health over the damage that
  destroys it, unrounded (as it stays on the FPU's stack), times the bar's width; a fill under one pixel becomes one
  when the rounded ratio is over **0.001**. The original leaves the bar polygon's other vertex fields as stack bytes
  (the draw doesn't read them); the port clears them.
- `setDamageLvl` picks State1 (damaged), State3 (more) or State4 by the frames of States 1 and 3; `stateExists` is
  never called (preserved).

### GV appearances

Made by four kinds of object (`GroundVehicle` class 3, `CameraDrone` 0x1c, `TrainCar` 0x1d, `Turret` 0x1e); a
turret makes a PU appearance too. A body and, when the type has two parts, a turret.

- `render` takes the facings by the object's class: a vehicle's body at its facing plus 5 degrees and its turret
  at that plus the vehicle's turret angle (`Mover` +0x8ac); a turret's body and turret both at its own facing
  (+0xd8), drawn shifted by its draw offset; a train car's body at its facing plus 10 degrees; the camera drone's
  body at its facing in whole degrees, **with two swapped**: 45 drawn as -135 and -134 as 45 (any degree from 45
  to just under 46 becomes -135). The turret's facing is brought into 0 to 360; the body's is rounded down to one
  of the state's rotations. The turret is drawn `TurretOffset` meters from the body's hot spot along the body's
  facing (half as far up the screen); in State2 (destroyed) the turret isn't drawn.
- The facing's dot product sums its three terms in a different order per class (as the code has them); the
  results can differ in the last bit, and the port keeps each order.
- `update` steps only the body's frame; the turret's takes the body's, except on the step that wraps, where it
  keeps its last. A frame count past the state's frames wraps (`%`): a state of no frames would divide by zero, but
  `setTypeId` accepts only states with frames and every type's State0 has some (`diff_gv_render`).
- `update`'s captured-object flashing is gated by `+0x08`, which nothing sets: vehicles never flash.
- `recalcBounds` reads only the body's frame, and its corner and size **only ever grow** (each frame's kept when
  larger, never reset), so a vehicle's selection box is the union of every frame it has shown. It places the
  bounds with the camera given but scales them by the main camera's zoom.
- `drawBars`: the share drawn depends on the class: a mover's effectiveness (classes 2, 3, 4, 8); a refit vehicle's
  refit points over its full load times its effectiveness; a turret's health left; a train car's **damage taken**
  (the bar fills as it is hit); the camera drone's full or empty. Green at half or more, yellow above 0.2, red below.
  Another class would draw the stack's bytes (no GV object has one; the port draws 0, FIX (A)).
- The fade table (`+0x80`) is never set by the game: no vehicle is drawn recolored.

### PU appearances

The exe names the class `PUAppearance` (`sprite\puactor.cpp`) and never spells out "PU"; "pop-up" is our reading,
from what uses it. MechCommander has no power-ups ("power up" in this game is a mech starting again after a
shutdown, `orderPowerUp`). A pop-up appearance (0x78 bytes) is a gate's (class 0x1f) or a pop-up turret's (0x1e) look: one part, turned
in its state's steps. `GroundVehicle::init` can make one too, but no vehicle in `OBJECT2.PAK` names a PU
appearance (the 25 PU ids are gates and pop-up turrets). States: 0 shut, 1 opening, 2 open, 3 closing; destroyed,
`setDestroyed` gives 5 when shut and 4 otherwise.

- `render`: the facing is a turret's own (+0xd8) or, for class 3, the facing from `UnitX` plus the vehicle's turret
  angle; a gate keeps its last (0). A negative facing gets 360 added once, then it is rounded down to one of the
  state's rotations. Both kinds are drawn shifted by their draw offset. With `drawTerrainGrid` the select box is
  drawn from the bounds as they were last worked out (unlike GV's, `recalcBounds` isn't called first). Bars,
  brackets and the captured flash as GV's.
- `update` steps the frame and **holds the last one** (returning 0), where GV's wraps.
- `setCombatMode(combat)` moves the state on: opening becomes open and closing becomes shut at their last frame
  (the frame then -1); asked to open, shut starts opening; asked to close, open starts closing. **Closing starts
  from the open state's frame**, not 0 (the frame isn't reset). **Opened while closing**, the frame becomes
  `(1 - frame / (closing frames - 1)) × opening frames`, the frame taken as an unsigned 64-bit number: a frame of
  -1 (closing asked before its first update) gives a large negative frame, a frame of 0 gives one past the
  opening's last. `diff_pu_render` reaches both (8 negative, 1 past the end in its run). The original then draws
  from outside the frame table (the frame's offset read from before or after it); the port reads only inside it
  (`docs/sprites.md`, "Damaged shapes", FIX (A)), and the screens matched in the test. The next `update` brings a
  past-the-end frame back to the last; a negative one stays until the frames due catch up.
- `recalcBounds` measures the frame as it was when it is past the frame count (only `+0x40` is pulled back to the
  last), and, like GV's, its corner and size only grow. The edges are stored rounded to floats; the bottom is
  compared unrounded. Off screen is tested against the camera's width and height rounded down to 16-bit integers.
- `drawBars`: a turret's bar only while its +0xe4 is set; a gate's and a turret's share is their health left
  (damage over the type's damage level, unrounded); a mover's (a vehicle's) its effectiveness, drawn only while its
  +0x148 is from 0 to its +0x144. Colors 0x0b (half or more), 0xf2 (above 0.2) and 0xef, not GV's 0x101 to 0x103.
  Another class would draw the stack's bytes (none makes a PU; the port draws 0, FIX (A)).
- `stateExists` takes states 0 to 5; `setTypeId` sets a state that has frames.

### A pop-up's tint

`render` draws a pop-up appearance (a gate or pop-up turret) through fade table `(+0x60) + 2 × numBitmapHazeLevels` unless `+0x60` is negative. Nothing
writes `+0x60` (`init`, `Gate::init`, `Turret::init` and `GroundVehicle::init` leave it): it is what the
list's heap block held. `+0x64` is left too, until a gate's `render` puts its haze table there (`docs/gates.md`); the
draw never reads it.

- **A fresh block** holds -1 there: `UserHeap::init` fills the heap's body with `0xff` (`docs/heaps.md`), so a
  pop-up on a block nothing used before is drawn with **no** table, untinted. The list's heap is made new for
  each mission (`Scenario::init` calls `AppearanceTypeList::init`, which makes a new `UserHeap`; `Scenario::destroy`
  deletes it). The test confirms it: every pop-up block made before anything in the list's heap is let go holds
  -1 at +0x60.
- **A block used before** holds what its last occupant left there: a VFX appearance's state (0 to 4: a table, so a
  tinted pop-up), a
  GV appearance's `turretOffset` as a float's bits (far past the tables), a type's field, -1. The port's object lives
  beside its block and doesn't leave the original's bytes in it (`docs/heaps.md`, "Objects in a heap"), so the port
  reads `+0x60` from its own block (FIX (A)), and the test puts the original's word there before each render.
- **Past the tables** (the offset, a 32-bit sum as the original's, at or after `numFadeTables × 256`): the original
  reads past the fade tables and draws through whatever is there (or crashes). The port draws with no table
  (FIX (A), `PUAppearance::recolorTable`; `pu_recolor_table_stays_inside_the_fade_tables` checks it under the
  address sanitizer).
- **Can vs would:** gates and pop-up turrets are placed objects, made while the mission loads; nothing makes them
  later. So a pop-up is tinted only if it lands on a block let go earlier in that load and left holding 0 or more
  at +0x60. Whether the
  load lets any go (a type refused and deleted, an object made and removed) can't be measured until step 5 ports the
  mission load; the direct calls from `Scenario::init` don't reach `Gate::init`, `Turret::init` or any appearance's
  delete (they are virtual). Until then: on a fresh block the port matches the original (untinted), and the
  bug-fix switch isn't needed (the lead, 2026-12-03: a switch only if real missions give pop-ups a different tint
  from a fresh block's; with it, the fresh block's look, no table). **Open, for step 5:** measure the blocks
  pop-ups get in each mission's load.

### Arm appearances

An arm appearance (0x78 bytes; the exe's `ArmAppearance`, though no mech's arm uses one) is the look of a bullet
(class 0x12), a piece of debris (0x13), a jet (0x19) or a laser (0x1a): one part, turned to the object's facing. A
bullet and a laser set `+0x38` to themselves (the owner, whose type number names the draw list's element for the
crash report); debris and jets leave it none ("unknown").

- `render`: with the object selected (any value but 0), the bounds and a select box first. The facing's angle from
  `UnitX` (its dot product summed z, x, y), negative when the facing's y is; `getShape` takes it whole and sets
  the frame rate and the mirror flag (a symmetrical type draws a negative angle mirrored; nothing clears the flag
  after). The group's depth is the depth less the screen y. No bars, brackets or flashing.
- `update` steps the frame by the time passed and **holds the last** (0 returned), as the pop-ups' do. A type of
  no frames leaves the frame at -1.
- `recalcBounds` measures the frame every call (not once, as pop-ups do), the frame past the last measured as the
  last; like GV's and the pop-ups', the corner and size only grow.
- `getAppearanceType` and `drawBars` are the base's: asked its type, an arm appearance answers none, and it has no
  bar.
- The recolor table's index (`+0x64`) is init's -1 and nothing sets it: never tinted.
- `+0x58` (the frame rate) is left as the heap block's bytes by `init`; `update` and `getShape` set it, and nothing
  reads it.
- The element's type name is the owner's type number by `sprintf("%i")` into its last 8 bytes: a number of 8
  characters or more runs past the element (into the next one's room) in the original. No object type number is
  that long; the port keeps the first 8 (FIX (A)).

### Building appearances

A building's appearance (0x98 bytes; the exe's `VFXBuildingAppearance`, a `VFXAppearance` with five fields more) is
made only by `Building::init`, for a class-0x10 object; a tree building's is a plain VFX appearance. It draws two
frames of a `VFXBuildingAppearanceType`: the **damage frame** (`getShape(+0x84)`, the building as damaged so far) and
the **tile frame** (`getTileShape(+0x88)`, packets 0 to 9).

- `render`: the screen position only for a class-0x10 object (always, as only buildings make one). The tile frame in
  a group of its own at depth 20,000,000 (under everything), at the object's position; the damage frame at depth
  minus its screen y, after the building's draw offset (scaled). Zoomed out, each draws its frame 1 (the half-size
  picture), not a scaled frame 0. Then the bars (selected, or under attack), the selection (bounds first, then
  brackets for an enemy, a box otherwise), the terrain-grid box and a captured building's flashing box.
- `setDamageLvl(damage)`: the frame is the damage's low 4 bits, the type's last when past its frames (an unsigned
  compare: a type of no frames makes it 0xffffffff, whose packet wraps to 11). It doesn't set a state. Every
  building FIT that gives a NumFrames gives 16 (195 of the 202 types; 7 give none), so the low 4 bits never reach
  the clamp: in play it never acts.
  `Building::setDamage` passes the damage rounded and at most 15; `handleWeaponHit` calls it.
- `update` only starts a captured building's box flashing, and only when `+0x08` is set, which nothing in the
  exe is known to do. It returns 1, and the frame never steps.
- `recalcBounds` ignores the camera passed and uses `eye`. It measures the damage frame, then the tile frame when
  it has one (only when the damage frame was measured), the position from `getScreenPos(0)`. The stored bounds are
  the damage frame's; the test for being on screen uses the least corner and greatest size of the two.
- `destroy` lets the type's user go but doesn't take the type from the list; the deleting destructor then runs
  VFX's destroy, which does both (the user's second letting-go finds none).
- `+0x90` (the tile frame render last drew) isn't set by init: it is the block's bytes until `render` writes it,
  and nothing reads it before then. The render tests compare it from the first render on.
- `+0x94` is init's -1; only a mission script's `setanimation` sets it (with `+0x40` back to 0, MC1-66, docs/abl.md),
  and then render's numbered-frame draw (`bactor3`, clamping `+0x40`) runs.
- `calcCollideBounds` (the collision box from the draw offset, unscaled) is called only from `0x006520a0`.
- `setTypeId` is VFX's (slot 13) and would read a building type as a VFX one; nothing calls it on a building.

### A building's tile

`Building::render` sets `+0x88` every frame, before the appearance's update, from the building's own tile byte
(`+0xd4`), which the object block manager sets from the high four bits of the map's record (docs/buildings.md).
`setDamageLvl` makes a value of 10 or more 0, until the next frame sets it back; 10 or more draws no tile. The
appearance's constructor never sets it, so the one read before the first set (the first frame's `recalcBounds`, in
`isVisible`, before `render` sets it) is whatever the appearance's heap block held: a fresh block (the list's heap
is filled with 0xff) holds -1. As with a pop-up's tint (above), the port keeps `+0x88` in its heap block, where the
original's is, so the same bytes give the same bounds (`tile`, `setTile`, FIX (A)).

Only tile 0 is a real picture for every building. Of the 1,574 tables for tiles 1 to 9 in the 202 building packets,
880 are two-frame stand-ins (the first frame's box inverted: no pixels) whose zoomed-out frame lies past their own
bytes, and 11 hold only offset-0 entries. A stand-in's zoomed-out frame is drawn from whatever follows the table in
its heap block (the port reads the same slack, and nothing past the block, FIX (A)); the test once saw the original
write through the wild pointer those bytes gave, and fault. So a building whose reused block held a tile of 1 to 9
could draw garbage or crash the original when zoomed out; the game itself only ever sets tile 0. The test compares
those elements without drawing them.

### Line appearances

`LineAppearance` (a line between two points in the world, colored by its `LineAppearanceType`'s state) is dead code:
the exe has no vtable for it, no code makes one, and no pointer to any of its six functions exists anywhere in the
exe. They are ported, never called, at their addresses (`src/Appear/lineappr.cpp`):

- `init` sets the object, the class, `+0x08` 0, the type (`+0x38`) and the state (`+0x3c`) 0; nothing sets the
  ends (`+0x40`, `+0x4c`).
- `recalcBounds(camera)` (0 when none) puts both ends on the **eye's** screen: from the eye's position, scaled,
  then x = (dy + dx) * cos + half width and y = dx * sin + half height - dy * sin - dz (the map's 45 degrees). The
  bounds go from the end further left. The test for being on screen uses the camera passed.
- `render` takes no depth (the original's pops no argument, though its slot would be render(depth)) and draws only
  when `+0x08` is set, which only `init` writes (0): a line in a group at its start's screen y, in the state's
  start and end colors, through fade table (index + 2 * haze) when its index isn't negative. Past the fade tables,
  the port's draws with none (FIX (A), as a pop-up's).
- `update` returns 1; `destroy` takes the type from the list; `stateExists` is 1 for 0 to 2.

No differential test: with no vtable, the original can't be made to hold a `LineAppearance` as the game would, and
`render` never draws (its `+0x08` is always 0), so a test would compare a few field writes. The line types it reads
are tested with the other types (`diff_appearance`).

### Elemental appearances

An elemental's appearance (0xb8 bytes; the exe's `ElementalActor`, from `sprite\lactor.cpp`) is made only by
`Elemental::init`, for a type of class 8 (`ElementalTree`). It draws one frame: its gesture's (0 standing, 1 walking,
2 jumping, as the type's `Gestures<n>` give them) at the facing. `Scenario::createPartObject` sets the part's
gesture (`setGesture`, slot 0x20) as soon as the elemental is made.

- `update`: when the gesture asked for (`+0x5c`) isn't the one played, it becomes it, from frame 0, and the time in
  the gesture is rescaled by the old rate over the new (so many frames in, at the new speed); the jump flag set for
  gesture 2. **A change of gesture also writes the object's status 0 when the object isn't disabled** (kept). Then
  the rate (unsigned), the type's `setGesture`, and the frame stepped by the time passed times the rate and
  `setVelocityPercentage`'s scale, wrapping at the gesture's frames. When the jump wraps, it asks for standing
  (`setGestureGoal(0)`) and plays it at once, rescaled. The jump's frames hold while `+0x8c` is 0 (init's 1;
  nothing in the appearance clears it). It returns 1.
- `setGestureGoal(goal)`: refused (`0xeadd0005`) while a goal waits for the next update; the jump (`0xeadd0006`)
  before `setJumpParameters`; below 0 or past the gestures (`0xeadd0003`). **One past the last gesture is let
  through** (a signed `>` against the count), and `update` would then read that gesture's rate and frame count from
  past the type's table, dividing by whatever word is there. No caller is known to ask for it (Elementals ask for
  0, 1 and 2); the port reads none there (FIX (A)): rate 0, no frames to wrap through. `getNumFramesInGesture` and
  `getVelocityOfGesture` let the same one through (0 in the port).
- `setJumpParameters(distance)`: refused (`0xeadd0007`) while jumping; else the jump asked for (`+0x5c` 2, written
  directly, not through `setGestureGoal`), `+0x84` set, and the speed (`+0x64`) the distance over the jump's frames
  divided by its rate. `getVelocityMagnitude` answers that speed while jumping or about to, else the gesture's.
- `render`: the screen position, the facing (the same code as update's), the frame (`getGesture`), the bounds, the
  group at depth minus the screen y, a box (0xff) on the terrain grid. Only when the gesture has a frame: the frame,
  then for a selected elemental (1 or -1) the bounds and `drawBars` (empty), or (2) the bounds and brackets by side
  (0xfd none, 0xfe the side 0, 0xfc or 0xfb the side 1, as it is the home team's or not).
- `recalcBounds` measures the frame only the first time (`+0x0c`), scaled by the camera passed (Arm's uses the eye).
- `+0x5c` isn't set by `init`: until `setGesture` it is the heap block's word (a fresh block's -1). The port keeps it
  in its block (`goal`, `setGoal`, FIX (A), as the building's tile), so an elemental updated before its gesture is
  set behaves as the original's would, as far as the gesture is inside the table. `+0x68` and `+0x88` are never
  written or read.

### Mech appearances

A mech's appearance (0x1ac bytes; the exe's `MechActor`, from `sprite\Mactor.cpp`) is made only by
`BattleMech::init` (`0x00676d6e`): the constructor's `init(0, 0)`, the mech (`+0x38`), then `init` with its
`SpriteTree`, and `setGesture` with the gesture the mech starts in. It draws the mech in four parts (legs, torso
and the two arms, each its own frame from the type's packets) and its shadow, and walks the mech's look from one
**state** to another through the type's gestures. `src/sprite/mactor.*`.

- **States and gestures.** `setGestureGoal` takes a state, 0 to 8: parked, standing, walking, running, backing,
  limping, jumping, fallen forward, fallen back (MechCommander 2's names for the same nine). `transitionArray`
  (`0x0078d77c`, 812 bytes; a type's own table when its FIT has one) holds, for each state and goal, up to ten
  gestures to play in turn, ending in -1. `equivalentGestureArray` gives the state a starting gesture stands for.
  The gestures (28) as the transitions use them: 0 parked, 1 between parked and standing, 2 standing, 3 stand to
  walk, 4 walking, 6 walk to run, 7 running, 9 backing, 0xb limping, 0xe to 0x13 falling (from standing, walking or
  running), 0x14 the jump, 0x15 and 0x16 getting up, 0x17 and 0x18 lying fallen or destroyed, 0x1a the gun held up,
  0x1b raising or lowering it.
- `setGestureGoal(goal)`: refused while a goal waits for the next update (`0xeada0005`), for the state already
  reached (`0xeade0001`), during a transition (`0xeade0002`), the jump before `setJumpParameters` (`0xeada0006`)
  and outside 0 to 8 (`0xeade0003`). A fall back asked for while the mech faces away (the facing plus the torso's
  turn below 0 or 180 and over) is a fall forward for a type whose gesture is symmetrical. **Quirk (kept):** the
  check meant to refuse a goal the table has no way to compares the row's index with -1, not the table's entry,
  so it never refuses; `update` then drops the goal when the row's first gesture is -1.
- `update`: a stop (`checkStop`: the path ended, unless `+0x1a8`) stands the mech at once. A goal starts its
  transition: the first gesture at once for a fall (goal 7 or 8), else at the end of the gesture playing. Each new
  gesture starts at frame 0, or at its last when played backward (its rate negative, or its reverse result the next
  gesture), or at the frame the type's special block names (a walk from standing, a run from a walk at half the run,
  a fall from a walk or run). Reaching the goal tells the mech (`handleFall` for a fall: 1 forward, 0 back), and
  sets its status (0 standing unless it is shut down, 5 parked) when it isn't disabled. A destroyed mech (`+0x18c`)
  goes straight to lying (0x17 or 0x18) and stays on the last frame. Getting up turns the mech's frame half round
  for types with the special block's last reverse flag. The jump (0x14) works out its direction, its distance plus
  three tenths, the frames it is in the air (from the jump's height table: where it stops sinking and where it
  lands) and its speed over them, tells the pilot, and starts the jets (`createJumpFX`). Then the parts step: by the
  keys (`singleStepMode`, `NEXT_STEP`, `PREV_STEP`: one frame each; 1 in the exe's data, but `Scenario::init` sets
  it from `gamesys.fit`'s `SingleStep`, which the file hasn't, so 0 in play) or by the time passed at the part's
  rate. **Quirk (kept):** the time left over after steps is the time divided by the steps, less one step's period,
  not the time less the steps' periods. Frame 10 of a fall (0xe, 0xf) plays sound 0x1d when stepped by time (so
  never by the step keys, a debugging aid). The gun pose (`setCombatMode`) moves only the arms: raising steps
  through 0x1b and holds 0x1a, lowering steps back.
- `render`: the screen position (raised by the jump's height table in the air, `renderJump`), the facing from the
  frame, each part's frame (`getGesture`, at the facing plus the torso's and each arm's turn; an arm on the far side
  of a symmetrical type drawn as the other arm mirrored); an arm shot off (`+0x12c`, `+0x130`) and a destroyed
  mech's torso aren't drawn. The shadow (`shadow.pak`'s first frame at the facing in 32 steps, `calcRotation`) goes
  in a group at minus the screen y, under everything; the parts in a group at the depth minus the screen y, in the
  order `update` set (legs, an arm, the torso, the other arm: which arm goes behind by the sign of the arm's turn,
  and swapped while getting up, 0x15), named `mactor` with the mech's type number. Walking, running, backing or
  limping, a mirrored part on the same frame as its partner is put half a gesture on, so the two sides don't move in
  step; an unmirrored one is put on its partner's frame. Then, by `selected`, the bars (selected, or with attackers)
  or the brackets by side, and the flashing box. **Quirk (kept):** the last arm's frame is asked for twice, for the
  gesture and for the pose.
- The shadows are read once, by the first mech's `init`, into `systemHeap`: every packet of `shadow.pak` (from the
  sprites folder, else the CD's), at most 0x7f (" Too Many shadow Shapes " past that). `destroyShadows` frees them;
  **Quirk (kept):** with no shadows read the table itself is never freed.
- **The exe's pi.** The half turn and the 45-degree turn `renderJump` works out (and never uses, kept) take their
  angle from the exe's constants: pi as 3.1415926535820002 (`0x0077c2f0`), a hair short of the true one, and its
  quarter (`0x0077c2e0`). So a half turn leaves a sine of 7.8e-12, not 1.2e-16: the frame comes out a hair off
  straight, as the original's. The port uses the same bits.
- **What no play reaches.** Gestures 0xc and 0xd (handled in `update`) are in no transition and no `setGesture`
  call; state 6 (the jump) ends as standing, so it is never the state reached. `forceStop`, `drawTargetDamage` and
  `DrawBox` are never called (ported, preserved).
- `init` leaves `+0xa4` to `+0xb0` (the parts' mirroring), `+0xc4`, `+0xd8`, `+0xe4`, `+0x100` to `+0x108`,
  `+0x110`, `+0x124`, `+0x128`, `+0x16c`, `+0x170` and `+0x1a4` as the heap block's words. `update` reads four of
  them before anything writes them (the jump's lift-off and landing frames, a fall's start frame and its flag); the
  port keeps those four in the block, as the building's tile (FIX (A)).

### Frames let go mid-frame

When `render` asks for a frame and the shape heap is full even after `dumpLRU`, `dumpALL` lets go of every frame
and sets `gRestartRender`. The object queue stops rendering, and `Camera::render` clears the flag, resets the list
and renders every object once more; then it draws. If that second pass lets go of everything again, the list drawn
names frames whose blocks were let go, and the original draws whatever is in them now. The port reads only frames
still held (`docs/sprites.md`, "Damaged shapes", FIX (A)) and draws nothing for those. With the game's shape heap
(about 14 MB) this needs one frame's objects to want more frames than the heap holds; `diff_appearance_render` (a
4 MB heap) restarts but has not reached a second let-go.

### Reads past the original's data (kept out of the tests)

- A sub-state number past the type's own sub-states reads past the sub-states' block (`getShape`, `update`). The
  objects name only their type's sub-states as far as is known (step 5 will tell); the test sets only those.
- The palm and trees 193 to 196 in State3 at the facings whose table is empty (above, "Tables naming a frame let
  go"): the original reads the empty table's bounds and pictures from past it, and the frame keeps a stale owner
  word, `0xffffffff` in the test's run, so the original **crashes** (`Shape::destroy` calling through it) as soon as
  the manager lets that frame go, not only at the end of the mission. The test keeps those five types out of State3.

## The objects drawn

The appearances read their object through its vtable and fields. The base classes are the real ones
(`src/Object/gameobj.*`, MC1-56, docs/objects.md); the units above them aren't ported yet, so
`src/Object/objstandin.h` stands in for them: `ObjectStandIn`, a `BigGameObject` with the movers', mechs', vehicles'
and turrets' fields the appearances read at the original's offsets, and the answers of their virtual functions
(its type, `ObjectTypeStandIn`; its pilot, `MechWarriorStandIn`; its path, `MovePath`). Each later story replaces
its part with the real class.

## The debug start

`mcg --show-map m0101 --map-units` (`src/gui/debugstart.cpp`, docs/shell.md) puts fourteen appearances on the map,
as the objects would (step 5): `0x2000004` and `0x20000b4` (VFX: an explosion, a tree), `0x5000031` and `0x5000174`
(vehicles), `0x6000018` and `0x6000032` (Arm), `0x7000019` and `0x700001c` (buildings), `0x8000170` and `0x8000261`
(elementals), `0x90001d6` and `0x90001d4` (pop-ups), `0x1000001` and `0x1000014` (mechs, standing at first). Each has a `GameObject` stand-in that answers its screen
position with the camera's projection (`Appearance::getScreenPos`'s) and its facing as a frame. Each frame,
`Camera::render`'s objects hook updates and renders them (`render(0)`, as the objects call it). Every 90 frames
each turns 45 degrees and steps: a VFX appearance between States 0 and 1 (State3 left out: the trees' crash
above), a vehicle to its next state but 3, a building a step of damage (0, 3, 6 and 9 points: 9 shows `0x7000019`'s
offset-0 frame, below), a pop-up opens or closes, an elemental takes gesture goal 0, 1 or 2, a mech its next goal
(walk, run, stand, fall forward, get up, fall back, get up, park, stand; the gun raised through every other round).
The arms' owner is their own object. A walking or running mech is given a move path with steps left (`checkStop`
stands a mech with none, as the mover's would), and its half turn (getting up) sets its stand-in's facing.
`mcg_shows_units_of_each_kind_on_a_map` (`mcgsdltests`) checks that the units change the picture and animate, and
that each mech has a gesture every frame and its legs go through at least three frames (`debugMechPose`).

## The sprite manager

`SpriteManager` (0x40 bytes, `sprtmgr.h`, made by `init` at `0x006427e0`) holds:

- two heaps: the **shape heap** (the frames' bytes, `ShapeHeapSize`) and the **data heap** (the types' tables, the
  `Shape` objects, the shape files' tables, the users' lists), its size the data asked for plus 0x7d000;
- the shape files: `SHAPES.PAK` and `SHAPES90.PAK` (a packet for each appearance, itself a packet file of shape
  tables), opened per appearance when first asked for, the 90-pixel one first unless its packet is empty there;
- the mech files: legs, torsos, right and left arms, plain and 90-pixel (`LEGS.PAK` ... `LARMS90.PAK`), a packet for
  each of the 24 mech files;
- the **LRU list** of every `Shape` read, oldest first.

`getShapeData` and `getMechShapeData` read a frame into a new `Shape` at the list's end. When the shape heap is full
`dumpLRU` lets go of every frame with no owner or not used this turn or the last; if that isn't enough, `dumpALL`
lets go of all of them and asks for the screen to be drawn again (`gRestartRender`).

A `Shape` is 0x14 bytes in the original: the table, the 6-byte head when one comes first, the last turn used, the
next in the list, and the owning type.

## The types

`AppearanceTypeList` (`0x006ac2d0` ...) reads the sprite file (`SPRITES.PAK`: packet *n* is the FIT file of
appearance *n*) and keeps every type made, in its own heap (`AppearanceHeapSize`). An id is the class in its top byte
and the packet below. `getAppearance` returns the type already made, counting one more user, or makes it:

| Class | Type (size) | What | Frame call |
|---|---|---|---|
| 1 | `SpriteTree` (0x58) | mechs: legs, torso and arms, each a packet of the part's file, by gesture | `getGesture(part, gesture, rotation, frame, use90)` |
| 2 | `VFXAppearanceType` (0x40) | most other things, by state (explosions and other effects among them) | `getShape(state, subState, rotation)` |
| 4 | `LineAppearanceType` (0x34) | beams drawn as lines; no object in the game's data is one | none |
| 5 | `GVAppearanceType` (0x44) | ground vehicles: body and turret | `getShape(state, rotation, part)` |
| 6 | `ArmAppearanceType` (0x3c) | an arm or a turret on its own | `getShape(rotation)` |
| 7 | `VFXBuildingAppearanceType` (0x40) | buildings: a frame per damage step, and tiles | `getShape(frame)`, `getTileShape(tile)` |
| 8 | `ElementalTree` (0x40) | Elementals (armored infantry), by gesture | `getGesture(gesture, rotation, frame)` |
| 9 | `PUAppearanceType` (0x3c) | gates and pop-up turrets | `getShape(state, rotation, part)` |

Each class's `init` reads its FIT file (`loadIniFile`), then makes a table of a frame for each packet of its shape
packet, cleared; a type to keep reads its first frames now. A frame is read when first asked for and kept in the
table until the sprite manager lets it go, when the type's `removeShape` clears it from the table and from every
appearance showing it. A type let go (`removeAppearance`, its last user gone, unless kept) leaves its frames to the
manager, ownerless.

How each picks its frame (the details are next to the code):

- **The rotation** picks one of the state's NumRotations steps of the circle, rounded down. A symmetrical state draws
  a left-facing rotation as the right-facing one mirrored. The wraps differ by class: VFX adds 360 to a negative
  rotation; GV wraps by whole turns with unsigned math; Arm wraps by ±360 once, through doubles; PU adds 360
  through `_ftol`; mechs and Elementals keep the rotation as a float.
- **Scaled** types hold each frame twice, full size then half; the camera zoomed out picks the half.
- **Mechs** read the part's packet by gesture: legs from 0, torso from 0xcf, right arm from 0x3af, left arm from
  0x68f, in a table of 0x96f. Gestures 14 to 19 and 21 to 24 share buckets; the frame step is capped at 31.
  `preloadGestures` reads gestures 2, 4 and 7 ahead, once: each part's frames while the shape heap is more than
  half free, else only touched on disk.
- **Line types** read their states into a heap of their own.

`SpriteGesture` (`sprite.h`) is a gesture's table checked against its shape count. Nothing in the exe calls it; it is
ported for preservation.

## Line types

`LineAppearanceType` has its own `init` (`0x006acb50`), but its vtable (`0x00780308`) holds
`AppearanceType::init` in that slot. So `getAppearance` on a line type reads nothing: the type is made with no
states. No object in the game's data names one, so the game never meets this. The port keeps the vtable's behavior
and keeps the line type's own `init` as `initLine`, never called; the test calls it on both sides.

## Orphaned frames (FIX (A))

A frame can outlive the type it names:

- a type let go while one of its frames is missing from its table (the table entry was overwritten by a later read
  of the same packet, as `preloadGestures` can do);
- a frame whose table has no frames: `Shape::init` returns before it sets the owner, so the original's field keeps
  whatever was in that block of the data heap before, often an earlier frame's owner.

The original's owner field still holds the old block's address, and the manager's `dumpLRU` keeps such a frame
(its owner isn't 0). When it is let go, the original calls `removeShape` through that address: a type there now
(the block reused) searches its table and its users for a frame they never held, and finds nothing. The port can't
call through a dead object, so the `Shape` keeps the old address as a number (`orphanOwner`), which `dumpLRU` and
the comparisons read as the original's field, and skips the call. A type's `destroy` writing the field 0 clears both.

## Frames held by their block (FIX (A))

`ElementalTree::removeShape` (a kept quirk) returns once it clears a frame from its table, so the Elementals showing
that frame keep naming it after it is let go. The original's field then holds the old block's address in the data
heap, and reads whatever `Shape` is made in that block later. The port's `ElementalActor` holds that block
address too (`currentShapeBlock`), and finds the live `Shape` in it (`SpriteManager::shapeAt`), so it never reads a
freed object and names the same frame the original would.

## Tables naming a frame let go (FIX (A); FIX (bug), the switch)

A type's table can keep naming a frame after the manager lets it go. A frame read from a shape table of no shapes
keeps its block's old owner field (`Shape::init` returns before setting it, above), so when the frame is let go,
`Shape::destroy` tells that old owner, which never held it, and the type whose table holds the frame isn't told.
Its entry keeps the freed block's address:

- asked for that frame again, the original's `getShape` takes whatever is in that block now as the frame (and
  writes its turn into it);
- when the type is let go, its `destroy` writes the owner field's 0 into that block's +0x10, whatever lives there
  now. In `diff_appearance_all` that is the next block's header, and the data heap's next free reports "Heap
  check failed" (`0xbadd0005`, through `ErrorHandler`, Fatal in the game).

Traced in the test: tree `0x20000c1` reads table 27 of its shape packet (State3, empty) into a block an arm type's
frame had held; the frame is let go when the shape heap fills, and the tree's destroy at the end damages the heap.

The game's data has such frames: the palm (appearance 7) and four trees (193 to 196) have empty tables 27 and 28,
reached by their State3 at two of its four facings. So the original **crashes at the end of a mission when** a
tree was shown in State3 at one of those facings, that frame were let go (the shape heap full, the frame unused
for two turns) while the tree's type stayed loaded, and the freed block then held a heap header at +0x10.

**Trees do reach State3 (MC1-48's check):** `Tree::handleWeaponHit` (`0x0069d770`) puts a standing tree (its
appearance's state 0) into State3 (`setTypeId(3, 0xff)`) at its first hit, and a burning one (state 2) into State5.
So any shot that hits the palm or trees 193 to 196 while they face one of the two facings shows the empty table:
the end-of-mission heap damage above can happen in real play (the switch's `dropFromTables` keeps it from the
port's heap). In
the original, the frame's owner word is then whatever its data-heap block held: on a block never used before, the
heap's fill `0xffffffff`, and the first time the manager lets that frame go (the shape heap full, the frame unused
for two turns) `Shape::destroy` calls through it and the game **crashes**, mid-mission. On a reused block it names
the type that held the block before, which is told to forget a frame it never had. The port never calls through the
stale word (FIX (A), "Orphaned frames" above), so it doesn't crash. (`TreeBuilding::handleWeaponHit` uses States 1
and 4.)

The port:

- **FIX (A):** a table of frames reads each entry through its block (`HeapTable<Shape>`'s `operator[]`,
  `SpriteManager::shapeAt`): the `Shape` living in that block now, as the original's pointer reads it, or none
  when no `Shape` lives there (the original then reads a freed or reused block as a frame; the port reads the frame
  again). So the port never reads a freed `Shape`.
- **Kept:** a type's destroy writes its 0 through the entry as the original does (`SpriteManager::clearOwnerAt`):
  into the live `Shape` there, else into the data heap's bytes at the block's +0x10, memory the rebuild owns. A
  heap header there damages the port's heap as it does the original's, and the same report follows.
- **FIX (bug), behind the switch:** a frame let go is cleared from every type's table as well
  (`SpriteManager::dropFromTables`). Nothing else changes: the same frames are read, in the same order, into the
  same blocks. With the switch on, the only difference is that no table names a freed frame.

`appearance_frame_let_go_leaves_no_table_naming_it` (`mcgtests`, also run under the address sanitizer) builds the
case and checks both settings.

## Memory

The types, the appearances (MC1-48), the `Shape` objects and the users' nodes are made in the original's heaps at the
original's sizes, the port's objects beside them (`docs/heaps.md`, "Objects in a heap"); the tables of frames are
32-bit heap addresses (`heaptable.h`). A `Shape` let go writes the original's 0x14 bytes into its block first, so the
data heap's later blocks that keep old bytes match the original's.

## Quirks kept

- `VFXAppearanceType::destroy` frees only the first node of its users' list; the rest stay taken.
- `VFXBuildingAppearanceType::destroy` leaves its animation states' block taken.
- `ElementalTree::removeShape` returns once it clears the frame from its table: the appearances showing it keep it.
  Only a frame not in the table is looked for on the appearances.
- `SpriteTree::init` makes its table even when its FIT file failed.
- `preloadGestures` counts the legs' frames from the packet times the count the previous gesture's left arm used,
  and the torso's count keeps the previous gesture's arms' symmetry once any was set (`spritree.cpp`).
- `dumpLRU` and `dumpALL` leave `lruTail` naming the last frame let go when the list empties.
- A shape file that doesn't open stays in the table and is used as it is the next time.
- With the shape heap full even after `dumpALL`, the new `Shape`'s block stays taken.

## Shapes whose offset is 0

Settled here for `docs/sprites.md` (MC1-30's question), with `tools/analysis/appearance_frames.py`. Of the 1,158 shape
tables holding offset-0 entries (61 appearances' shape packets), 36 (state, table) pairs reach one: the state's
NumFrames is more than the table's real entries, and the element clamps the frame only to the table's count less
one. Each time it is the table's last entry, or its only one.

- **VFX types (exact):** shape packets 476 and 477 (States 1, 3, 4, table 2) and 596 (Sub2State0, table 6). Their
  last entries' boxes are 7,320 and 284 pixels wide and one row high (476's and 596's wider than the screen).
- **Vehicles and a building (MC1-48's check: all drawn but packet 49's State5):**
  - Packet 25 (a building): its State has 10 frames and the 10th of each table is the offset-0 entry (a box 190 to
    390 pixels wide, one row). `Building::setDamage` (`0x00652dd0`) hands the damage points, capped at 15, to
    `setDamageLvl`, which keeps the last frame for 9 or more: such a building shows it from its ninth point of damage
    on.
  - Packets 378, 384, 389 and 392 (vehicles): State2 is a vehicle's wreck. `GroundVehicle::update` sets it when the
    vehicle's death countdown ends (`setTypeId(2)`). Its tables 5 to 7 (three of the facings) hold one entry, at
    offset 0, whose box is millions of pixels: a wreck left facing one of those draws it.
  - Packet 49 (a vehicle): State2's table 4 has 11 frames and 10 real entries, so the wreck's last frame, at that
    facing, is the offset-0 entry (551 by 1). Its State5 is never set: `GroundVehicle::update` uses States 0 to 3.

The port draws these as the original does inside the window and nothing outside it (`diff_sprites_all`), and
`diff_gv_render` and `diff_building_render` draw each of these types, at random states, damage and facings, pixel
for pixel against the original (not each of these frames by name).

## The source comments (`src/Appear`)

### `appear.h`

- From AppearanceTypeList's heap while it runs, else nullptr. FIX (A): a block of the original's size there, the object beside it (heapObjectNew); each class names its size.
- An appearance: one object's look on the map, using its type's frames (the original's L:\mcx\Appear\Appear.cpp and appear\appear.h). The base class: where the object is on screen, its bounds there, and the select boxes and brackets drawn around it. Each kind's own (VFX, vehicle, pop-up, arm, building, line, Elemental) is in src/sprite/ and src/Appear/lineappr.*; a mech's is MC1-52's. docs/appearance.md.
- +0x00 the vtable
- init's 0x70000000 (getAppearanceClass doesn't read it: it answers 0)
- init's 0
- 1 once recalcBounds read a frame's size
- the object it draws (a stand-in until the movers and buildings come)
- where render last put the object on screen
- a captured object's select box: seconds left to flash it
- its box flashing
- done flashing (not again)
- the bounds on screen (recalcBounds)
- Each class's runs its destroy first.
- In the vtable's order (0x0077cb18).
- Where the object is on the camera's screen (where render last put it, with no camera). Called by the object
- queue and the interface (step 5).
- The box drawSelectBox and drawSelectBrackets go around, and drawBars' top: the type's Bounds (halved when zoomed out) from where the object is, or the bounds on screen when the type has none.
- The draw offset of the object an appearance draws, for the classes that have one (BigGameObject's +0x8c, +0x90, read only for the classes 0x15, 0x16, 0x17 and 0x1b): true and the offset; false for the others. A tree's, a terrain object's and a tree building's are their own fields (their classes are ported), the others' a stand-in's.
- A building's (class 0x10) draw offset, as VFXBuildingAppearance reads it: true and the offset; false for another class. A Building's own fields, a stand-in's otherwise (a test's).
- A pop-up's (a turret, class 0x1e, or a gate, 0x1f) draw offset, as PUAppearance reads it: true and the offset; false for another class. A Gate's own fields, a stand-in's otherwise (a turret's until its class).
- The health bars' full length: the object's type's +0x30 (its DmgLevel). A Building's, TreeBuilding's and Gate's from their types, a stand-in's from its stand-in type.

### `apprtype.h`

- The appearances using a type, a list in the sprite manager's data heap (8 bytes a node in the original: the next one and the appearance). FIX (A): the node lives beside a block of 8 bytes there, which holds the next node's and the appearance's blocks (docs/heaps.md, "Objects in a heap").
- From AppearanceTypeList's heap while it runs, else nullptr. FIX (A): a block of the original's size there, the object beside it (heapObjectNew); each class's operator new names its size.
- The original's deleting destructors: the class's destroy, then AppearanceType::destroy, each called directly. FIX (A): then the frames still naming it forget it (SpriteManager::forgetOwner).
- Appearance types: how one kind of thing looks, loaded once from the sprite file and shared by every object of that kind (the original's L:\mcx\Appear\Apprtype.cpp and appear\apprtype.h). docs/appearance.md.
- +0x00 the vtable
- getAppearance's count of those that asked for it
- its id: the class in the top byte, the sprite file's packet below
- the list's
- init's third argument: kept when the last user lets it go
- the FIT's Bounds block (in pixels from its hot spot)
- In the vtable's order (0x007803c8): init, destroy, the deleting destructor, removeShape, addUsers, removeUsers.
- The port's: the type's table of frames (nullptr for a type without one), for SpriteManager::dropFromTables.
- The port's: the 32-bit address of an object in the list's heap (an appearance's or a type's block), 0 for none.
- the sprite file: a FIT file a packet, one for each appearance

### `apprtype.cpp`

- FIX (A): a type that doesn't fit in the heap is nullptr; the original writes its id at address 8 and crashes.
- The original's L:\mcx\Appear\Apprtype.cpp. docs/appearance.md, "Appearance types".
- namespace
- The Bounds block of the appearance's FIT file, if it has one (all four corners, or the first missing one's error).
- A user node's 8 bytes in the data heap: the next node's block and the appearance's.
- namespace
- An appearance onto the end of the users' list (8 bytes of the data heap).
- The users' list let go.
- The heap (heapSize bytes, the FIT's SpriteHeapSize) and the sprite file "<name>.pak", from the data files' place
- or the CD's.
- getAppearance's new type of class `kind` (its operator new and constructor), nullptr for none (the heap full, or no such class: 3 and past 9).
- namespace
- The type with id `appearanceNum`, one more user counted; else made from its packet of the sprite file (its class
- from the id's top byte), its init and Bounds read, and put at the list's end with one user. nullptr for class 0,
- a packet the file lacks, an unknown class, or a type that didn't load (left taken in the heap, as the original).
- One user less; at none, a type not kept is unlinked and deleted. -0x5225fffd when it isn't in the list.
- The sprite file closed and deleted, every type's destroy (not deleted: the heap goes with them), then the heap.
- the port's side only: its block goes with the heap

### `lineappr.cpp`

- FIX (A): a table past the fade tables draws with none; the original reads past them there.
- The original's L:\mcx\Appear\lineappr.cpp: LineAppearanceType. LineAppearance is MC1-48's. docs/appearance.md.
- Never called; preserved: the class's vtable holds AppearanceType::init in its place (0x00780308). Only the FIT
- file (the third argument isn't looked at).
- Main Info's Name (8 characters) and HeapSize, a heap of that size for the states, then States: NumStates must
- be 3 (else -0x4152fff5), and each State<n>'s State, StartColor, EndColor, FadeTable, SingleColor.
- Its heap, states and all.
- --------------------------------------------------------------------------------------------------------------- LineAppearance: never called; preserved (nothing in the exe makes one).
- the objects drawn are stand-ins until their classes come
- A point in the world on the eye's screen, as the line's recalcBounds turns it: from the eye's position, scaled, then x from their sum by the cosine and y from their difference by the sine (the map's 45 degrees, where the two are equal), less the height.
- namespace
- Both ends on the eye's screen; the bounds from the end further left (or the end when level or not a number). 1 when on the camera's screen.
- Only when +0x08 is set: the line from its start's screen y as the depth, in the state's colors and fade table.

### `appear.cpp`

- The original's L:\mcx\Appear\Appear.cpp and the inline functions of appear\appear.h. docs/appearance.md.
- The view's scale: 0.5 zoomed out (CameraScale 1), else 1.
- namespace
- the objects drawn are stand-ins until their classes come
- The appearance holds whatever object it was given as a stand-in; its own class tells which it is.
- namespace
- Eight lines: each corner's two sides, 5 pixels (2.5 zoomed out) out from the box.
- Seven lines: the top and the bottom across, 5 pixels (2.5 zoomed out) out from the box, with a short tick down from each end, and one more along the top left (inside the top line).

### `lineappr.h`

- Line appearances: a beam drawn as a line, its colors for each of three states (the original's L:\mcx\Appear\lineappr.cpp). docs/appearance.md, "Line appearances".
- A state's colors (0x14 bytes, in the type's own heap): the FIT's State<n>.
- 3 of them (0x3c bytes), in its heap
- its own, Main Info's HeapSize bytes
- Not in the vtable: its first slot is AppearanceType::init, so getAppearance's init of a line type reads nothing (docs/appearance.md, "Line types"). Never called; preserved.
- A line appearance: a line between two points in the world, colored by its type's state. Nothing in the exe makes one (it has no vtable, and no code names its functions): each function is never called; preserved. Its size is the fields' extent (no constructor gives one).
- 0 to 2: which of the type's colors
- the line's ends in the world (nothing sets them)
- on screen (recalcBounds)
- The original's takes no depth (and pops none); the port's slot's depth is unread.

### Global description (`apprtype.h`)

- the types' and the appearances' heap

## Tests

`tests/differential/appearance.py`, against the original in Unicorn:

- **`diff_appearance`** (about 40 seconds): the first three appearances of each class. **`diff_appearance_all`**:
  every appearance id the game's objects name.
- Each type loaded on both sides, its fields compared; every frame choice (state, part, gesture, rotation in steps,
  each frame's edges, the camera absent, full size and zoomed out) compared by the frame returned, its rate and
  flip; types kept, asked for twice, preloaded, and let go along the way, with appearances added to and removed
  from their users; the manager's fields and its whole LRU list after each type.
- Every heap byte for byte (the data heap, the shape heap, the list's heap, `systemHeap`), masking only the blocks
  that hold the original's pointers.
- Every heap damage report (`ErrorHandler`) the same on both sides, in the same call: the full run's teardown
  damages the data heap on both (above). Both stop at the report, as the game does (`Fatal`): the original's
  stub ends the emulation, the port's handler jumps back out of the probe's call. The run ends there (`made.pak` is
  the quick test's).
- The chosen frames drawn on both sides, pixel for pixel (the quick test).
- A sprite file of the test's own (`made.pak`): line types, types that are refused, an empty FIT file.

`tests/differential/test_appearance_render.py` (MC1-48), against the original in Unicorn:

- **`diff_appearance_render`** (about 7 minutes): every seventh VFX appearance id, three appearances each, 12
  frames; **`diff_appearance_render_all`**: every VFX id, with the game's shape heap.
- **`diff_gv_render`** (about 3 minutes): every GV appearance id (68), three appearances each for objects of the
  four classes, 12 frames, the same comparisons; the vehicles' own fields (turret angle, refit flag and load, a
  turret's facing, a train car's bar length, the drone's state) changed every frame.
- **`diff_pu_render`** (about 1.5 minutes): every PU appearance id (25), three appearances each for a gate, a
  pop-up turret and a vehicle, 16 frames; states set, opened, closed and destroyed as the objects do (reopening
  mid-close counted: frames inside, negative, past the end). Every pop-up block made before anything is let go
  holds -1 at +0x60 (a fresh block). The tint's word (+0x60) as the original's block holds it, put in the port's
  block; a quarter of renders put one of each kind of value first in both: 0, a table's, -1 or another negative, the first past the tables and further. A palette's fade tables made the same on both sides
  (4 haze levels, 12 tables); each element's table compared by its offset in them; an element past them isn't drawn
  (the original reads past the tables), the rest are, pixel for pixel. The objects' answers moved off +0x144 and
  +0x148 (to +0x158 and +0x15c), which a mover's bar reads as fields.
- **`diff_arm_render`** (about 2 minutes): every arm appearance id (45), three appearances each for a bullet, debris,
  a jet and a laser, half with an owner; 16 frames. The owner's type number sometimes 8 characters or longer (the
  test's elements have 4 bytes of room after them, so the original's run-on lands there). The element's type name
  compared too.
- **`diff_building_render`**: every building appearance id, three appearances each, damaged (any damage
  `Building::setDamage` passes) and drawn over 16 frames, the tile as the original's block holds it and sometimes
  one put in both (one the type has, one past them, none), `+0x08` sometimes set (the flashing box).
- **`diff_elemental_render`**: every elemental appearance id, three appearances each, the part's gesture set at once
  (as `Scenario::createPartObject` does), then over 16 frames goals asked for (one of each refusal, and one past
  the last, set back at once), gestures set, speeds changed, jumps set (and landed), the jump's frames held, and
  the answers (`getVelocityMagnitude`, `getNumFramesInGesture`, `getVelocityOfGesture` compared as the float on the
  FPU, `getGesture`). The object's status compared after each update.
- **`diff_mech_render`** (about 5 minutes): every mech appearance id (25), two appearances each, made as
  `BattleMech::init` makes them (the mech set between the two `init`s, the fields `init` leaves copied from the
  original's block, a starting gesture), then 60 frames of goals (each state, refusals, the jump after its
  parameters, a fall back from running half the time it can), gestures, the gun raised and lowered, move paths,
  stops, hits, the answers, and the fields the mech sets (an arm shot off, destroyed, the recolor table, the stop
  flags), stepped by time or by the step keys. After each update the object's frame (half turns), its turns, status,
  its pilot's byte, the falls, jump effects and sounds it was told of are compared. The shadow file read on both
  sides; the shadow element and every part drawn pixel for pixel, at random facings. It reaches every gesture a
  transition reaches (all but 0xc and 0xd), and every state but 6.
- `pu_recolor_table_stays_inside_the_fade_tables` (`tests/test_pu_tint.cpp`, under the address sanitizer): every
  index's table, the wrapping sum included.
- An element no appearance names (a pop-up's: no `strcpy`) has its name compared as unwritten: both sides hold
  the element region's old bytes there.
- The object stood in for on both sides (a vtable of small routines reading scripted answers in the original's
  memory; a `GameObject` in the port's), its answers changed every frame: screen position, facing (with dots just
  past ±1), class and draw offset, selected, status, side, captured, attackers, damage. The camera moved, zoomed in
  and out; `frameLength` (0 included), the home team and `drawTerrainGrid` set.
- Every call's result and the appearance's 0x84 bytes; the draw list (groups and every element, the original's
  sorted as `ElementGroup::sort` sorts at each new group); the elements drawn in order on a screen of noise, pixel
  for pixel (on a mismatch, each element alone, to name the first that differs); the manager and its LRU list each
  frame; every heap byte for byte every few frames and after each id's appearances are deleted.
- Fatal: the original's stood in for (the game ends there), and the port's must report the same text in the same
  call; that appearance is then called no more. The port's report is kept out of `systemHeap`, as the stand-in
  makes none.

