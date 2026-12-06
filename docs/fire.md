# Trees, terrain objects and fire

The things that stand on the map's vertices and burn: trees, terrain objects (fences, poles, rocks, the small
pieces a map's block lists place) and the fires that burn on them. The original's `TerrObj.cpp`, `Tree.cpp` and
`Fire.cpp` (`L:\mcx\Object\`), ported in MC1-78 to `src/Object/terrobj.cpp`, `tree.cpp` and `fire.cpp`. Each is an
object made as any is by `createObject` from its type's packet in `object2.pak` (`docs/objects.md`: kind 0 a tree,
0xb a terrain object, 5 a fire). What they reach that isn't ported yet is a hook (`fireHooks`, `src/Object/fire.h`):
the network game's chunks. The buildings (MC1-90) and walls (MC1-79, `docs/bridges.md`) are called directly.

## The objects

| Class | Size | Heap | What |
|---|--:|---|---|
| `TerrainObject` | 0xd0 | `objectCache` | class 0x16, vtable `0x0077fa70`: first update to run (+0x84), a `VFXAppearance` (+0x88), its pixel offset (+0x8c), vertex and block (+0x94, +0x98), two words written and never read, four left as the block held them (+0xa4..+0xb0), its vertex on the whole map (+0xb4 column, +0xb8 row), the vertex's world place (+0xbc, never read) and ground height (+0xc4), burning (+0xc8), its fire (+0xcc) |
| `Tree` | 0x100 | `objectCache` | class 0x15, vtable `0x0077fe18`: `TerrainObject`'s first 0xd0 bytes (not a derived class: its own copy of the fields), then falling (+0xd0), fallen (+0xd4), hit (+0xd8), its frame (+0xdc) |
| `Fire` | 0xb4 | `objectCache` | class 6, vtable `0x0077ddc0`: its flames as five parallel arrays in `systemHeap` (appearances +0x84, states +0x90, time left +0x94, offsets +0xa4, delays +0xa8), the appearances' class (+0x88), first update to run (+0x8c), extent radius (+0x98), done (+0x9c), owner (+0xa0), light (+0xac), the turn last seen (+0xb0) |
| `TerrainObjectType` | 0x58 | the types' heap | `[TerrainObjectData]`: DmgLevel, BasePixelOffsetX/Y, CollisionOffsetX/Y, SetImpassable, XImpasse, YImpasse, ExtentRadius (-1 when not given), ExplosionRadius, ExplosionDamage |
| `TreeType` | 0x44 | the types' heap | `[TreeData]`: DmgLevel, ExplosionRadius, ExplosionDamage, NormalShadow and DestroyedShadow (shape files from the sprites' folder, read into the types' heap) |
| `FireType` | 0x6c | the types' heap | `[FireData]`: DmgLevel, SoundEffectId, LightObjectId (-1 none), startLoopFrame, numLoops, endLoopFrame, maxExtentRadius, TimeToMaxExtent, TotalFireShapes (1), and each flame's FireOffsetX/Y, FireDelay, FireRandomOffsetX/Y, FireRandomDelay (six `systemHeap` arrays) |

`createInstance` builds each with its constructor inline: the bases' `init()`, the class's own fields (a tree's
frame the unit axes, `fieldA0` 500000; a tree's pixel offset and the words at +0xa4..+0xc4 left as `objectCache`'s
block held them), then `init(type)`: the appearance (a `VFXAppearance`; an appearance type of another class fails
with 0xdcdc0009, none with 0xdcdc0007), the class. A terrain object collides (`field24`) when its type has an
extent radius; one whose type has no DmgLevel is born destroyed (status 2). A tree collides only from its first
update. When init fails the object's block stays in `objectCache`, as for every object.

## Placing

A map block's object list gives each its place with `setTerrainPosition(offset, place)`: the pixel offset (a terrain
object's type's BasePixelOffset instead, where given), the vertex (`place.x`) and block (`place.y`), each through
`ftol`. The first `update` then works out where that is (`placeOnVertex`, `mapVertex` in `terrobj.cpp`):

- the vertex's corner in world units, from the block's row and column and the vertex's in it (half a block more on
  a map with an odd number of blocks a side);
- moved by the pixel offset (a terrain object's type's CollisionOffset instead, where given), measured along the
  map's two 60-degree screen axes: the offset's angle from the screen's down (90 degrees for none), its length, and
  the law of sines on the 60-degree triangle;
- the ground's height there (`Terrain::getTerrainElevation`);
- the vertex's column and row on the whole map, its world place, and its height from the map's cell (`word0`'s
  elevation bits plus the map's base, as an unsigned number: a negative sum is over 4 billion levels).

A vertex off the map fails two Asserts (" terrobj MapTile Out of Bounds " or " tree MapTile Out of Bounds ", then
" Map Tile out of bounds "), which return, and the original then reads past the map's cells.

The extent radius goes on the **type**: a tree's first update measures its appearance's bounds on the eye
(`recalcBounds`) and sets its type's radius to their half-diagonal in meters, so every tree of a type has the radius
of the last one placed. A terrain object does it only when its type has none (negative), with twice the
half-diagonal. A radius past the collision grid's square (`CollisionSystem::gridRadius`) is Fatal (" Object extent
radius TOO large ", its whole meters as the code).

## Seen and drawn

`isVisible(camera)` projects the vertex (`Camera::vertexProject`: where the terrain last drew it) into `screenPos`
and asks the appearance's `recalcBounds`; a tree is also on screen when its normal shadow's box, from `screenPos`
(halved when zoomed out), overlaps the view. Seen, `windowsVisible` is the turn.

`render` (not before the first update) plays the appearance on and, when seen this turn, hazes it by how many of the
four vertices from its own to the next row and column the home side sees (`Terrain::terrainVisibleBits`, the Clans'
when the home team's id is -1): none or all four, no haze; else the eye's HazeLevel plus HazeInc for each. It draws
when any corner is seen: a terrain object at depth 0 and its fire after it; a tree at its screen row once down (0
standing), with its shadow element (standing: the normal shadow in a group at minus its row, under everything;
down: the destroyed one in a group at its row). With `drawExtents` on, an ellipse of the type's extent radius round
the place (a terrain object's turned by the camera's projection, a tree's round), halved zoomed out.

A tree's `isRevealed` is the same four corners; a terrain object's is `BigGameObject`'s.

## Hits, falls and burning

- **A terrain object hit** (`handleWeaponHit`) takes the shot's damage, up to its type's DmgLevel, kept whole; then
  burns for 10 seconds (when its type has an explosion object), or 2 more when already burning. Anything that runs
  into it below class 8 but artillery (a mech, vehicle, elemental, explosion or fire:
  `TerrainObjectType::handleCollision`) hits it for 10; not on a network game's client.
- **A tree hit** counts 1 damage whatever the shot, is marked hit and destroyed (status 2), and turns to its burning
  look (standing: state 3; fallen: state 5). Not yet burning, its fire is made from its type's explosion object (40
  tons, where it stands) and updated at once; burning, its fire gets 2 seconds more. `lightOnFire(time)` is a shot of
  25 (taken only on a single-player game or the server), then the fire gets `time` more. Each flame's time left grows by it, unless that takes it to `maxFireBurnTime` or past.
- **A tree knocked over** (`TreeType::handleCollision`, by a class below 6: a mech, vehicle, elemental or explosion)
  turns its frame to fall away from what hit it and plays its fall (state 1; once hit, the burnt fall, state 4), with
  sound 0xe when the fall has more than one frame. When the fall ends (`render`), it lies down: fallen, state 2 (5
  burnt).
- **A terrain object set burning** (`lightOnFire`) makes its fire as the tree's, without updating it.

## Fires

`Fire::init` makes each of its type's TotalFireShapes flames: a `VFXAppearance` set to state 0, an offset of its
FireOffset moved a random amount (FireRandomOffset; a random number, then a roll of 50 for its side), a delay of
FireDelay plus a random FireRandomDelay, in tenths of a second, its state the type's numLoops and `maxFireBurnTime`
(5 seconds) to burn. A fire takes a slot in `Fire::maxFiresList` (the mission's MaxFiresBurning of them, made by the first fire; the port's MaxFiresBurning may change after that): the index steps first, so the first fire takes slot 1, and a fire already in the slot is put out at once
(`finishFireNow`). A fire made past the block takes no slot. Then the type's light object, when it has one.

`update`, each frame:

- the first: a contact (level 3), and onto objectList's first list unless on a list already;
- each flame waits out its delay, then burns its time down; while time is left its state is set to 999 (so it loops
  on), and once out, a flame past its loops whose appearance isn't in its last state ends the fire: the fire's extent
  grows to the type's maxExtentRadius and it collides;
- done, and every flame out (or nobody sees the fire), the fire goes: a forest it burned takes its type's
  ForestDmgLevel, its owner lets it go (`killFireObject`), its slot is cleared, and it answers 0.

`render`, when its owner (or the fire) is revealed or in a network game: each flame with a state is placed
(`isVisible`: camera 1's view of the flame's place, by the terrain's projection), played on (its burning loop
counted down by its state, then its dying state 2, out when that ends) and drawn at depth -150 when seen; then its
light. Not revealed but a sensor contact (type 2) and on screen: the mission's sensor blip by its tonnage (over 50
tons the first, over 35 the third, else the fifth), at 15 frames a second, with sound 0x14 at each loop.

`handleStaticCollision` (while it collides) looks at the objects on the block lists round its block, as an
explosion's does, but a fire has no block of its own (`BaseObject`'s answers none: block 0), and its rows are the
one above twice and its own (`docs/discoveries.md`). Kept as the original: fixing it would change play (decided
2026-12-04). A fire reaching a building, tree, wall or tree building (`FireType::handleCollision`) sets it burning
one time in ten: 15 seconds (a building: 10 over its type's TimeToBurnDamage), with the network game's chunk; not on
a client.

`destroy` takes its contact off, lets its flames' appearances and arrays go, and deletes its light.

## The port

- The appearance holds its object as an `ObjectStandIn`; its draw offset (`recalcBounds`, `render`) is read through
  `drawOffsetOf` (`src/Appear/appear.cpp`), which finds the real class (a terrain object's or tree's pixel offset).
- The fires' appearance arrays and `maxFiresList` hold 8-byte pointers: each is a block of the original's size in
  `systemHeap` with the array beside it (`heapObjectNew`, `docs/heaps.md`).
- `checkBlockRows` (`src/Object/gameobj.cpp`) is `checkBlockObjects`'s walk given its three rows, so the fire's
  rows are its own.
- The guards past the original's memory are FIX (A) in `docs/fixes.md`; `tests/test_terrobj_bounds.cpp` runs each.

## Tests

`diff_terrobjs` (`tests/differential/test_terrobjs.py`) makes every tree, terrain object and fire packet on both
sides, places the trees and terrain objects (block 0 and 1 often, where fires look), and runs random rounds of every
function above with the objects' fields drawn at random, comparing every byte of each object, its appearance's, the
flames, the types' extent radii, the draw list (objects, shadows, delta frames, lights' lines, ellipses, sensor
blips), the hooks' log, `maxFiresList` and the heaps.
