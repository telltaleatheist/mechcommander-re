# The game's classes: their layouts, from the exe, and against MechCommander 2

The exe's debug information names every class and method but holds no layouts for the game's own classes
(docs/analysis.md). This page reads them from the code: the offsets each class's methods use. It then checks
MechCommander 2's released layouts against them, to see whether MC2's headers can name the fields
(docs/mc2.md). **They can't be used as they are:** every MC2 field matched by name sits at a different offset
in MCX.EXE, except `partId`. So `docs/game-types.h`, the layouts for Ghidra, comes from the exe alone, and MC2
is the cross-check. No MC2 code is in this project (decision 25).

```
.venv/bin/python -I tools/analysis/class_fields.py --hierarchy                 # every class built with new: size, bases
.venv/bin/python -I tools/analysis/class_fields.py Mover                       # one class's offsets, by method
.venv/bin/python -I tools/analysis/class_fields.py --header 'BaseObject>GameObject>BigGameObject>Mover>BattleMech' \
    'BaseObject>GameObject>BigGameObject>Mover>GroundVehicle' 'BaseObject>GameObject>BigGameObject>Mover>Elemental' \
    MechWarrior > docs/game-types.h
.venv/bin/python -I tools/analysis/mc2_layouts.py <MC2's Source folder> 'BaseObject>GameObject>BigGameObject>Mover>BattleMech=BattleMech' ...
```

## How the exe gives a layout

- **Sizes, from `new`.** Every object is built by `new`, which pushes its size before calling `operator new`.
  Derived constructors are inlined, so a site calls the out-of-line base constructor and then stores each derived
  class's vtable at +0, base first. That chain gives the class tree. A class without a vtable is named by its
  own `operator new` (`MechWarrior::operator new`). A base class never built on its own has no size of its own.
  Its size is the end of the last field its own methods use, and at most the size of its smallest derived class.
- **Fields, from `this`.** In each method, `this` arrives in ecx and is followed through registers and stack
  slots. Every `[this + offset]` is recorded with its width, whether it is read or written, and whether it is an
  x87 load or store (so a `float`).
- **Names, from the exe.**
  - An accessor names its field: `getTonnage` or `setTonnage` names the one field it touches, when it calls
    nothing and reads no memory but `this` and its arguments.
  - An `init` that reads an INI value straight into a field names it by the key:
    `readIdChar("Courage", &courage)` in the exe is a `push "Courage"` and a `lea` of the field.
  - Everything else is `field_<offset>`.
- **Limits.** `this` is followed straight through each method, not along its branches, so an offset one method
  uses is worth a look by hand. Fields reached only through another pointer (`mover->pilot->...` inside a
  Mover method) count for the class whose method uses `this`. Types are by width: an `int` may be a pointer or
  unsigned, and a `char` a bool. Only the classes below were read.

## The class tree

From `--hierarchy` (163 classes are built with `new`). The game objects:

| Class | Size | Built as |
|---|---|---|
| `BaseObject` | 0x14 | the root: a vtable and four fields (`partId` at +0x0c) |
| `GameObject` | 0x38 (inferred) | `BaseObject > GameObject` |
| `BigGameObject` | 0x84 (inferred; at most 0x90, `Light`) | `BaseObject > GameObject > BigGameObject` |
| `Mover` | 0x8a0 (`BattleMech::init` writes +0x8a0 first; `docs/movers.md`) | `... > BigGameObject > Mover` |
| `BattleMech` | 0x958 | `... > Mover > BattleMech` |
| `GroundVehicle` | 0x948 | `... > Mover > GroundVehicle` |
| `Elemental` | 0x8d8 | `... > Mover > Elemental` |
| `MechWarrior` | 0x1e5c | no base, no vtable |
| `Building`, `Gate`, `Tree` | 0x100 | `... > BigGameObject > ...` |
| `Turret` | 0x168 | `... > BigGameObject > Turret` |
| `MiscTerrainObject` | 0x58 | `BaseObject > MiscTerrainObject` |

Every object type builds its object in its `createInstance` (`BattleMechType::createInstance` does
`new BattleMech`, 0x958 bytes).

## Against MechCommander 2

**The tree changed.** MC2 has no `BaseObject`, no `BigGameObject` and no `Elemental`. MC2's `GameObject` (120
bytes, no base) holds what MC1 splits between `BaseObject`, `GameObject` (to +0x38) and `BigGameObject` (to
+0x84). Its fields come in nearly MC1's order, but with some narrowed: `maxCV` and `curCV` are 4 bytes in the exe
and `short` in MC2, and `numAttackers` is 4 bytes in the exe and a byte in MC2. So every field after them moves.

**Sizes grew.** MC2's `BattleMech` is 4,940 bytes against MC1's 2,392 (0x958). `GroundVehicle` is 4,552 against
2,376, and `MechWarrior` 9,500 against 7,772 (0x1e5c).

**Fields moved.** Of the fields that both games name, only `partId` (+0x0c) is at the same offset:

- **GameObject:** `tonnage` +0x38 in the exe, +0x34 in MC2; `collisionFreeTime` +0x50 against +0x44;
  `windowsVisible` +0x60 against +0x58; `maxCV`/`curCV` +0x70/+0x74 against +0x64/+0x66; `numAttackers` +0x80
  against +0x71.
- **Mover:** MC2 moved `appearance` from Mover (+0x1c4) into GameObject (+0x3c). The ammo and pilot fields
  (`numAmmoTypes` +0x120, `pilot` +0x124, `commanderId` +0x194) sit about 0x7c0 further on in MC2.
  `overlayWeightClass` is +0x888 in the exe and +0x1100 in MC2.
- **MechWarrior:** the personality (`professionalism`, `decorum`, `aggressiveness`, `courage`, +0x25 to +0x2a)
  and `paintScheme` (+0x1c) are in the same order in MC2, all 0xa0 later. `descID`/`nameIndex` (+0x11c/+0x120)
  are 0x1f0 later, and `oldPilot` (+0x1e50) 0x6c9 later.

So a name from MC2 can't be placed by position in MC1. Between two name matches with the same difference, MC2
kept MC1's order, but there are too few such matches to place the fields between them: the comparison finds one
candidate (MechWarrior +0x20), and its widths disagree. **MC2's layouts aren't loaded into Ghidra.** The exe's
are, and MC2 is the place to look for what a field means once the exe's code says where it is and what uses it.

**Coverage.** `docs/game-types.h` has 414 fields across the eight classes. 44 of them are named by the exe's
accessors and INI keys, and 5 more INI keys are noted where only the field's address is seen. The rest are
`field_<offset>`. Every name in it comes from the exe.

## The ABL types

The script language's structures have no methods, so they are read from the functions that fill them:

- **`SymTableNode`, the symbol table's node: 0x4c (76) bytes in the exe, 80 in MC2.** `enterSymTable`
  (`0x0062d2a0`) allocates 0x4c and initializes its fields. MC2's `enterSymTable` sets them in the same order,
  so they pair up:
  - The same offset in both: `left` +0x00, `parent` +0x04, `right` +0x08, `next` +0x0c, `name` +0x10,
    `info` +0x14, `defn.key` +0x18, `defn.info.data.varType` +0x1c and `defn.info.data.offset` +0x20.
  - 4 bytes earlier in the exe: `typePtr` +0x3c (MC2 +0x40), `level` +0x44 (+0x48) and `labelIndex` +0x48
    (+0x4c).
  - So the definition union (+0x1c up to `typePtr`) is 4 bytes shorter in MC1. Its routine member is the largest,
    and MC2's has two `unsigned short` order-call fields; whether those are what MC1 lacks wasn't checked.
- **`Type`: 0x1c (28) bytes in both.** `createType` (`0x0062cff0`) allocates 0x1c, MC2's `sizeof(Type)`. The
  fields weren't checked one by one.
- `StackItem`, the module and debugger structures: not checked.

These aren't in `docs/game-types.h`; the node's layout is the list above.

## The path classes (MC1-70, MC1-71)

`Move.cpp`'s classes are read from the exe the same way, by hand, and the port keeps them at the original's
offsets (`src/ai/move.h` gives every field's): the differential tests compare their bytes in `systemHeap`.

| Class | Size | Made by | Fields |
|---|--:|---|---|
| `ScenarioMap` | 0x978 | `ScenarioMap::operator new` (`0x006b9660`) | the map's size, its cells (`MapTile`, 8 bytes a vertex) and `pathMap`, `numPreserved` +0x10 and the 300 saved cells +0x14 |
| `ObjectMap` | 0x10 | `ObjectMap::operator new` (`0x006bb430`) | the map +0x00, height +0x04, width +0x08, the rows' lists +0x0c |
| `_ObjectPosition` | 0x24 | `ObjectMap::addObject` | the object, its tile, its cell, its map cell +0x14, the links +0x1c and +0x20 |
| `MoveChunk` | 0x58 | `MoveChunk::operator new` (`0x006bc060`) | 4 steps of 4 ints, 3 directions +0x40, `numSteps` +0x4c, `run` +0x50, the packed word +0x54 |
| `MovePath` | 0x1610 | `MovePath::operator new` (`0x006bc9b0`) | goal, target, the counts +0x18 to +0x24, 200 steps of 0x1c from +0x28, `marked` +0x1608, `globalStep` +0x160c |
| `_PathQueueRec` | 0x24 | in the manager's pool | priority, pilot, selection, move parameters, the start +0x18, the links +0x1c and +0x20 |
| `MovePathManager` | 0x2a3c | `MovePathManager::operator new` (`0x006bd0e0`) | 300 requests, the queue's front +0x2a30 and end +0x2a34, the free list +0x2a38 |
| `MoveMap` (MC1-71) | 0x88 | `MoveMap::operator new` (`0x006c0c60`); the constructor is inlined in `Scenario::init` (`0x00733125`) | the block's corner +0x00 to +0x0c, `init`'s sizes +0x10 to +0x1c, the sizes in use +0x20 to +0x2c, the nodes +0x30, start +0x34 and its cell +0x40, goal +0x48 and its cell +0x54, the door +0x5c to +0x64, target +0x68, the costs and steps +0x74 to +0x7c, `calcTime` +0x80, the weights +0x84 |
| `MoveMapNode` (MC1-71) | 0x18 | `MoveMap::init`, `maxCellHeight` rows of `maxCellWidth` | cost, parent, flags, g, h, f |
| `GlobalMap` (MC1-72) | 0x58 | `GlobalMap::operator new` (`0x006bd370`); the constructor is inlined in `Scenario::init` (`0x0073335b`), all 0 but `sectorDim` +0x10 (12) | start +0x00, size +0x08, `sectorDim` +0x10, sector counts +0x14, the counts +0x1c to +0x28, the area maps +0x2c (bytes) and +0x30 (words), areas +0x34, doors +0x38, the .gmm's door lists +0x3c and links +0x40, the build's door list +0x44, the cost table +0x48 and its column +0x4c, the goal's sector +0x50 |
| `_GlobalMapArea` (MC1-72) | 0x29 (packed) | `calcAreas` (one more than `numAreas`), or the .gmm's block | its sector, its door list +0x04, type +0x08 (bridge 1 or 2), door count +0x0c (a byte), `closed` +0x19 |
| `_GlobalMapDoor` (MC1-72) | 0x3b (packed) | `endDoorProcessing`, `numDoors` + 2 (the search's start and goal) | its vertex and cell, length +0x06, `open` +0x07, its two areas +0x0b, ways +0x13, link counts +0x15 and lists +0x17, the search's cost, parent, side, flags, g, h, f +0x1f to +0x37 |
| `_DoorInfo`, `_DoorLink` (MC1-72) | 3, 7 (packed) | `calcAreaDoors`, `calcDoorLinks` | a door and its side; a door, its side and the cost across |
| `_GlobalPathStep` (MC1-72) | 0x30 | the caller's, 0x50 steps | the area crossed +0x04, the door left by +0x08, the cost after +0x2c; the rest is the pilot's |

## The collision classes (MC1-73)

`Collsn.cpp`'s classes, read from the exe the same way (`src/Object/collsn.h` gives every field's offset): the
differential test compares their bytes in `collisionHeap` and `systemHeap`.

| Class | Size | Made by | Fields |
|---|--:|---|---|
| `CollisionSystem` | 0x24 | `CollisionSystem::operator new` (`0x00657190`, `systemHeap`) | the grid +0x00, the records +0x04, the pending list +0x0c, `maxPending` +0x1c; the settings are statics from `0x007dd064` |
| `CollisionGrid` | 0x48 | `CollisionGrid::operator new` (`0x00656c30`, `collisionHeap`) | the size, `gridRadius` +0x08, `maxObjects` +0x0c, the giants +0x10, the squares +0x14, the nodes +0x18, `gridIsGo` +0x2c, the offsets and edges +0x38 to +0x44 |
| `CollisionGridNode` | 0x08 | in the grid's nodes | the object, the next node |
| `CollisionRecord` | 0x10 | in the system's records | the two objects, the time, the next record |
| `GlobalCollisionAlert` | 0x0c | `new` (the C library's) | the alerts' table (`systemHeap`), its size, the count |
| `CollisionAlertRecord` | 0x10 | in the alerts' table | the two objects, the squared distance, the time |

`CollisionSystem::init` builds the grid with an inline constructor that clears +0x00 to +0x2c but not +0x0c, nor
+0x30 to +0x44, which hold the heap's old bytes until the grid's `init`. The port's start at 0. Nothing reads them
first.

## The effects (MC1-76)

The effect objects, their manager and the craters' (`src/Object/explode.h`, `light.h`, `debris.h`, `smoke.h`,
`smokmgr.h`, `src/Engine/crater.h` give every field's offset; `docs/effects.md`). The differential test compares
their bytes and the heaps they live in.

| Class | Size | Made by | Fields past `BigGameObject`'s 0x84 |
|---|--:|---|---|
| `Explosion` | 0x9c | `ExplosionType::createInstance` (`0x0065f780`, `objectCache`) | appearance, `justCreated`, timer, `DamageChunkSize` (not read), the blast done +0x94, its light +0x98 |
| `Light` | 0x90 | `LightType::createInstance` (`0x00674600`, `objectCache`) | appearance, `justCreated`, done +0x8c |
| `Debris` | 0xd0 | `DebrisType::createInstance` (`0x00659ae0`, `objectCache`) | `justCreated`, appearance +0x88, two unread words, the slowing +0x94, animation done, stopped, velocity +0xa0, frame +0xac |
| `Smoke` | 0xb4 | `SmokeType::createInstance` (`0x00693630`, the smoke manager's objects' heap) | starting, end and next ticks, the next puff, owner +0x94, hot spot, owner's position and velocity (made when set) +0x9c/+0xa0, puffs +0xa4, count +0xac, depth +0xb0 |
| `SmokeSphere` | 0x38 | `SmokeManager::getSpheres` (the puffs' heap) | the shape (an address in that heap), position, velocity, active, screen place, frame, the last frame count, age, landed |
| `SmokeManager` | 0x24 | the scenario (`systemHeap`) | the two counts, four words never set, the objects' heap +0x18, the puffs' heap +0x1c, the puffs left +0x20 |
| `CraterManager` | 0x2c | the scenario (`systemHeap`, no constructor) | the craters' heap, the shapes' heap, their sizes, the file, the ring's size and next record, the ring, the shape counts, the table's address +0x28 |
| `CraterData` | 0x14 | the ring (0x1c bytes each) | type (-1 none), position, frame |

A smoke's puffs hold their shape as its address in the puffs' heap, and the crater table its entries as addresses in
the shapes' heap: both are the original's bytes, read through the heap.

## The shots (MC1-77)

The shots weapons fire (`src/Object/bullet.h`, `laser.h`, `prjlase.h` give every field's offset; `docs/shots.md`).
The differential test compares their bytes and the heaps they live in.

| Class | Size | Made by | Fields past `BigGameObject`'s 0x84 |
|---|--:|---|---|
| `Bullet` | 0x124 | `BulletType::createInstance` (`0x006551a0`, `objectCache`) | `justCreated`, owner +0x88, its hot spot, target +0x90, its hot spot, target position (made when set) +0x98, the least distance, appearance +0xa0, shots +0xa4 and 5 `_WeaponShotInfo` +0xa8, smoke +0x10c, flight +0x110, light +0x11c, depth +0x120 |
| `Laser` | 0xd4 | `LaserType::createInstance` (`0x00672f70`, `objectCache`) | stage (a byte), timer, cool and hot colors, owner watcher +0x94, its hot spot, target watcher +0x9c, an unread word, target position +0xa4, shot +0xa8, effect made, PPC frame +0xc0, its two timers, `justCreated` +0xcc, hit dealt |
| `ProjectileLaser` | 0x130 | `ProjectileLaserType::createInstance` (`0x00691490`, `objectCache`) | as `Bullet`'s to the appearance, one shot +0xa4, head, the bulge's sides, tail, the bulge's middle +0xb8..+0xf3, smoke +0xf4, its flight (never read), the owner's frame +0x104, light +0x128, depth +0x12c |

A laser's owner and target are watchers (`docs/objects.md`, "Watchers"): cleared when the object goes. A bullet's
and projectile laser's are plain pointers.

## The trains (MC1-81)

The trains' classes (`src/Object/train.h` gives every field's offset; `docs/trains.md`). The differential test
compares their bytes, the trains' places in order and the heaps they live in.

| Class | Size | Made by | Fields |
|---|--:|---|---|
| `TrainCar` | 0xd4 | `TrainCarType::createInstance` (`0x0069a0e0`, `objectCache`) | past `BigGameObject`'s 0x84: name +0x84, appearance +0x88, frame +0x8c, speed +0xb0, derailed +0xb4, removed +0xb8, on the map +0xbc, first update +0xc0, damage taken +0xc4, last hit's angle +0xc8, sound +0xcc, train +0xd0 |
| `TrainCarType` | 0x50 | `ObjectTypeManager::load` (the types' heap) | past `ObjectType`'s 0x30: name (a text id), three bytes (explosion chance, damage, velocity multiplier) +0x34, top speed +0x38, acceleration, deceleration, health +0x44, sample +0x48, tonnage +0x4c |
| `Train` | 0x2c | `Train::operator new` (`0x006991b0`, `systemHeap`) | head place, cars, speed, acceleration, deceleration, top speed, target speed, direction +0x1c, the head car's position +0x20 |
| `TrainListEntry` | 0xc | `TrainListEntry::operator new` (`0x0069c340`, `systemHeap`) | car, next (toward the tail), previous |
| `TrainManager` | 0x104 | `TrainManager::operator new` (`0x0069c3a0`, `systemHeap`) | 64 trains, count +0x100 |

## Trees, terrain objects and fire (MC1-78)

Their classes (`src/Object/terrobj.h`, `tree.h`, `fire.h` give every field's offset; `docs/fire.md`). The
differential test compares their bytes, their appearances', a fire's flames and the heaps they live in.

| Class | Size | Made by | Fields |
|---|--:|---|---|
| `TerrainObject` | 0xd0 | `TerrainObjectType::createInstance` (`0x00698400`, `objectCache`) | past `BigGameObject`'s 0x84: first update +0x84, appearance +0x88, pixel offset +0x8c, vertex +0x94, block +0x98, two words never read (+0x9c, +0xa0 500000), four never written (+0xa4..+0xb0), the vertex's column and row on the map +0xb4, its world place +0xbc, height +0xc4, burning +0xc8, fire +0xcc |
| `Tree` | 0x100 | `TreeType::createInstance` (`0x0069c500`, `objectCache`) | `TerrainObject`'s fields at the same offsets (its own copy, not derived), then falling +0xd0, fallen +0xd4, hit +0xd8, frame +0xdc |
| `Fire` | 0xb4 | `FireType::createInstance` (`0x006604b0`, `objectCache`) | past `BigGameObject`'s: flames' appearances +0x84 (an array in `systemHeap`), their class +0x88, first update +0x8c, states +0x90, time left +0x94, extent radius +0x98, done +0x9c, owner +0xa0, offsets +0xa4, delays +0xa8, light +0xac, turn last seen +0xb0 |
| `TerrainObjectType` | 0x58 | `ObjectTypeManager::load` (the types' heap) | past `ObjectType`'s 0x30: DmgLevel, base pixel offset +0x34, collision offset +0x3c, impassable and its x and y +0x44, explosion damage and radius +0x50 |
| `TreeType` | 0x44 | `ObjectTypeManager::load` (the types' heap) | past `ObjectType`'s 0x30: DmgLevel, normal and destroyed shadows +0x34 (shapes in the types' heap), explosion damage and radius +0x3c |
| `FireType` | 0x6c | `ObjectTypeManager::load` (the types' heap) | past `ObjectType`'s 0x30: DmgLevel, sound, light object +0x38, loop frames and loops +0x3c, max extent radius +0x48, time to it, flames +0x50, six per-flame arrays (`systemHeap`) +0x54 |

## The ticker and the calendar (MC1-82)

The port keeps the original's fields and order (`src/logistics/ticker.h` and `src/Lib/hbTime.h` give every field's
offset); the differential tests compare them (`docs/gui.md`, "The ticker"; `docs/calendar.md`).

| Class | Size | Made by | Fields |
|---|--:|---|---|
| `Ticker` | 0x5e0 | `Logistics::init` (`lObject::operator new`, `0x00710d40`, the logistics heap) | past `lObject`'s 0x4bc: the text (0x100 bytes) +0x4bc, scroll +0x5bc, font +0x5c0, background +0x5c4, text port +0x5c8, strip port +0x5cc, the strip's x and y +0x5d0, the text port's width +0x5d8, the strip's width +0x5dc. The port it draws into is `lObject`'s own port's field, +0x4ac |
| `HBDate` | 6 | never made by the game | minute, hour, day, month (bytes), year (16 bits) +0x04 |

## The teams, contacts and commanders (MC1-84)

The port keeps the original's fields and order (`src/Object/team.h`, `contact.h`, `comndr.h` and `group.h` give every
field's offset; `docs/teams.md`). The differential test compares their bytes and the heaps they live in.

| Class | Size | Made by | Fields |
|---|--:|---|---|
| `Team` | 0x818 | `Scenario::init` (`0x0072ff50`, plain `new`) | vtable, id +0x04, alignment +0x08, roster size +0x0c, roster +0x10, three unnamed words +0x14, contacts per frame +0x20, next sensor +0x24, the sight list (500 shorts) +0x28 and its count +0x410, the sensor list +0x414 and its count +0x7fc, enemy contacts +0x800, the sensors' table +0x804, its size +0x808 and count +0x80c, ECM list +0x810, jammer list +0x814 |
| `_SystemTracker` | 0x14 | `Team::addJammer`, `addECM` (`systemHeap`) | object, component +0x04, effect +0x08, previous +0x0c, next +0x10 |
| `_PotentialContact` | 0x60 | `PotentialContactManager::init` (`0x006587c0`, one array in `objectCache`) | index (16 bits), owner's block +0x02 (unaligned), side +0x06, level +0x07, per team: type +0x08, sensor count +0x0b, tag +0x0e; per sensor its place +0x11 (65 bytes); per team its place in the team's list +0x52 (16 bits); previous +0x58, next +0x5c |
| `PotentialContactManager` | 0x1c | `PotentialContactManager::operator new` (`0x00658780`, `objectCache`) | size, free count +0x04, three lists +0x08, the array +0x14, free list +0x18 |
| `SensorSystem` | 0x1ec | `SensorSystem::operator new` (`0x00658c60`, `objectCache`) | id, owner +0x04, team +0x08, team slot +0x0c, place in the team +0x10, range +0x14, three skill ranges +0x18, range eased from +0x24, turn it gets there +0x28, per team jamming +0x2c, multiplier +0x38, next scan +0x3c, last scan +0x40, multipliers' time +0x44, scan frequency +0x48, 200 contacts (16 bits) +0x4c, count +0x1dc, total found +0x1e0, previous +0x1e4, next +0x1e8 |
| `SensorSystemManager` | 0xc | `SensorSystemManager::operator new` (`0x006597b0`, `objectCache`) | free count, the table of 65 (0x104 bytes, `objectCache`) +0x04, free list +0x08 |
| `Commander` | 0x9c | `Commander::operator new` (`0x00658300`, `systemHeap`) | vtable, id +0x04, team +0x08, 32 groups +0x0c, small, large and sensor strikes +0x8c, camera drones +0x98 |
| `MoverGroup` | 0x44 | `MoverGroup::operator new` (`0x006676d0`, `systemHeap`) | vtable, id +0x04, count +0x08, 12 movers +0x0c, point +0x3c, disband with no point +0x40 |

## Found along the way

- **`Mover::setVelocity` (`0x0065b630`) doesn't set the velocity.** Its body is the same as `getVelocity`'s: it
  copies the mover's velocity (+0x94 to +0x9c) out into its argument. It is virtual (slot 42 of the `Mover`,
  `BattleMech`, `GroundVehicle` and `Elemental` vtables), and nothing calls it directly. Whether anything calls
  it through the vtable wasn't checked. A play-identical port keeps it as it is (`docs/fixes.md` if it ever
  changes).

## Not checked

- Fields a class's methods never use through `this` (set only from outside, through a pointer): not in the
  tables, padding in the header.
- What each `int` is (pointer, signed, unsigned), and which `char`s are bools.
- The other game classes (`Turret`, `Building`, `Gate`, the terrain objects...): the tool
  reads any of them by name, but they weren't compared with MC2.
- The ABL routine member, `Type`'s fields, `StackItem` (above).
- Loading into Ghidra: `docs/game-types.h` is for mc dev 1 to import into the project (MC1-5's), as
  `docs/debug-types.h` was.

## The comparison

Generated by `tools/analysis/mc2_layouts.py`. "Matched by" says how a field was paired: an exe accessor with an
MC2 field of the same name, or an INI key the exe reads into the field and MC2's source reads into a field of
that name.

### BigGameObject against MC2's GameObject

- the exe: BaseObject > GameObject > BigGameObject; 33 offsets used
- MC2: 120 bytes, 34 fields
- matched by name: 7 of the exe's offsets; at the same offset in MC2: 1
- between two matches with one difference: 0 more offsets with a candidate MC2 field

| Exe offset | MC2 offset | Difference | Name | Matched by | Exe width | MC2 declaration |
|---|---|---|---|---|---|---|
| 0x000c | 0x000c | +0x0 | partId | accessor | 4 | `long partId` |
| 0x0038 | 0x0034 | -0x4 | tonnage | accessor | 4 (x87) | `float tonnage` |
| 0x0050 | 0x0044 | -0xc | collisionFreeTime | accessor | 4 (x87) | `float collisionFreeTime` |
| 0x0060 | 0x0058 | -0x8 | windowsVisible | accessor | 4 | `long windowsVisible` |
| 0x0070 | 0x0064 | -0xc | maxCV | accessor | 4 | `short maxCV` |
| 0x0074 | 0x0066 | -0xe | curCV | accessor | 4 | `short curCV` |
| 0x0080 | 0x0071 | -0xf | numAttackers | accessor | 4 | `unsigned char numAttackers` |

### BattleMech against MC2's BattleMech

- the exe: BaseObject > GameObject > BigGameObject > Mover > BattleMech; 196 offsets used
- MC2: 4940 bytes, 255 fields
- matched by name: 12 of the exe's offsets; at the same offset in MC2: 1
- between two matches with one difference: 0 more offsets with a candidate MC2 field

| Exe offset | MC2 offset | Difference | Name | Matched by | Exe width | MC2 declaration |
|---|---|---|---|---|---|---|
| 0x000c | 0x000c | +0x0 | partId | accessor | 4 | `long partId` |
| 0x0038 | 0x0034 | -0x4 | tonnage | accessor | 4 (x87) | `float tonnage` |
| 0x0050 | 0x0044 | -0xc | collisionFreeTime | accessor | 4 (x87) | `float collisionFreeTime` |
| 0x0060 | 0x0058 | -0x8 | windowsVisible | accessor | 4 | `long windowsVisible` |
| 0x0070 | 0x0064 | -0xc | maxCV | accessor | 4 | `short maxCV` |
| 0x0074 | 0x0066 | -0xe | curCV | accessor | 4 | `short curCV` |
| 0x0080 | 0x0071 | -0xf | numAttackers | accessor | 4 | `unsigned char numAttackers` |
| 0x0120 | 0x08e4 | +0x7c4 | numAmmoTypes | accessor | 1 | `char numAmmoTypes` |
| 0x0124 | 0x08e8 | +0x7c4 | pilot | accessor | 4 | `MechWarriorPtr pilot` |
| 0x0194 | 0x0948 | +0x7b4 | commanderId | accessor | 1 | `char commanderId` |
| 0x01c4 | 0x003c | -0x188 | appearance | accessor | 4 | `AppearancePtr appearance` |
| 0x0888 | 0x1100 | +0x878 | overlayWeightClass | accessor | 4 | `long overlayWeightClass` |

### GroundVehicle against MC2's GroundVehicle

- the exe: BaseObject > GameObject > BigGameObject > Mover > GroundVehicle; 189 offsets used
- MC2: 4552 bytes, 254 fields
- matched by name: 12 of the exe's offsets; at the same offset in MC2: 1
- between two matches with one difference: 0 more offsets with a candidate MC2 field

| Exe offset | MC2 offset | Difference | Name | Matched by | Exe width | MC2 declaration |
|---|---|---|---|---|---|---|
| 0x000c | 0x000c | +0x0 | partId | accessor | 4 | `long partId` |
| 0x0038 | 0x0034 | -0x4 | tonnage | accessor | 4 (x87) | `float tonnage` |
| 0x0050 | 0x0044 | -0xc | collisionFreeTime | accessor | 4 (x87) | `float collisionFreeTime` |
| 0x0060 | 0x0058 | -0x8 | windowsVisible | accessor | 4 | `long windowsVisible` |
| 0x0070 | 0x0064 | -0xc | maxCV | accessor | 4 | `short maxCV` |
| 0x0074 | 0x0066 | -0xe | curCV | accessor | 4 | `short curCV` |
| 0x0080 | 0x0071 | -0xf | numAttackers | accessor | 4 | `unsigned char numAttackers` |
| 0x0120 | 0x08e4 | +0x7c4 | numAmmoTypes | accessor | 1 | `char numAmmoTypes` |
| 0x0124 | 0x08e8 | +0x7c4 | pilot | accessor | 4 | `MechWarriorPtr pilot` |
| 0x0194 | 0x0948 | +0x7b4 | commanderId | accessor | 1 | `char commanderId` |
| 0x01c4 | 0x003c | -0x188 | appearance | accessor | 4 | `AppearancePtr appearance` |
| 0x0888 | 0x1100 | +0x878 | overlayWeightClass | accessor | 4 | `long overlayWeightClass` |

### MechWarrior against MC2's MechWarrior

- the exe: MechWarrior; 215 offsets used
- MC2: 9500 bytes, 238 fields
- matched by name: 9 of the exe's offsets; at the same offset in MC2: 0
- between two matches with one difference: 1 more offsets with a candidate MC2 field

| Exe offset | MC2 offset | Difference | Name | Matched by | Exe width | MC2 declaration |
|---|---|---|---|---|---|---|
| 0x001c | 0x00bc | +0xa0 | paintScheme | INI "PaintScheme" |  | `long paintScheme` |
| 0x0025 | 0x00c5 | +0xa0 | professionalism | INI "Professionalism" | 1 | `char professionalism` |
| 0x0027 | 0x00c7 | +0xa0 | decorum | INI "Decorum" | 1 | `char decorum` |
| 0x0029 | 0x00c9 | +0xa0 | aggressiveness | INI "Aggressiveness" | 1 | `char aggressiveness` |
| 0x002a | 0x00ca | +0xa0 | courage | INI "Courage" | 1 | `char courage` |
| 0x005c | 0x00f4 | +0x98 | notMineYet | INI "NotMineYet" |  | `_Bool notMineYet` |
| 0x011c | 0x030c | +0x1f0 | descID | INI "DescIndex" |  | `long descID` |
| 0x0120 | 0x0310 | +0x1f0 | nameIndex | INI "NameIndex" |  | `long nameIndex` |
| 0x1e50 | 0x2519 | +0x6c9 | oldPilot | INI "OldPilot" |  | `unsigned char oldPilot` |

Candidates, by position between two matches:

| Exe offset | Exe width | MC2 offset | MC2 declaration |
|---|---|---|---|
| 0x0020 | 1 | 0x00c0 | `long photoIndex` |

## The bit flags' layouts and functions (`src/Engine/bitflag.*`, MC1-141)

Struct fields (the offset and what the header says the field holds):

### BitFlag (`bitflag.h`)

| Field | Offset | Meaning |
|---|---|---|
| `field04` | +0x04 | (nothing reads it) |
| `maskValue` | +0x10 | the bit getFlag tests, 1 once reset |
| `divValue` | +0x14 | bits a byte (8) |
| `colWidth` | +0x18 | bytes a row (columns >> 3, rounded down) |
| `totalRAM` | +0x20 | bytes (rows * columns >> 3) |

### ByteFlag (`bitflag.h`)

| Field | Offset | Meaning |
|---|---|---|
| `flagPane` | +0x14 | the whole window, its far corner one past (columns, rows) |
| `flagWindow` | +0x18 | the bytes, columns by rows |
