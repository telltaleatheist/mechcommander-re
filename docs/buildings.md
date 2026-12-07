# Buildings

The map's buildings: the ones drawn as buildings (a picture and a ground tile), and the ones drawn as trees (towers,
repair bays, small buildings: a picture and a shadow, which fall when destroyed). The original's `bldng.cpp` and
`tbldng.cpp` (`L:\mcx\Object\`), ported in MC1-90 to `src/Object/bldng.cpp` and `src/Object/tbldng.cpp`. Each is an
object made as any is by `createObject` from its type's packet in `object2.pak` (`docs/objects.md`: kind 1 for a
building, 0x12 for a tree building), and put on its map block's object list by the object block manager
(`objblck.cpp`), which places it (`setTerrainPosition`) and gives a building its tile.

The captured building taken off the map's salvage (`TacticalMap::RemoveSalvage`) is a hook in `buildingHooks`
(`bldng.h`), defaulting to `terrainRemoveSalvage` (MC1-177).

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
2, it gets a sensor for that side (the Inner Sphere's 1, the Clans' -1, the allies' 0) and that side's alignment; a sensor is made as `setSensorData` (Fatal when none is left). A tree
building whose type has no DmgLevel starts destroyed. Its sensor's side changes only while it stands, and its `TreeData` effect ids are read without checking. The original also reads the side's Seen bit flags when it is seen and lets the answers go.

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
  its sound is taken as stopped. A tree building is also seen when its `NormalShadow`'s box, at the camera's scale, reaches the screen.
- **Damage** from a shot is added while it stands. A building's appearance shows it in sixteenths of its DmgLevel, 15 at most (a DmgLevel of 0 gives frame 0, as `_ftol` gives for an infinity or NaN)
  (`setDamage`). Reaching DmgLevel destroys it: its sensor off, its BlownEffectId made (a fire becomes its own,
  burning at once; anything else is left on objectList's first list), or 2 more seconds for the fire it has; its
  explosion; out of the captured; its marines (below). A building's damage is then cut to its DmgLevel; a tree
  building keeps the last hit's whole damage, falls (its fall state always the "hit" one: `hit` is set on every
  shot), plays its DamageEffectId (after the mission's fifth frame) and alarms its attacker's pilot (alarm 12, the
  building's part id as the cause; none when the attacker has no pilot, FIX (A)). Its states are 0 standing, 1 or 4 falling, and 2 or 5 fallen.
- **Burning** (`lightOnFire`): with a BlownEffectId, its fire made when it has none and given time more; without, a
  tree building takes a hit of 1 instead. A building's fire (class 6) becomes its own, watched and owned, 40 tons, updated at once and set burning; anything else is destroyed (`lightOnFire`) or left on `objectList`'s first list (`handleWeaponHit`). Each render on fire adds time; past the type's TimeToBurnDamage it takes a
  shot of BurnDamagePerTime (sent on to a network game's clients by its server).
- **Collisions** (`BuildingType::handleCollision`): a collider below class 8 but artillery hits it for 10, only while
  the collider's time free of collisions has not passed (the test is the wrong way round; kept). A tree building is
  hit only by shots.
- **Capture**: captureable when a script set it, it stands, and it isn't captured already (in a network game, even
  then). A captured building destroyed is taken off the map's salvage (a hook). A building's destroy deletes its appearance, gives back its sensor and frees its name.
- **A repair bay** (a tree building with CanRefit): its points are its DmgLevel less its damage; repairing spends
  them as damage to itself, no more than it has. A repair bay's appearance starts in state 0.

## Marines

A building destroyed outside a network game sends out its type's NumMarines (22 types in `object2.pak` have 1 to 10):
`Building::createBuildingMarines` (`0x00653210`) and `TreeBuilding::createBuildingMarines` (`0x006969c0`), ported in
MC1-91, called through `buildingHooks.createBuildingMarines` (`createMarines`, by the building's class).

- **Pilots.** Each marine takes one of the mission's pilots (the scenario's list, from 1; `scenarioHooks.warriors`,
  `mission/scenario.h`, the hook ABL's functions share): one not on the home side, with no vehicle or one
  disabled or destroyed (status 1 or 2). The loop runs over pilots 1 to count - 1, so the mission's last pilot is
  never taken. A NumMarines below 0 is not 0: every pilot that can be taken is.
- **Each marine** is `createObject(DefaultPilotId)` (653, the "Hicks" `ElementalType`), awake, its profile
  `profilePath` + `marineProfileName` (`PEM00001`) + `.fit` read (a Fatal when it can't be opened or read), the
  pilot's (`setPilot`, `MechWarrior::setVehicle`, `lobotomy`), the AI's control with elemental orders
  (`setControl(2, 3)`), on the Clans' team. The profile's name and file stay until the end of the marine's pass, so
  the name's block in `systemHeap` is held while the marine is placed.
- **Where.** A building's marine stands at a random point in a square twice its type's extent across (each way a
  whole `RandomNumber(2r)` less r, z `RandomNumber(0)`), is put on the object map, then bounced twice to a free cell
  beside it (`Mover::bounceToAdjCell`). A tree building's takes the same two numbers and z, made a unit length (none
  when all are 0), times one and a half extents (z left unscaled); that point is also its last valid one, and it is
  not bounced.
- **Then** it stands (gesture 0), its colors by the building's side (0x1c for the Clans' side, -1, else 0x12), +0x8
  2500000, its part id 0xfff less the marines so far (`NumMarines`, `0x007de524`, counted up), the building's side,
  on that side's mech list, no contact, there; its pilot's attack and move orders cleared and told to move to (0, 0,
  0) at once (`orderMoveToPoint(0, 1, 0, ..., -1, 1)`).
- It stops once it has made NumMarines. With no mech list for its side, the marine is on no list, as the original.
- **Guards (FIX (A), `docs/fixes.md`):** when `createObject` makes none (no room in `objectCache`, or the type's
  init fails), the Fatal is reported and no more are made; the original went on through null. With no scenario, no
  marines; the original read its count through null.

## Tests

`tests/differential/test_buildings.py` (diff_buildings) runs every building and tree building packet against the
original in Unicorn on test_terrobjs.py's world, with the real sides and sensor manager, then random rounds of every
function, the types' fields, fires and render passes; the objects, appearances, teams, sensors, draw lists and heaps
compared. The marines, the alarm and the salvage are logging stubs on both sides, compared in order. No sound plays
(the port has no sound system in the test; the original's answers -1).

`tests/differential/test_marines.py` (diff_marines) runs both createBuildingMarines on `test_elementals.py`'s world
(the Elemental types, real pilots, the parts table, MISSION.FST's profiles) with the real object map, path manager and
overlay weights. A dozen pilots stand as the mission's; each round draws a building, its NumMarines (0 to 10, or -1),
the mission's count and list, each pilot's side and vehicle (none, an elemental with each status, or an earlier
marine), the random seed and NextIdNumber, and compares the marines (every byte, their parts and actors), the pilots,
NumMarines, the seed, the mech lists, the Fatals and the heaps. The marines are kept, so `objectCache` fills (about
round 287 of 300): there the original's Fatal ("Too many Objects in World") and the port's two reports (that, then
"Couldnt create Marine") are compared, then the marines that round made before it, the lists and the heaps, and the
run ends. The other guards are `tests/test_buildings_bounds.cpp`'s
(`buildings_marines_none_made`).
