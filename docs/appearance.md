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
the object's vtable; until step 5 ports the objects, `src/Object/gameobj.h` stands in for them.

The split, by kind (the lead, 2026-12-03; mechs are MC1-52):

| Kind | Port | Status |
|---|---|---|
| The base (`Appearance`: screen position, select box and brackets) | `src/Appear/appear.*` | ported, checked with VFX |
| VFX (effects, trees, lights, terrain objects) | `src/sprite/actor.*` | ported, `diff_appearance_render` |
| GV (vehicles, train cars, turrets, the camera drone) | `src/sprite/gvactor.*` | ported, `diff_gv_render` |
| PU, pop-up (gates, pop-up turrets) | `src/sprite/puactor.*` | ported, `diff_pu_render` |
| Arm, Building, Line, Elemental | `src/sprite/`, `src/Appear/lineappr.*` | next |
| The camera list and `Camera::render` | `src/Camera/` | after them |

### VFX appearances

- `update` steps the frame by the time passed: the time kept as a float, the frames due (`time × frameRate`) from
  it before rounding, and a count of frames stepped. Looping, holding the last frame, a loop's start and end
  (`Fire::init` sets one) and the delta types' first frame are as the original's. A sub-state's frames are counted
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
writes `+0x60` (`init`, `Gate::init`, `Turret::init` and `GroundVehicle::init` leave it, and `+0x64`): it is what the
list's heap block held.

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
heap, and reads whatever `Shape` is made in that block later. The port's `ElementalAppearance` holds that block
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
reached by their State3 at two of its four facings. So the original **would crash at the end of a mission if** a
tree were shown in State3 at one of those facings, that frame were let go (the shape heap full, the frame unused
for two turns) while the tree's type stayed loaded, and the freed block then held a heap header at +0x10. Whether
the game ever puts a tree in State3 is for MC1-48 (the appearances' animation) to check.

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
- **Vehicles and a building (candidates):** packets 49, 378, 384, 389, 392 (vehicles) and 25 (a building). Their
  packets are picked differently (by part, by damage step), so MC1-48, which ports their animation, confirms which
  are drawn. In 378 to 392, State2's tables 5 to 7 hold one entry, at offset 0, whose box is millions of pixels.

The port draws these as the original does inside the window and nothing outside it (`diff_sprites_all`). MC1-48 draws
the units on the map against the original, and checks these frames there.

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

