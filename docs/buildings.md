# Buildings

The map's buildings: the ones drawn as buildings (a picture and a ground tile), and the ones drawn as trees (towers,
repair bays, small buildings: a picture and a shadow, which fall when destroyed). The original's `bldng.cpp` and
`tbldng.cpp` (`L:\mcx\Object\`), ported in MC1-90 to `src/Object/bldng.cpp` and `src/Object/tbldng.cpp`. Each is an
object made as any is by `createObject` from its type's packet in `object2.pak` (`docs/objects.md`: kind 1 for a
building, 0x12 for a tree building), and put on its map block's object list by the object block manager
(`objblck.cpp`), which places it (`setTerrainPosition`) and gives a building its tile.

**Missing until MC1-91:** a destroyed building's marines (`createBuildingMarines`, its type's NumMarines run out as
Clan infantry, each taken over by a mission pilot) and the alarm a tree building's attacker's pilot is given
(`MechWarrior::triggerAlarm`). Both are hooks in `buildingHooks` (`bldng.h`), unset, so no marines appear and no
alarm is raised. The captured building taken off the map's salvage (`TacticalMap::RemoveSalvage`) is a hook too,
until the tactical map is ported.

## The objects

| Class | Size | Heap | What |
|---|--:|---|---|
| `Building` | 0x100 | `objectCache` | class 0x10, vtable `0x0077cb58`: a `VFXBuildingAppearance` (+0x88), pixel offset, vertex and block, its map vertex and elevation, on fire (+0xc8), its fire (+0xcc), burn time (+0xd0), tile (+0xd4, a byte), sound (+0xd8), sensor (+0xdc), captureable (+0xe0), commander id (+0xe8, a byte), name (+0xec, a `systemHeap` copy), four prisoners' cells (+0xf0) |
| `BuildingType` | 0x7c | the types' heap | the `[BuildingData]` block: DmgLevel, BlownEffectId, NormalEffectId, DamageEffectId, base and collision pixel offsets, SensorRange, TeamID, Tonnage (20), Explosion damage and radius, TimeToBurnDamage (5), BurnDamagePerTime (1), DamageLvlForBurn, BuildingName (a text id, 163), BattleRating (20), NumMarines |
| `TreeBuilding` | 0x138 | `objectCache` | class 0x1b, vtable `0x0077f89c`: a `VFXAppearance` (+0x88), its own team (+0xd4), falling, fallen, hit (+0xd8-0xe0), its frame (+0xe4, nine floats), sound (+0x108), sensor (+0x10c), captureable, commander id (+0x114), name (+0x118), prisoners (+0x11c), can refit, mech bay (+0x12c, +0x130), the unit refitting (+0x134) |
| `TreeBuildingType` | 0x7c | the types' heap | the `[TreeData]` block: as a building's without the offsets, plus NormalShadow and DestroyedShadow (shape files in `objectTypeCache`), CanRefit and MechBay (read only when it can refit) |

The defaults in brackets are what the type's reader gives when the file has none. `createInstance` makes the object
in `objectCache`, runs `init(type)` and gives it its id; a failed `init` (the appearance type isn't the class's:
0x07 for a building, 0x02 for a tree building) leaves the object's block and the appearance it made where they are,
as the original does.

`init` sets the appearance, the object's collision (when its type has an extent radius), tonnage, explosion, combat
value and name from its type, and its team from TeamID (below). With a SensorRange above -1 and a TeamID of 0, 1 or
2, it gets a sensor for that side (the Inner Sphere's, the Clans', the allies') and that side's alignment. A tree
building whose type has no DmgLevel starts destroyed.

### The team

The team is `TeamTable[TeamID]`, read whatever TeamID is. The table's three words follow the other team globals, so
the original's reads before it are kept: -1 (the files' default) is `homeTeam`, the player's side, -2
`innerSphereTeam`, -3 `alliedTeam`, -4 `clanTeam`. Past those (3 or more, -5 or less) the original read other
globals as a team; the port gives none (FIX (A)).

## In play

- **The first update** places it: a building on its vertex (the type's CollisionOffset where given), a tree building
  on its vertex moved by its pixel offset; its map vertex and elevation. A type with no extent radius (negative) gets
  one from the appearance's collision bounds, 1.25 times their diagonal. Later updates do nothing.
- **The pixel offset** is the block list's, or the type's BasePixelOffset where given, unless the building's tile byte
  is 10 (the record's own offset kept). A tree building takes the list's as given.
- **Render** plays the appearance on (a building sets its tile from its tile byte every frame; tiles 10 to 15 draw
  none), burns it when on fire (below), draws a sensor contact's blip when the home side doesn't see it, and when on
  screen hazes it by its four corners the home side sees (even none), draws it (a tree building with its shadow, the
  destroyed one once it falls) and plays its NormalEffectId while seen. Seen again after more than two frames unseen,
  its sound is taken as stopped.
- **Damage** from a shot is added while it stands. A building's appearance shows it in 16 steps of its DmgLevel
  (`setDamage`). Reaching DmgLevel destroys it: its sensor off, its BlownEffectId made (a fire becomes its own,
  burning at once; anything else is left on objectList's first list), or 2 more seconds for the fire it has; its
  explosion; out of the captured; its marines (MC1-91). A building's damage is then cut to its DmgLevel; a tree
  building keeps the last hit's whole damage, falls (its fall state always the "hit" one: `hit` is set on every
  shot), plays its DamageEffectId (after the mission's fifth frame) and alarms its attacker's pilot (MC1-91).
- **Burning** (`lightOnFire`): with a BlownEffectId, its fire made when it has none and given time more; without, a
  tree building takes a hit of 1 instead. Each render on fire adds time; past the type's TimeToBurnDamage it takes a
  shot of BurnDamagePerTime (sent on to a network game's clients by its server).
- **Collisions** (`BuildingType::handleCollision`): a collider below class 8 but artillery hits it for 10, only while
  the collider's time free of collisions has not passed (the test is the wrong way round; kept). A tree building is
  hit only by shots.
- **Capture**: captureable when a script set it, it stands, and it isn't captured already (in a network game, even
  then). A captured building destroyed is taken off the map's salvage (a hook).
- **A repair bay** (a tree building with CanRefit): its points are its DmgLevel less its damage; repairing spends
  them as damage to itself, never more than it has.

## Tests

`tests/differential/test_buildings.py` (diff_buildings) runs every building and tree building packet against the
original in Unicorn on test_terrobjs.py's world, with the real sides and sensor manager, then random rounds of every
function, the types' fields, fires and render passes; the objects, appearances, teams, sensors, draw lists and heaps
compared. The marines, the alarm and the salvage are logging stubs on both sides, compared in order. No sound plays
(the port has no sound system in the test; the original's answers -1).
