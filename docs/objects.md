# Object types

Every unit, building, tree, effect and shot in a mission is an object, and every object has a type: what it is
made of, how it looks, how it explodes. The types are read from one file, `data\objects\object2.pak` (its name
comes from the mission), one packet per type. This is `src/Object/objtype.*` and one file per class beside it
(the original's `L:\mcx\Object\*.cpp`). The objects themselves are later stories (MC1-56 on): where a type reaches
an object, it goes through `objectTypeHooks` (`objtype.h`), unset until those stories fill them.

## The manager

`objectTypeManager` (0x007e373c) is a linked list of `ObjectTypeNode`s (a link, then the type at +8), its links
made with the C runtime's `new`, outside the game's heaps.

- `init(name, typeHeapSize, objectHeapSize)` opens `objectPath + name + ".pak"` as a packet file (the `File`
  object in `systemHeap`, 0x6c bytes), then makes the types' heap (`objectTypeCache`, 0x007e3734, named
  "ObjectTypeHeap") and the objects' heap (`objectCache`, 0x007e3738).
- `load(id, keep)` reads packet `id` (below). `get(id)` makes an object of the type, loading it first, and adds a
  user. `remove` takes a user away; a type with none left and not kept is deleted and its link taken out.
- `destroy` deletes every type, then closes the file and frees both heaps.

### Reading a type

`load` returns nothing for an id of 0 or below, for a packet that isn't there, and, oddly, for a type already
read: asking again for a type in the list gives null, not the type. Otherwise it reads the packet's
`[ObjectClass] ObjectTypeNum`, makes that class's type in the types' heap and calls its reader. A reader that
fails stops the game (Fatal 0xbeef0006). Kept types (`keep` 1) also read their appearance and their explosion
type, recursively.

| Kind | Class | Size | Kind | Class | Size |
|---|---|---|---|---|---|
| 0 | TreeType | 0x44 | 12 | ArtilleryType | 0x94 |
| 1 | BuildingType | 0x7c | 13 | (none: see below) | |
| 2 | BattleMechType | 0xac | 14 | ElementalType | 0x50 |
| 3 | GroundVehicleType | 0x98 | 15 | MiscTerrainObjectType | 0x60 |
| 4 | ExplosionType | 0x44 | 16 | JetType | 0x3c |
| 5 | FireType | 0x6c | 17 | ProjectileLaserType | 0x60 |
| 6 | LaserType | 0x74 | 18 | TreeBuildingType | 0x7c |
| 7 | SmokeType | 0x6c | 19 | CameraDroneType | 0x3c |
| 8 | BulletType | 0x4c | 20 | TrainCarType | 0x50 |
| 9 | DebrisType | 0x44 | 21 | TurretType | 0x80 |
| 10 | (none: Fatal 0xbeef0003) | | 22 | GateType | 100 |
| 11 | TerrainObjectType | 0x58 | 23 | LightType | 0x38 |

The disc's OBJECT2.PAK has 1,190 packets: 67 empty, 3 of kind 10 (map icons), 7 of kind 13, the rest of the cases
above. Three packets of a real kind fail their reader: the Puma (packet 55; its hot spot files `pu.*` are on no
disc file), "dsmoke" (66; no `SmokeShape`) and a kind 14 packet with only its `[ObjectClass]` (399). The game never
loads them.

### Kind 13

Kind 13 has no case of its own: the compiler's switch takes the id itself as the type's address and writes through
it (+0x24 when kept, then +0x4), which crashes. The port makes nothing (FIX (A), `docs/fixes.md`). Kind -1 and kinds
without a class call Fatal and then go on the same way in the original; the port returns nothing after the Fatal.

## The types' memory

The original's types live in `objectTypeCache`. The port's objects are ordinary C++ objects, each beside its own
block of the original's size taken from that heap (`ObjectType::operator new`), so the heap holds the same blocks at
the same addresses; `ObjectType::blockOf` gives a type's. `operator delete` gives the block back only when the
type's `numUsers` is below 1; otherwise the block stays taken. The units' dynamics (`DynamicsType`, 0x28, 0x1c or
0x10 bytes) work the same way.

Whatever a type keeps in memory of its own is where the original puts it, at the same addresses:

- in `objectTypeCache`: a laser's stage tables (2 × stages floats, then 2 × stages bytes twice), a tree's and a
  tree building's shadow shapes, a mech's hot spot tables (below);
- in `systemHeap`: a unit's name, a fire's and an artillery strike's offset tables;
- in the sprite manager's shape memory: an artillery type's shape (`mallocShapeRAM`, dropping the least recently
  used shapes once if it is full);
- in the smoke manager's heap (its +0x1c, `objectTypeHooks.smokeHeap`): a smoke type's shape.

Pointers kept in the original's heaps are 4 bytes there, so the port keeps those as heap addresses: a mech's
`hotSpots` and `outlines` lists (one per gesture) hold `objectTypeCache` addresses.

### A mech's hot spots

`[HotSpots] HotSpotFileName` names four files in `shapesPath` (in SHAPES.FST on the disc): `.hsp` (one packet per
gesture, then a table), `.out` (outlines), `.inf` (each gesture's frame count, the weapons) and `.jmp` (the jump
data). Each is read whole into the types' heap.

## The units' readers

Mechs, vehicles and elementals share a layout: an id, the name (in `systemHeap`), the alignment byte (0 Inner
Sphere gives 1, 1 Clan gives 0xff), then their own fields and a dynamics type (`[Dynamics] Type`: 1 mech, 2 vehicle,
3 elemental). A dynamics' yaw rate is at least 720 degrees a second; its pivot rate defaults to a quarter of the yaw
rate. A vehicle's acceleration is always five times its top speed, whatever the file says.

The crash values (`CrashAvoidSelf` and the rest) start from the defaults (1, and 2.0 seconds to yield) and are
optional. A mech's `CrashYieldTime` is the last whole number read, not the file's float (see
`docs/discoveries.md`).

## Tests

`tests/differential/objtypes.py`: the sprite manager, the appearance list and a smoke heap made on both sides
(SHAPES.FST registered as a FastFile), then `ObjectTypeManager::init` and `load` for each packet against the
original x86, every fourth kept, every third of the others let go. After each load its result, Fatal reports and
every field of the type (in the original's layout, pointers as heap addresses) and its dynamics; every 8 loads (50
for the whole test) the list, every type and the heaps byte for byte (systemHeap, the shape, data, appearance,
types', smoke and objects' heaps, less the original's objects). Then destroy, the Fatal packets one each in a
manager of their own (the original's call ends at the Fatal, as the game would), and kind 13, which crashes the
original. `test_objtypes.py` loads four packets of each kind; `test_objtypes_all.py` every packet.

When the original lets a type go, its block keeps the type's fields; the port's block keeps what was there. The
test gives the original's block the port's bytes at that point (nothing reads them again), so a block given again
to a table compares.
