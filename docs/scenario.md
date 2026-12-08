# Scenario

`mission\Scenario` (the original's `L:\mcx\mission\Scenario.cpp`, the global `scenario` at `0x00809404`), the
mission's own object: its ABL module, its objectives and their timers, its areas, its pilots, the turn and the clock.
`src/mission/scenario.cpp` has the sixteen functions MC1-135 ported; `src/mission/scninit.cpp` has the first two
sections of `Scenario::init` (MC1-186, "Loading a mission" below). The rest of `init`, `destroy` and the rest of the
file are not ported yet, so a `Scenario` is filled in by whoever makes one (the tests; `gui/debugstart.cpp`'s map
viewer). `events.scenario` is a `Scenario*`.

## The fields

The port's object is not the original's layout (its pointers are 64 bits); each field names the original's offset in
`src/mission/scenario.h`. Read by the sixteen functions: the module (+0x1b4), its parameters (+0x1b8), the network
message handler (+0x1bc), the pilots' count and array (+0x214, +0x218: indexes 1 to the count, `0x738177`), the areas'
count and array (+0x230, +0x234), the objectives' count and array (+0x240, +0x248), the music tune (+0x25c, a byte),
the time limit (+0x290), the two time warnings' flags (+0x294, +0x298), the noise and its odds (+0x29c, +0x2a0) and
the two turn counts (+0x2a4, +0x2a8). `sensorShapes` (+0x260), `alwaysRevealed` (+0x288) and `godMode` (+0x289) are
the interface's.

An objective is 0x70 bytes (`lea edx,[8*eax]; sub edx,eax; shl edx,4`, `0x737ec2`): its name (setupBonus's text, 0x50
bytes), type +0x50, timer +0x54 (seconds, a float; 0 for none), status +0x58, position +0x5c to +0x64 and resource
points +0x68. A free slot has the status `0xffffd8f1` (`0x738046`).

## Objectives

`setObjectiveStatus`, `setObjectiveType`, `setObjectivePos` and their checks index the array by a signed compare with
the count (`0x737eb6`): a negative or past-the-end index gives `0xfaaf000c` from a setter (nothing from `setObjectivePos`)
and `0x270f` from a check (`0x737f1c`, `0x737f9c`).

**Timers.** An objective's timer is the application's timer `0x49f1 + index` (`0x737dd9`), owned by the application
object itself, event type `0x1405`, scenario-timed (the last argument, 1). `setObjectiveTimer` removes the one there and
adds a new one of the milliseconds truncated by `_ftol`. `startObjectiveTimers` starts every objective whose timer is
above zero (a NaN or negative one is not started), at its seconds times 1000 as a float (`0x737d90`); `run` calls it
while the turn is 1 or less (`0x73696e`). `checkObjectiveTimer` answers the seconds left as a float: the timer's last
plus its interval (`0x737e53`), less the scenario time times 1000, truncated by `_ftol`, read back as an unsigned 32-bit
number (the high word stored 0, `0x737e7f`) and times 0.001 (`0x737e89`): a timer already past due answers a huge
number. The timer's `last` is the scenario time truncated to whole seconds, not milliseconds (`aTimerManager::AddTimer`
with the scenario-timed flag), so the answer for a timer just set is its interval less 999 times the scenario time in
seconds; kept.

**Bonus.** `setupBonus` takes the first free slot (reading up to element 9: an array of 10 is needed, `0x738056`),
asserts it is below 9, and fills it: status 1, type 3, resource points the tonnage left under the maximum
(`maxDeployTonnage - curDeployTonnage`) divided by `tonnageDivisor` (5) times `resourcesPerTonDivided` (200), and the
name from string `0x376` ("Drop Weight %d Tons Under Maximum") with the tonnage. `getResourcePoints` adds the resource
points of the first nine objectives whose status is 1, or of all nine once the mission is over (`mission->over`, +0x44,
`0x738017`), and answers 0 for a result of 3 or less (`0x737ffb`).

## The turn

`update` (`0x0072fa10`), each frame: a frame length of zero or less (or NaN) becomes 0.05 and one above
`minFrameLength` (0.25) is cut to it; the scenario time grows by the frame length; the time since `MissionStartTime`
(a `timeGetTime` stamp, set when the music starts) makes `runningTime`, which is `actualTime` in a network game,
the scenario time otherwise. With a time limit above 0, Betty's sample 8 plays and flag +0x294 is set once less
than 120 seconds are left, sample 7 and +0x298 under 30 (`0x72fb1c`, `0x72fb5a`). The turn advances and `nextStep`
and `prevStep` clear; before turn `turnsA + turnsB` the noise is on, its odds ten times the turns left; at it, the
noise is off and, on the first frame (`startMusic`), the static noise stops, the mission's music tune plays, the cursor
shows and `MissionStartTime` is stamped.

`run` (`0x007368b0`) does the update, then the cameras, the terrain (vtable +0x18), the craters, the move paths, the
trains (if any), the objects, the three teams' sensors (vtable +0x20; the allied team if there is one), the potential
contacts and, while `collisionSwitch` is set, the collisions. A network game also runs the module's script with
`CurMultiplayCode` and `CurMultiplayParam` at 0; the server takes the script's answer as the result and sends it
when it is not 0, a client takes the server's. A paused game updates the cameras only. `render` draws the cameras
into the window after turn 1. `handleMultiplayMessage` runs the module's message function with the code and the
parameter in `CurMultiplayCode` and `CurMultiplayParam`. `checkAnyoneInCombat` sets `inCombat` when a pilot with a 0 status
(+0x34) has a target that is not on its side and not side 0 and is not disabled (vtable +0xb8).

`objectInArea` is never called; preserved. Its test reads `[ebp-0x10]` as the area's size (`0x737cd9`, `0x737d0c`),
a stack slot nothing sets.

## Parts (MC1-136)

A mission's parts are a table (`+0x224`, 0x58 bytes each in the original; the port's is larger, so it is a
`heapObjectNew` block of the original's size, as the pilots' table at `+0x218`). A part is an object number, a
side, a place and a pilot. Its fields: the object (+0), its number (+4), the paint scheme (+8; -1 takes the pilot's),
awake (+0xc), on the map (+0x10), destroyed (+0x14), the position (+0x18), rotation (+0x28), gesture (+0x2c),
alignment (+0x30), team (+0x31), the commander (+0x34), the control (+0x3c, +0x40), the profile (+0x44, 12 characters),
the pilot's index (+0x50) and the unit number (+0x54).

- **`createPartObject`** (`0x007371b0`): does nothing for a destroyed part or one that has its object. It makes the
  object, loads its profile when the part names one (`NONE` is none; a profile the install can't open is tried in
  `data\save\temp\`), sets the pilot, side and weapon ratings of a mech, ground vehicle or elemental, the control,
  position and frame (the rotation in degrees, turned about Z), a mech's or elemental's gesture, and the part number
  at the object's +0x8. In a network game it adds a mover to the rosters (`addToMoverRoster`,
  `addToPlayerMoverRoster` for the part's commander, `addToLocalMovers` when that commander is the local player).
  A part held back (`onMap` 0) goes to `scenarioObjectList`; any other goes to `objectList`, or for a mover to the Clan
  or Inner Sphere mech list by its alignment, and onto the object map.
- **`createScenarioObject`** (`0x007379d0`): finds the object held back under an id (0x200 to 0xfff), takes it off its
  list and puts it on the map, with `createdPartRoster` marked created.
- **`destroyPartObject`** (`0x00737bf0`): asks the object's type to handle its destruction, deletes it from
  `objectList`'s lists, and marks the part destroyed, asleep and off the map. The part keeps its object pointer, now
  dangling. A held-back object is not on those lists, so it is not deleted.
- **`destroyWarriors`** (`0x007370f0`): destroys each pilot and its tactical orders, frees them, then the table.
- **`destroy`** (`0x00736a50`): everything the mission made, in the order of the asm: the objectives' timers
  (`aSystem::RemoveTimer`, `0x6155f0`, called at `0x736a71` for the ids `0x249f1` up to `0x249f1` plus the count at
  `+0x240`, the loop `0x736a69` to `0x736a85`); then the collision system (`0x736a87`), the element list
  (`0x736aca`), the crater manager (`0x736b12`), `land` (`0x736b39`), the held-back objects' queue, the sensor
  system (`0x736bd9`), the contact manager (`0x736c05`), the object type table (`0x736c2b`), the trains (`0x736c50`),
  `tempBuffer` (`0x736c84`), the commanders (`0x736d05`), the three sides (`0x736d4c` to `0x736dc8`), the objectives
  and the six sensor shapes, the smoke manager (`0x736e7c`), the appearance types (`0x736ea2`), the sprite manager
  (`0x736ed9`), the camera list (`0x736f15`) and `eye` (`0x736f4e`), the parameters (`0x736f75`), the palette
  (`0x736f8d`), the maps (`0x736fb9` to `0x737039`), the move manager (`0x737039`), the fires' block (`0x737059`),
  the pilots (`destroyWarriors`, called at `0x737072`), the module (`0x737083`), the open list and the waypoint
  markers. The open list's destroy (`0x6c5480`) is called twice, at `0x7370a2` and `0x7370b3`: once under the test
  of the global at `0x73709e` and again, after the global is read again (`0x7370a7`), before its block is freed
  (`0x7370b9`); the port does both. It reports ` X already NULL ` (an Assert, `0x644250`) for each sub-system that
  isn't there and goes on; a world global that is already null is let be, and the rest are tested as the original
  does (the ones with no Assert too).

Ground vehicles, elementals and buildings are driven by the test; a mech is not (its appearance isn't in the test world).
The network game's rosters (`MultiPlayer`, `0x006059c0`, `0x00605a20`, `0x00605960`) and the local player
(`MPlayer+0x2f4`) are `scenarioHooks`.

## Loading a mission (MC1-186, MC1-195, MC1-196, MC1-197, MC1-198, MC1-199)

`Scenario::init` (`0x0072ff50`, 26,714 bytes, the exe's largest function) is ported in sections, each a member with
its address range, `Scenario::init` calling them in turn: A `initPrelude` (`0x0072ff50..0x0073031d`), B
`initGameSystem` (`0x0073031d..0x00730bb3`), C `initMissionFile` (`0x00730bb3..0x00731b55`), D `initWorldSystems`
(`0x00731b55..0x00732b6f`) and `initTerrain` (`0x00732b6f..0x007335eb`), E `initScript` (`0x007335eb..0x007345a7`),
F `initParts` (`0x007345a7..0x00735822`), G `initFinish` (`0x00735822..0x007367ae`), which returns init's 0. What the
sections share of `init`'s frame is `ScenarioInitState`: GameSys.fit's name (`ebp-0x74`) and the open file
(`ebp-0x9e0`), which `init` closes and deletes at `0x0073646f` and whose name it frees on leaving, the mission's name
(`ebp-0xd8`, used again by the later sections), the sensor shape file's name (`ebp-0x594`) and the mission script's
(`ebp-0x12c`), both freed only when `init` returns.

A, the prelude:
- `TacOrderQueuePos` and `NumCameraDrones` to 0.
- `connect.shp` and `waypoints.shp` (shapesPath) read whole into `connectShape` (malloc) and `waypointMarkers` (the
  old one deleted first; FIX (A): new and delete for the original's malloc and delete, docs/fixes.md). A file that
  isn't there leaves its pointer as it was.
- `ABLi_init` with the exe's sizes (`AblSymbolTableHeapSize` and on, `0x007a5464..0x007a547c`: 0x19000, 0xa000,
  0x19000, 0x5000, 0x2800, 200, 100) and `ABLDebuggerPrintCallback` (`0x00759b30`, an empty function).
- The turn to 0, +0x238 to 0, a new `ObjectQueue` at +0x23c with the `DEFAULT_LIST_ID` list (block -1).
- `createdPartRoster` and `currentCreatorPart` cleared, then `UpdateDisplay(0, 1, 100, 1, 0)` and the static noise.

B, GameSys.fit (missionPath `gamesys.fit`), each read Asserted unless it has a fallback:
- `[General]`: MaxVisualRange (+0x278; `MaxVisualRadius` is it times 1.4142), FireVisualRange (+0x27c),
  MaxWeaponRange (+0x280), WeaponRange[3], DefaultAttackRange (75 when missing), BaseSensorRange (+0x284),
  VisualRangeTable[256]. Then `UpdateDisplay(0, 1, 30, 1, 2)`.
- The parts list (`compbas.csv`, objectPath) when there is none yet, with the range factor MaxVisualRange over
  MaxWeaponRange (0/0 gives the x87's negative NaN, `x87Result`) and BaseSensorRange.
- AlwaysRevealed (+0x288), GodMode (+0x289, 0 when missing), AlwaysDraw (`forceAlways`, 0), RevealTacMap
  (`drawRevealedTacMap`, 0), FootPrints (1), BonusTonnageDivisor, BonusPointsPerTon.
- `InitDifficultySettings` (`0x0072fe10`): `[DifficultySettings]` PlayerSkills, EnemySkills, PlayerWeapons,
  EnemyWeapons, SalvageChance (two each: easy, hard).
- The loaders, each failure Asserted: `loadMoverGameSystem` (docs/mover-settings.md), `loadMultiplayerGameSystem`
  (`0x00601230`, WarpFactor), `loadMechGameSystem` (`0x00674ac0`, docs/mechs.md "The rules file"), then
  `MechSalvageChance` from SalvageChance at easy (0) or hard (2), `loadGroundVehicleGameSystem` (`0x00669110`: its
  attacker move modifiers, critical hit table, collision thresholds, crash settings, sweeper time, walk speed and hill
  factor), `loadElementalGameSystem`.
- `[Mine]` (MineLayThrottle and MineSweepThrottle 50 when missing), `[Smoke]`, `[Fire]`.

A file or key that isn't there is Asserted and the load goes on: with no GameSys.fit at all the original makes 34
reports and reaches the end with every global as it was (the parts list made with NaN ranges).

C, the mission's .fit (missionPath, then saveTempPath when it isn't there; `scenarioFile`, +0x000, a `FitIniFile`
kept open for the later sections):
- `[Planet]` Setting into `CurPlanet` (no block: the planet as it was). Neither is ever reported: the Assert after
  the read tests the block's result, the read's not kept (`0x00730cec`). On planet 1 (Garrote, Desperate
  Measures) entries 9 to 143 of each of the five rows of `OverlayWeightTable` (0x2a3 each) are zeroed.
- `[PaletteSystem]` PaletteSystem, the palette's name (+0x1c0, up to 0x4f characters). The palette up (`gamePalette`)
  is kept at +0x210 and a new one made and loaded from that name, then `InitAlphaLookup` on its colors and
  `aSystem::activatePalette` of colors 10 to 255 (0xf6 of them). Then `UpdateDisplay(0, 1, 20, 1, 7)`. With no palette
  name (or no such palette) the original reads its colors from address 0: the disc's 108 mission files with a
  `[GameScale]` block all name one (`palette`, or `palettex` for 25).
- `[Teams]` AlliedTeam (a boolean). The three teams are made again (each old one's `destroy`, then a new 0x818-byte
  `Team`, its alignment set and `init(id, 0x80)`): the Clans (id 1, alignment -1, `TeamTable[1]`), the allies (id 2,
  alignment 1, `TeamTable[2]`) only when AlliedTeam is set, the Inner Sphere (id 0, alignment 1, `TeamTable[0]`). An
  old allied team is freed and `alliedTeam` cleared; `TeamTable[2]` is left as it was when there is none now. Then
  `UpdateDisplay(0, 1, 30, 1, 10)`.
- `[Artillery]` the four strike counts (+0x24c large, +0x250 small, +0x254 sensor, +0x258 camera; 0 when missing,
  with no report). Out of a network game: `homeTeam` is the Inner Sphere, 3 commanders with allies and 2 without, the
  player's (`HomeCommander`, the first) given the mission's strikes and the enemy's 999 of each. In one: 6
  commanders, `homeTeam` by `MultiPlayer` +0x2f8 (0 the Inner Sphere, 1 the Clans, anything else a Fatal that leaves
  it as it was), `HomeCommander` the one at the player's number (+0x2f4), no strikes given. Each commander is made
  with its 32 mover groups and numbered. Then `UpdateDisplay(0, 1, 30, 1, 13)`.
- `[Music]` scenarioTuneNum (+0x25c). `[GameScale]` WorldUnitsPerMeter, MetersPerWorldUnit, Duration (+0x244),
  CycleLength (+0x28c), SingleStep (`singleStepMode`, 0 when missing, no report) and VisualRangeTable (copied into
  `visualRangeTable` only when found; no mission on the disc has one).
- `[ElementSystem]` ElementHeapSize, MaxElements, MaxGroups: the element pool made with the heap size (doubled in a
  network game), then `ElementList` with twice the elements and groups (four times in a network game). A heap size
  of 0 fails the pool, and 0 elements and 0 groups fail the list (an empty heap): both Asserted.

The original's palette leaves `maxFadeDelta` (+0x18) unset, so it holds whatever the heap held there.

D, the world, from the mission's .fit (`scenarioFile`), each read and start Asserted:
- `[SensorContactShape]` shapeName: `<name>.pak` from spritePath, else CDspritePath; its six packets read into
  `sensorShapes` (+0x260..+0x274, systemHeap).
- `[CraterSystem]` NumCraters, CraterShapeSize, CraterFile (15 characters): `craterManager` (systemHeap, 0x2c).
- `[CameraSystem]` CameraHeapSize (+0xc), CameraFileName (+0x10): `cameraList` and its `init`; `UpdateDisplay(0, 1,
  30, 1, 20)`.
- `[ObjectSystem]` ObjectHeapSize (+0x60), ObjectTypeHeapSize (+0x64), NumObjects (+0x68), ObjectFileName (+0x6c):
  `startObjects` (docs/objects.md).
- `[SpriteSystem]` SpriteHeapSize (+0xbc), SpriteFileName (+0xc0), SpriteManagerHeapSize, SpriteDataHeapSize,
  ShapeFileName; `[SpriteManager]` LegHeapSize, TorsoHeapSize, RightArmHeapSize, LeftArmHeapSize, TotalMechs (read,
  never used). The shapes' heap is the manager's size and the four parts' added up, then doubled when
  `use90PixelSprite` is set, the machine has at least 60,000,000 bytes (`memoryStatus->dwTotalPhys`) and neither
  `force32MB` nor `force16MB` is; else half again with 90-pixel sprites, at least 32,000,000 bytes and no
  `force16MB`; else halved (`sar`). `spriteManager->init(that, SpriteDataHeapSize, ShapeFileName)`.
- `appearanceTypeList` (`new`, its heap pointer cleared) and `init(SpriteFileName, SpriteHeapSize)`.
- `sensorSystemManager` (objectCache) and its `init` on GameSys.fit; `potentialContactManager` (systemHeap, 0x1c,
  not its own operator new) and its `init` on the mission's file; `UpdateDisplay(0, 1, 20, 1, 25)`.
- `smokeManager` (systemHeap, 0x24) and its `init`: no memory returns `0xdcdc0017` and a failed `init` returns its
  result, from `init` itself, with no report and nothing more made; `UpdateDisplay(0, 1, 30, 1, 35)`.
- `collisionSystem` and its `init`; `UpdateDisplay(0, 1, 30, 1, 37)`.
- `[TerrainSystem]` TerrainFileName (+0x110): `land` (a `Terrain` in objectCache, 0x30) and `init(name)`;
  `UpdateDisplay(0, 1, 30, 1, 50)`. `GameMap` and its `init` from `<name>.dat` (terrainPath); `UpdateDisplay(0, 1,
  30, 1, 60)`. `GameObjectMap` on it, `PathManager`, `PathFindMap` (`SimpleMovePathRange * 2 + 1` square),
  `GlobalMoveMap` from `<name>.gmm`; `UpdateDisplay(0, 1, 30, 1, 65)`. `land->updateAllObjects()`; `UpdateDisplay(0,
  1, 30, 1, 70)`.

`init`'s second argument, a terrain's file name, skips TerrainSystem: `_splitpath`'s file name goes into +0x110, the
terrain is made and loaded, and the maps, the paths and `updateAllObjects` are skipped (`0x007335eb`). The game's one
call (`Mission::StartScenario`, `0x0072bb16`) passes 0.

D's quirks:
- The AppearanceList's Assert tests the list's pointer, not `init`'s result (`0x007328ae`); the sensor system
  manager's has code 0. `ScenarioMap::init`, `GlobalMap::init`, `ObjectMap::init` and `MovePathManager::init`'s
  results aren't checked.
- shapeName, CraterFile and the five sprite part sizes are `init`'s locals, never set before D: a missing key leaves
  the stack's leftovers (the port's start empty and at 0, docs/fixes.md).
- Where the original crashes: no object heap (no `[ObjectSystem]`, no ObjectFileName or its file: the terrain's
  `UserHeap::malloc`, `0x0064803d`; no ObjectHeapSize: `SensorSystemManager::init`, `0x00659812`) and no sprite shape
  file (no `[SpriteSystem]` or SpriteHeapSize: `PacketFile::readPacketOffset`, `0x0064d217`). The port skips what
  wasn't made.
- mis0506's terrain, m0506 (TERRAIN.FST, no loose copy), has a global map in an older format (no 0x22569 version
  word): `GlobalMap::init` Fatals " Bad version number in Global Map ", which ends the game. Nothing in MISSION.FST
  names mis0506 (other files not checked).
- A terrain that couldn't load leaves +0x1c, +0x24, +0x28 and +0x2c as its objectCache block held them, and a camera
  file that couldn't be read leaves the list's count (+0x20) as its systemHeap block held it.

E, the script and the pilots (`initScript`):
- TacMapGifName (0x4f) is read from the block D left current, `[TerrainSystem]`; found, the tactical map's
  `setRevealedBitmap` (`0x007405f0`) reads `<name>.gif` from terrainPath, if it's there, and draws it into the map's
  window (its aPort at +0x560). Ten of the disc's missions name one (Achilles, Bakwoods, caldera, ...); no GIF of
  that name is on the disc (none loose, and the archives' one GIF is MISC.FST's palette picture), so the game never
  draws one.
- `[ABLibraries]` Library0, Library1, ... until one isn't there: each `<missionPath><name>.abx` through
  `ABLi_loadLibrary`; one that fails is a Fatal, " Cannot load ABL Library %s ". `UpdateDisplay(0, 1, 30, 1, 73)`.
- `[Script]` ScenarioScript (+0x160, 0x4f): the window's title becomes "<appName> -- <script>" (`0x00808fe0`,
  `SetWindowTextA` on `aSystem::window`, copied to WindowTitle). `UpdateDisplay(0, 1, 30, 1, 75)`. The script
  `<missionPath><name>.abl` is compiled (`ABLi_preProcess`, its handle at +0x1b0), its ABLModule made (no memory
  returns `0xfaaf000b` from `init`), started, named "Scenario" and set stepping (+0x3c = 1); the parameters
  (+0x1b8, a CRT block of 0xc) and `handlemessage` looked for in the module and its libraries (+0x1bc).
- `[Warriors]` CaptureChance (+0x21c, `uc`; 2 when missing or past 4), read again after the next keys (the same
  answer); NumWarriors (+0x214, `ul`: an `l` line isn't read), BrainParameterFile (0x3ff). `UpdateDisplay(0, 1, 30,
  1, 77)`. NumMarines = 0.
- Pilots: with any, a systemHeap table of NumWarriors + 1 (+0x218, entry 0 unused, all 0), then for each `[Warrior%d]`
  from 1: Profile (0x63), a MechWarrior (its five orders' `init`, then `init()`), loaded from
  `<warriorPath><profile>.fit` or, when that file isn't there, the save folder's copy (`saveTempPath`), its number
  at +0x18, Brain (0x7f) as its brain name (`setBrainName`, `0x006a2e70`), the brain `<warriorPath><brain>.abl`
  compiled and set (`setBrain`, `0x006a2ec0`: a module named "Pilot <name>" and its 17 alarm functions looked up),
  NotMineYet (+0x5c, 0 when missing).
- A brain parameter file, when named: `<warriorPath><name>.fit`, each pilot's parameters (`loadBrainParameters`)
  read from it, 1 to NumWarriors. No mission on the disc names one, and none sets NotMineYet. Of the disc's
  CaptureChance lines, 65 are 0, 4 are 3, and 1 each are 1 and 2.

E's quirks:
- " Error Starting Scenario Brain " reports the code of the last file read (ScenarioScript's), not the module's
  `init` result (`0x00733a1d`).
- Profile and Brain are `init`'s locals, kept from pilot to pilot: a pilot with no Profile or Brain line takes the
  pilot before's (the first pilot, the stack's leftovers: the port's start empty, docs/fixes.md).
- A profile in neither folder is Asserted, and the pilot `init` from the unopened file (" Could not load Warrior
  Profile "); a brain parameter file that isn't there is Asserted and each pilot's parameters read from it unopened
  (none set).
- Where the original crashes: no script (no `[Script]` block, no ScenarioScript or no file: a handle below 0,
  Asserted " Bad Scenario Script "; `ABLModule::findFunction` reads before the module registry's start,
  `0x006229db`) and a library that isn't there with a script that calls it (the Fatal, then the compiler's
  "Undefined identifier" and a read through 0, `0x00621b73`). The port leaves the module unstarted and
  `handlemessage` unlooked-for. The game ends at the Fatal.
- Five of the disc's missions don't load in the original: e3_0101, e3_0203 and mise303 have no `[ABLibraries]`, so
  their pilots' brain, pbrain.abl, calls orders.abx's `SetNotTargetingMod` undefined (line 94); mis0801 has none
  for its script's miscfunc.abi (`position`, line 288); mp0304's script includes MP3_4VAR.ABI, which isn't on the
  disc (line 57). Each is a compiler Fatal, which ends the game. mechcmdr1.fit lists e3_0101a, e3_0203, mise303
  and testmis1 as Scenario30 to 33, after the campaign's; whether the game reaches them is not checked. Nothing
  else on the disc names the five (the archives' and the install's files, the exe's strings).

F, `initParts`, makes the mission's units (`UpdateDisplay(0, 1, 30, 1, 80)` first, which E's test stops before):
- `[Parts]` NumParts (+0x220, `ul`); MoverRoster (`0x00808cec`, 0xe00 entries) cleared. With any parts, a systemHeap
  table of NumParts + 1 entries of 0x58 bytes (+0x224, entry 0 unused, all 0; " no RAM for Parts " Asserted), then
  for each `[Part%d]` from 1, `UpdateDisplay(0, 1, 30, 1, ftol(i / n * 10 + 80))` and its keys: ObjectNumber,
  ControlType, ControlDataType (`ul`), ObjectProfile (9), Pilot (`ul`), PositionX/Y/Z and Rotation (`f`), TeamId
  (`c`, +0x31, the alignment at +0x30: 0 and 2 the player's alignment 1, 1 the enemy's -1, else the Fatal " Bad TeamId for Part ", which
  ends the game), CommanderId (`c`, or an `l` line when there's no `c` one), Gesture (`ul`), PaintScheme (`l`, -1
  when missing), Velocity (`f`, +0x24), Active (+0x0c) and Exists (+0x10, `l`), MyIcon (`c`, the low byte of +0x38,
  read twice: `0x00734d6a`, `0x00734db6`) and Captureable (`b`, +0x54, 0 when missing). Each missing key but
  PaintScheme, CommanderId's `l` and Captureable is Asserted and left 0. InfluenceRadius (`0x007a1c30`) = -1 and
  InfluenceTime (`0x00809414`) = 0, then `createPartObject(i)`. `UpdateDisplay(0, 1, 20, 1, 90)`.
- `[Trains]`: a TrainManager (`trainManager`, `0x007e4958`, `init`), NumTrains (`l`); each `[Train%d]` from 0:
  NumCars (`l`, " Need at least one car in train..." Asserted below 1), a train (`CreateTrain`), and each Car%d from
  0 its part's object (" Illegal part number for train car " past NumParts, " Car in train block isn't a
  traincar! " when not class 0x1d) added (`AddCar`) and told its train and car number (`setPartId`, vtable
  +0x1d0). The first car's part sets the train: its target speed the Velocity, cut to the train's top speed
  (keeping its sign; a NaN becomes minus the top), and its direction `ftol(Rotation)`, which must be 45, -45, 135
  or -135 (else the Fatal " Train Rotation Invalid.  (must be 45,-45,135,-135) ", its code the rotation; a NaN
  passes: the comparisons are x87 `fcomp`, unordered taken as equal). `UpdateDisplay(0, 1, 20, 1, 92)`.
- `[Elemental Carriers]` Carriers (`l`); each `[ECarrier%d]` from 0: Carrier (`l`, a part number, " Illegal part
  number for elemental carrier " at NumParts or past: here `<`, where the trains' and buses' checks are `<=`), which
  must be a ground vehicle whose type is an ElementalCarrier (+0x8e8; " Illegal carrier object "), then
  Elemental0 to Elemental9 until one is missing: each must be an elemental (" Illegal elemental object "), set as
  the carrier's +0x8ec[e] and its carrier (+0x8d4). `UpdateDisplay(0, 1, 20, 1, 93)`.
- `[BusBlock]` Buses (`l`); each `[Bus%d]` from 0: Bus (`l`, a part number, " Illegal part number for elemental
  carrier " past NumParts: the carriers' message) a ground vehicle (" Illegal bus object "), then Passenger0 up to
  its seats (+0x924, at most 4) until one is missing: a pilot number (" Illegal passenger " past NumWarriors), that
  pilot (or 0 for number 0) its +0x914[p].

F's quirks:
- No vehicle has seats: the object types say `c Seats` (HBAPC 4, Light Transport 2, OBJECT2.PAK packets 402 and
  415) and `GroundVehicleType::init` reads `uc Seats` (`0x0064a8a0` builds "uc %s", `0x0078e388`), which doesn't
  match, so seats are 0 and a bus never reads a passenger. No mission on the disc has a `[BusBlock]`; only mis0205
  and mis0401 have trains and only testmis1 elemental carriers.
- Two more of the disc's missions don't load in the original, both ending in F: e3_0101a's parts 30 and 31 are
  object types 733 and 734, empty in OBJECT2.PAK (the Fatal `0xbeef0006` as the type's file is read, then
  " Couldnt create object number 733 ", then `createPartObject` reads through 0, `0x0073724f`); testmis1's global
  map doesn't fit in D (" Not Enough Memory for GlobalMap... "), and its first part's `ObjectMap::addObject`
  reads through 0 (`0x006bb567`). Each Fatal ends the game.
- Where the original reads through 0 or writes into the wrong object (the port skips it, docs/fixes.md): a part
  number whose entry has no object (a train car, a carrier, an elemental, a bus), a train car that isn't one (`AddCar`
  and the vtable call made on it anyway), a carrier that isn't a vehicle (its +0x8ec written), an elemental that
  isn't one (its +0x8d4 written), a bus that isn't a vehicle (its +0x924 read, +0x914 written), a part or pilot
  number past the table (read past its block), and a parts table that could not be made.
- Where the original crashes, in `createPartObject` (MC1-136's, the port guarded there): a part with no
  ObjectNumber (or no block of its own: its keys read as 0), whose object type 0 isn't made (" Couldnt create
  object number 0 ", then a read through 0 at `0x0073724f`); Pilot 0 or missing (pilot 0 is no pilot:
  `Mover::setPilot` writes through 0, `0x00687557`); a TeamId with no team: 2 in a mission with no allies, or a bad
  one after its Fatal (`Mover::setTeam`, `0x0068743a`).

G, `initFinish`, the objectives, the commanders' groups and the end:
- `[Objectives]` (" Could not find Objective Block " Asserted): TimeLeft (`l`, +0x290; -1 when missing), +0x294 and
  +0x298 to 0, NumObjectives (`ul`, +0x240, Asserted when missing, " Too Many Objectives " Asserted past 9, unsigned).
  Out of a network game the Inner Sphere team's +0x14 is 0 and +0x18 the count; in one, NumInnerSphereObjectives and
  NumClanObjectives (`ul`, each Asserted when missing, " Incorrect # of objectives " when they don't add up) split it:
  the Inner Sphere's +0x14/+0x18 0 and its count, the Clans' its count and theirs.
- With any objectives, a 0x3f0-byte systemHeap block (+0x248, " no RAM for Objectives "), zeroed: nine objectives of
  0x70 bytes. Before each, `UpdateDisplay(0, 1, 20, 1, ftol(i / n * 5.0 + 93.0))`; each `[Objective%d]` from 0
  (Asserted when missing, its code the objective's number, and read anyway): Name (`st`, 0x4f), Type (`ul`, +0x50),
  TimeLeft (`f`, +0x54), Status (`ul`, +0x58), each Asserted when missing (" Could not find Status in Objective
  Block" without the others' last space); Points (`l`, +0x68) and Radius (`f`, +0x6c) 0 when missing; +0x5c..+0x64
  (a position) -99.0. The slots past the count get Type and Status -9999 (`0xffffd8f1`).
- For each commander: `UpdateDisplay(0, 1, 30, 1, 98)`; `[Commander:%d]`, if there, sets its strikes from
  NumSmallStrikes, NumLargeStrikes, NumSensorStrikes and NumCameraDrones (`l`, 0 when missing). Then each
  `[Commander%dGroup:%d]` from group 0 until one is missing: Mates (`l[12]`, " could not find Mates in Group in
  Scenario File " Asserted); each mate above 0 is a part number whose object gets the part id `0x200 + commander *
  0x180 + group * 12 + slot` (`setPartId`, vtable +0x3c); a part held back (Exists 0) is added to
  `createdPartRoster` as not yet made; the object joins the commander's group (`MoverGroup::add`), and the group's
  first mate picks its point (`selectPoint(1)`) and sets the commander's team to the point's. Out of a network game
  commander 1's groups get `setDisbandOnNoPoint(0)`.
- The teams' rosters (`buildRoster`: clan, Inner Sphere, then allies when there are); out of a network game
  `HomeCommander->setLocalMoverId(0)`; `HomeCommander->addToGUI(1)`, and in a network game every other commander's
  `addToGUI(0)`. scenarioTime, MissionStartTime, runningTime and actualTime to 0; GameSys.fit closed and deleted;
  `UpdateDisplay(0, 1, 30, 1, 100)`.
- `eye` is `cameraList->activateAllReady()`; in a network game it follows MPlayer's +0x34 (`changeTarget`). Every mech
  on the Inner Sphere's and the Clans' mech lists gets `BattleMech::damageLoadedComponents`.
- An `[Output]` block sets +0x28a to 1; the mission file is closed and deleted. scenarioEndTurn -1, +0x2a8 10,
  startMusic 1; in a network game MPlayer's chat callback (+0x408) is `ScenarioChatCallback`, the server's
  check-ins (+0x39c, six) are cleared and `MultiPlayer::sendPlayerCheckIn` (`0x006067d0`) sends message 0x100f with
  the player and team (bytes 8 and 9, bytes 2..7 zeroed): the server hands it to its own `handleAppPlayerCheckIn`
  (`0x00601ea0`) with its player id (SessionManager +0xc8, then +0x184), a client to the server
  (`SessionManager::SendMessageToServerGuaranteed`, `0x007541b0`, 10 bytes). Both are MC1-171's network layer:
  `multiPlayerHooks` stand in. Noise +0x29c 1 and +0x2a0 100; `connectShape` freed.

G's quirks:
- The files' comments say "There can be a maximum of eight objectives"; the block holds nine and the Assert is past
  nine. Past nine, the original goes on writing objectives past its block (the port reads them and lets them go,
  docs/fixes.md).
- Mates is read into the same local for every group, and a group with no Mates line keeps the last group's (the
  first's, the stack's leftovers on the original: the port's start zeroed, docs/fixes.md), so its units are added to
  a second group.
- Where the original reads or calls through 0 (the port skips it, docs/fixes.md): no objectives block made, a mate
  past the parts table or whose part has no object, a commander, group or point that isn't there, a team or
  HomeCommander missing, no camera list, and `createdPartRoster` full (100).

`applyDifficultyWeapon` (`0x0072fd00`) is a shot's damage for the difficulty (`_WeaponShotInfo::init` calls it out
of a network game for the player's side's shots and for any mech, vehicle, elemental or turret, classes 2, 3, 4 and
0x1e): times PlayerWeapons or EnemyWeapons over 100
at easy or hard, then cut to quarter points (`ftol` of damage/0.25, so toward zero), then 0 below 0 (and for NaN) and
255 above 255. `GameDifficulty` (`0x007a5510`) starts at 1, normal, as in the exe's data.

The differential test runs the original's whole `init` from its start in Unicorn and stops it at each section's end
(`emu_start`'s until): A's at `0x00730324`, one instruction past its end, as until misses an address a stand-in
returns to (`0x0073031d`, after the static noise's), B's at `0x00730bae`, C's at `0x00731b50` and D's at
`0x007335eb` (`tests/differential/test_scninit_world.py`, past the last `UpdateDisplay` and the map file names'
destructors). The later sections' stories add their stops and their sections to `probe_si_run`. The original's
init runs on a stack below the test's helper calls' (theirs would overwrite its locals). After each run what C made
is freed as `Scenario::destroy` frees it, and systemHeap's free memory is zeroed on both sides: the original's freed
objects (its files, commanders and mover groups, kept in their blocks) leave bytes that the port's (beside their
blocks) don't, and a later block's unwritten bytes would show them.

## What isn't ported

`MultiPlayer` (`MPlayer`, `0x007a9e2c`): the network game's flags and calls are `scenarioHooks` (`mpHeld`, `mpResult`,
`processReceiveList`, `updateClients`, `sendEndScenario`, the rosters), and the real `MultiPlayer` (`isNetworkServer`,
`sendPlayerCheckIn`) for the server test; the check-in's network calls are `multiPlayerHooks` (MC1-171).
`timeGetTime` is `scenarioHooks.timeGetTime`. The ABL objective built-ins still call their own hooks
(`ablGameHooks`).

## Tests

`tests/differential/test_scninit.py` runs sections A and B on both sides (above) on the disc's files at each
difficulty, with each key with a fallback taken out and written in, each block renamed, each key line of B's blocks
taken out, the shapes missing and GameSys.fit missing, and compares the Assert reports, every global the sections
write, the Scenario's fields and queue, the shapes' bytes, the parts list, systemHeap and ABL's state at each stop.
C's runs go on to its stop: missions with and without a planet and with allies, the mission only in the save folder,
a network game as each side, a third side and the last commander, each of C's blocks (but PaletteSystem) renamed and
each of its key lines taken out, and SingleStep and a VisualRangeTable written in; they also compare the palette, the
teams, the commanders and the element list.
`tests/test_scninit_bounds.cpp` runs them on the port alone (a file of the test's, the files missing, each block and
key missing) and applyDifficultyWeapon's edges, plain and under ASan.

`tests/differential/test_scninit_world.py` runs A to D, one run to a process (nothing is let go after D): four
missions, the shapes' heap's seven memory cases, and on mis0101 each of D's blocks renamed and each of its keys taken
out but where the original crashes; `--all` runs every mission on the disc too (106: not mis0506, above). It stands in on both sides for
the interface's windows behind the cameras, the terrain's object blocks and tactical map (terrain.py's) and
`ObjectBlockManager::updateAllObjects` (counted), and sets the machine's memory past 2 GB. D's heaps are put at the
original's addresses (C's element pool and list are larger on the port), and D's unset locals at 0 on the original.
It compares the reports, the displays, A to C's globals and D's, the pointers D sets (as the block or heap address
they name), the Scenario's fields, every heap D makes field by field and byte for byte (less the blocks of objects
the port keeps beside them, live or let go, and free blocks), the camera list and its cameras (test_camera_list.py's)
and the terrain and scenario map (terrain.py's), or `init`'s result when the smoke manager ends it.
`tests/test_scninit_bounds.cpp` runs D on the port alone with none of its files, with only an object file, with each
block and key missing and with a terrain named to `init`, plain and under ASan.

`tests/differential/test_scninit_script.py` runs A to E the same way (its stop `0x007345a7`, the `UpdateDisplay`
call after the brain parameters): four missions, and on mis0101 each of E's blocks renamed and each of its keys taken
out but where the original crashes, a revealed-map picture (the palette picture, written as achilles' GIF), a
CaptureChance of 4 and 5, NotMineYet set, a profile only in the save folder and a brain parameter file; `--all` runs
every mission D runs too (101: not the five above; 116 runs in all). Both sides read system.cfg's ABL sizes (the exe's defaults overflow orders.abx's code
segment) and its warrior and sound paths; MISSION.FST's scripts, libraries and pilot files are written out loose
(the harness mounts no archive of missions). `SetWindowTextA` and `aSystem::window` are stood in for (the titles
recorded), the tactical map's window is a 160×120 pane on both sides, and the pilots' blocks are zeroed when
allocated on the original (the port's start zeroed). It compares A to D's state as before, E's globals (NumMarines,
the title, WindowTitle, the pilot count), the Scenario's fields, the script's name, the titles, the map's window, and
each pilot byte for byte (its brain and alarm functions among them; its pointers as the blocks they name). `tests/test_scninit_bounds.cpp` runs E on the port
alone: every key there, no script (its block, key or file), a library not there, a picture with no tactical map, no
pilots, and a brain parameter file not there.

`tests/differential/test_scninit_parts.py` runs A to F the same way (its stop `0x00735822`, F's end, the
"Objectives" block's push): four missions (mis0205 has the disc's train), and the cases the disc doesn't have, on
mcx0101 an elemental carrier (object type 419) with ten elementals and a vehicle that isn't one, buses (types 415 and
402, OBJECT2.PAK's Seats lines rewritten as `uc` so they have seats, and as on the disc with none) with passengers
0, the last pilot and others, and on mis0205 the train's speed past its top either way, within it and below 0, its
rotation each diagonal and 30 (the Fatal), and a train of no cars; on mis0101 each of Part1's keys taken out and
the Parts block renamed (and mis0205's Trains and Train0) but where the original crashes, TeamID 0, CommanderID as
an `l` line, PaintScheme, Captureable and MyIcon written in. `--all` runs every mission E runs but e3_0101a and testmis1
(above; 134 runs). The original reads the
object profiles (MISSION.FST's, written out), profilePath (system.cfg's), its strings through the LoadStringA
stand-in and UnitX/Y/Z (`0x007d8f30`, a static initializer's); each new mech's, vehicle's and elemental's block is
zeroed on the original (the port's start zeroed). It compares A to E's state, the parts table byte for byte,
InfluenceRadius and InfluenceTime, every object made byte for byte in the original's layout (mechs, vehicles and
elementals as test_mechs.py, test_gvehicles.py and test_elementals.py lay them out, train cars as test_trains.py;
their pointers as the blocks they name, the carriers' elementals and the buses' pilots among them), the train
manager and each train with its cars in order. `tests/test_scninit_bounds.cpp` runs F on the port alone with parts
whose objects can't be made, named by trains, carriers and buses and by numbers past the table, and with no parts.

`tests/differential/test_scninit_finish.py` runs A to F as the parts test, then the original on to init's return
(with the global scenario, `0x00809404`, set first as `Mission::StartScenario` sets it before calling init) and the
port's `initFinish`: mis0101, and on it no objectives, four of three blocks, nine, TimeLeft written in, the
Objectives block and Objective1 renamed, Points, Name, Type, TimeLeft and Status taken out and Radius written in,
the commanders' strikes, an Output block, Mates with 0, below 0 and gaps, parts held back, a group for commander 0
of commander 1's units, a group with no Mates and one renamed, and four network games (server and client, the
objective split missing, matching and not). `--all` runs every mission F runs. The interface's `setPoint` and
`AddMech` (test_mover.py's stand-ins), F's network rosters (`addToMoverRoster`, `addToPlayerMoverRoster`,
`addToLocalMovers`, untested before) and the check-in's two network calls are stood in on both sides and their
calls compared. It compares F's state, init's result, the displays, the Scenario's G fields, the objectives' block
byte for byte, the teams' +0x14/+0x18 and rosters, `createdPartRoster`, every commander's groups (block, id,
movers, point, disbandOnNoPoint), the commanders' strikes and teams, the clock globals, `eye`, and the check-in's
message, `checkedIn` and chat callback. `tests/test_scninit_bounds.cpp` runs G on the port alone with eleven
objectives, with no objectives and mates naming parts with no object, none or past the table, in a network game
with no clan team, a commander, HomeCommander or camera list, and the check-in with no message buffer.

`tests/differential/test_scenario_parts.py` creates and removes each kind of object from a mission's parts on both
sides (ground vehicles, elementals, buildings, tree buildings, held back or on the map, with and without a profile, in
and out of a network game), runs destroyWarriors on tables of pilots, and runs destroy on a world with the sides and
the commanders, with objective timers started (the ones for the objectives are gone after, the ones before and past
them stay). It also asks createPartObject of the port alone for a part with no pilot, an object with no appearance
and a mech with no home team (stand-in types, `StandType` in `tests/probe_scenario_parts.cpp`): the original reads
and writes through 0 there. `tests/differential/test_scenario.py` runs the original's and the port's objective, timer, bonus, area and update
functions on the same random worlds (`tests/probe_scenario.cpp`). `tests/test_scenario_bounds.cpp` runs what the
original does through null.
