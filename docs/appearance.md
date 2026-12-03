# Appearances: how every unit looks, frame by frame

An object on the map (a mech, a vehicle, a building, an explosion, a power-up) is drawn from its **appearance**: the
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
- **MC1-48, "See units on the map walk, turn and fire"**: the appearances themselves (`VFXAppearance`,
  `GVAppearance`, `MechAppearance` and the rest: placing one, animating it turn by turn, drawing it, its shadow,
  its effects). If it is still too big when reached, it splits by kind: mechs apart from the rest.

The appearance classes here hold only the fields the types' functions reach: the frame each type clears when it lets
the frame go (`currentShape`, a mech's four parts).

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
| 9 | `PUAppearanceType` (0x3c) | power-ups and salvage | `getShape(state, rotation, part)` |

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
