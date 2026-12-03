# The porting order

The order in which the original's code is ported, built from which code calls which. The rule (decision 24): port
play-identical first, following the original's structure, from the leaves up, so that each piece can be checked
against the original before what stands on it is ported. Where the original's layers call upward, the earlier code
calls the later one through a stand-in, a **hook**, until the later step arrives.

The tables are made by `python3 -I tools/analysis/deps.py` from the full disassembly (`analysis-output/mcx.asm`)
and rewritten in place; the text around them is written by hand. Inputs: the module map (`module-map.md`), the
platform inventory (`platform.md`), the classes' layouts (`class-layouts.md`, MC1-23) and MechCommander 2's file
matches (`mc2.md`).

## How the calls were counted

A node is one object file of the original build, as the debug information names it. Code in object A that calls or
jumps into object B, or takes the address of one of B's functions (a callback), makes an edge A → B. Two kinds of
code are moved to where they belong, so they don't tie unrelated objects together:

- **Inline functions from headers** (529, such as `vector_3d`'s constructor) are emitted by the compiler in
  whichever object used them first. Each header becomes a node of its own.
- **Methods without line information** (copies emitted where they were used, such as `TacticalOrder`'s
  constructor inside `multplyr.obj`) go to the object that holds most of their class's methods.

The C runtime and the import libraries' stubs are left out: the port links a modern runtime, and the platform calls
are `platform.md`'s. The VFX library (`vfx.lib`) is kept, since it is ported.

## What the graph shows: one big ring

The game doesn't divide into clean layers. 150 of its 252 objects and headers call each other in one ring: every
part of the game reaches every other through some path. Only the base library, the drawing primitives and many
headers sit below it, as true leaves.

<!-- deps: rings -->
| Unit | Objects | Layer | Folders |
|---|--:|--:|---|
| 1 | 150 | 3 | Object (44), logistics (15), abl (14), Engine (13), sprite (11), gui (10), Lib (8), LinkUp (6), Game OS/Sound Renderer (4), Terrain (4), ai (4), (root) (3), iface (3), Appear (2), Camera (2), Sound (2), mission (2), Color (1), Vfx (1), network (1) |
<!-- /deps -->

<!-- deps: layers -->
| Layer | Objects | Folders (objects) |
|--:|--:|---|
| 0 | 76 | Object (37), Lib (11), Vfx (5), sprite (5), LinkUp (4), gui (3), Appear (2), logistics (2), vfx.lib (2), Camera (1), Engine (1), Terrain (1), compiler headers (1), iface (1) |
| 1 | 6 | Object (2), Vfx (2), Lib (1), sprite (1) |
| 2 | 1 | Lib (1) |
| 3 | 150 | Object (44), logistics (15), abl (14), Engine (13), sprite (11), gui (10), Lib (8), LinkUp (6), Game OS/Sound Renderer (4), Terrain (4), ai (4), (root) (3), iface (3), Appear (2), Camera (2), Sound (2), mission (2), Color (1), Vfx (1), network (1) |
| 4 | 18 | Object (8), gui (3), sprite (2), (root) (1), Appear (1), LinkUp (1), ai (1), iface (1) |
| 5 | 1 | gui (1) |
<!-- /deps -->

So the order can't come from the graph alone. It is the module map's layering (base library, drawing, shell,
engine, game, screens) checked against the calls: the steps below are the order with the fewest calls back, and
those calls are the hooks.

## The steps

<!-- deps: steps -->
| Step | What | Folders | Objects and headers | Calls back to later steps |
|--:|---|---|--:|--:|
| 1 | Base library: files, archives, LZ, FIT, heaps, the compiler's inline headers | Lib, compiler headers | 22 | 1 |
| 2 | Drawing primitives, fonts and palettes | vfx.lib, Vfx, Color, font.obj | 12 | 4 |
| 3 | The application shell: window, screen, timers, input; sound and music | gui, lport.obj, Game OS/Sound Renderer, Sound | 24 | 49 |
| 4 | The 2D engine: sprites, appearances, terrain, camera | Engine, sprite, Appear, Terrain, Camera | 45 | 40 |
| 5 | The game world: objects, mechs, weapons, AI, ABL scripts, the in-mission interface, the mission | Object, ai, abl, iface, mission | 117 | 102 |
| 6 | Logistics and menus: the screens between missions, start-up | logistics, (root) | 20 | 143 |
| 7 | Multiplayer | network, LinkUp | 12 | 0 |
<!-- /deps -->

A step names folders, and moves a few single objects where they are used: `font.obj` (in `Engine`) goes with the
drawing primitives, since the shell prints with it; `lport.obj` (in `logistics`) is the shell's own window class.
Two leaf functions of `main.obj` are ported with step 1, since they are called from every level: `cLoadString`
(the string table) and `AssertTest`. The rest of `main.obj` is the crash reporter, replaced (`fixes.md`).

### 1. The base library

`Lib/`: files and the FastFiles (`File`, `FastFile`), LZ, packet files (`PacketFile`), FIT files
(`FitIniFile`), the heaps (`HeapManager`, `UserHeap`), memory routines and sorting. Pure code with clear inputs and
outputs: the first differential tests, against the original running in Unicorn, over every file on the disc. Its
one call back is `vector_constructor_iterator`, a compiler helper.

- First: **MC1-24**, the FastFiles, `File::open`'s search order and `LZDecomp`.
- Then: `PacketFile`, `FitIniFile` (the rules in `mcgng.md`), the heaps (`VirtualAlloc` becomes plain
  allocation, a FIX (A)), `Lib/Routines` (MMX paths become the plain ones, `platform.md`).
- Epic: **MC1-13, file formats.**

### 2. Drawing primitives, fonts and palettes

`vfx.lib` (65 functions in assembly, `vfxa.asm` and `vfx3d.asm`, ported from their behavior), the VFX C++ around
them (`Vfx/`: shapes, polygons, the map drawing), `font.obj` and `Color/` (palettes, color tables). Everything here
draws into memory buffers (`PANE`, `WINDOW`, `docs/debug-types.h`), so each function is checked pixel for pixel
against the original in Unicorn. The shape formats (`SHAPEHEADER`) are read here. Its calls back: `Color` sets the
palette through `aSystem::activatePalette` (4 sites).

- Epic: **MC1-14, the engine layer** (its first part), and MC1-13 for the shape and palette formats.

### 3. The application shell, sound and music

`gui/` (`aSystem`, the window and its messages, the screen and `UpdateDisplay`, the event objects, the timer
manager), `lport.obj`, the sound renderer (`Game OS/Sound Renderer`) and `Sound/` (`SoundSystem`, the music). This
is where SDL 3 stands in for DirectDraw, DirectSound, the window and the input (`platform.md`), each call a FIX (A),
one to one. Most of it is checked by behavior, not in Unicorn: what reaches the screen and the speakers.

- **The timer thread** (`platform.md`): only `MouseTimer` runs on its own thread, every 50 ms, drawing the
  full-screen cursor (under `MouseCritSec`) and refilling the streaming sound channels (under `SoundCritSec`). The
  port keeps that structure: an SDL timer at the same rate, the two critical sections as SDL mutexes, and the
  DirectSound buffers as stand-ins that `SoundChannel::ServiceBuffer` refills as written. `SoundTimer` is never
  created in the original and isn't ported.
- **Smacker** (`aSmackerWindow`) is in `gui/`; its decoder replaces `smackw32.dll`. Epic **MC1-17, video and
  music**, alongside.
- Its calls back are the shell's reach into the game: the three entry points through which it hands over to the
  game (`systemInit`, `userInit`, `userDestroy`), the multiplayer chat and session checks in the main loop,
  `InterfaceObject::handleEvent`, and a few debug commands (`RevealAll`, `HealAll`, `killHomeTeamTargets`). Each is a hook.
- Epic: **MC1-14**, its main part.

### 4. The 2D engine

`Engine/` (sprites, the object queue's drawing), `sprite/`, `Appear/` (appearances: how an object looks and
animates), `Terrain/` and `Camera/`. Math and drawing again, so Unicorn checks most functions (the camera's
projection, terrain lookups, sprite frames). Its calls back are into the game world: the terrain asks
`SensorSystem` for ranges and the `InterfaceObject` for the selection, and the camera renders the `ObjectQueue` and
the `Scenario`. Those are the hooks into step 5; the step's own display can be checked with a map and no units.

- Epic: **MC1-14**, its last part.

### 5. The game world

`Object/` (every game object: `BaseObject` > `GameObject` > `BigGameObject` > `Mover` > `BattleMech`,
`GroundVehicle`, `Elemental`, buildings, turrets, weapons, sensors, the pilots), `ai/` (orders, pathfinding, the
tactical AI), `abl/` (the ABL script interpreter), `iface/` (the in-mission interface and its controls) and
`mission/` (the scenario: objectives, the mission's run). The largest step, 117 objects, and the heart of the ring.

The classes' layouts (`class-layouts.md`, MC1-23, and `docs/game-types.h` in the Ghidra project) make the objects'
functions testable in Unicorn: a test lays out an object as the original does and compares what the function
leaves in it. The order inside the step, from the calls between its folders:

1. **The ABL interpreter** (`abl/`): it reaches the game only from its built-in functions (`Ablxstd.obj`), which
   are hooks until the objects arrive, and from its debugger (`ABLDBUG.OBJ`), which draws through the shell. Its parser and executor are checked against the original on every script on the disc.
2. **The objects and the AI together** (`Object/`, `ai/`): they call each other freely. By class, base first: `BaseObject`, `GameObject`, `BigGameObject`, then the parts (weapons, sensors,
   heat, armor), then `Mover`, then the three kinds of movers, then the pilots (`MechWarrior`), then the AI.
3. **The in-mission interface** (`iface/`).
4. **The mission** (`mission/`), which calls everything: it comes last, and with it the first mission plays.
   Its load carries a check from MC1-48: whether a mission's load frees any list-heap block before the gates and
   pop-up turrets are made, so a gate or pop-up turret could land on a used block and be tinted (`appearance.md`, "A pop-up's
   tint"); if real missions do, the bug-fix switch gives the fresh block's look (no table). The same check covers a
   building's tile (`appearance.md`, "A building's tile": a reused block's tile of 1 to 9 names an empty stand-in).
   And a second: whether the game ever runs a frame of no time. If it does, VFX `update`'s " Frame Count wrong"
   Fatal (`appearance.md`, "VFX appearances") can stop a player's game over a float rounding a hair, and it becomes
   a FIX (bug) behind the switch.

Its calls back: the multiplayer messages the objects send in a network game (`MultiPlayer::addWeaponHitChunk`
and others), which are hooks that do nothing in a single-player game, and the mission's calls to the logistics
screens between missions.

- Epic: **MC1-15, game logic.**

### 6. Logistics and menus

`logistics/` (the mech lab, pilots, purchasing, salvage, briefings and debriefings, the save screens) and the root
folder (`logmain.cpp`: the main menu; `HonorB.cpp`: start-up; `main.cpp`). With it, a whole campaign plays. Checked
by screen and by save files (a save made by the port loads in the original, and the reverse).

- Epic: **MC1-16, front end.**

### 7. Multiplayer

`network/` and `LinkUp/` (`MultiPlayer`, `SessionManager` over DirectPlay). Every call into it from the earlier
steps is a hook that a single-player game never takes, so it can wait. DirectPlay has no SDL stand-in: what
replaces it is decided when we get there (MC1-19).

- Epic: **MC1-19, multiplayer.**

## The hooks

Every call from a step into a later one, by the function called. The ones to stand in for while the earlier step is
ported and tested; the step that ports the callee removes them.

<!-- deps: hooks -->
| From step | Caller folder | Calls (step) | Sites | Functions called (sites) |
|--:|---|---|--:|---|
| 1 | Lib | network (7) | 1 | ``vector_constructor_iterator'` (1) |
| 2 | Color | gui (3) | 4 | `aSystem::activatePalette` (4) |
| 3 | gui | network (7) | 16 | `MultiPlayer::playersInSession` (3), `MultiPlayer::processReceiveList` (3), `MultiPlayer::init` (2), `MultiPlayer::sendChat` (2), `MultiPlayer::createSession` (1), `MultiPlayer::destroy` (1), and 4 more |
| 3 | gui | iface (5) | 9 | `InterfaceObject::handleEvent` (3), `DeadEye` (1), `HealAll` (1), `InterfaceObject::InterfaceObject` (1), `InterfaceObject::destroy` (1), `InterfaceObject::init` (1), and 1 more |
| 3 | gui | LinkUp (7) | 5 | `SessionManager::GetPlayer` (3), `SessionManager::ProcessMessages` (1), `SessionManager::SendMessageToGroupGuaranteed` (1) |
| 3 | gui | Object (5) | 3 | `MiscTerrainObject::getScreenPos` (1), `disableHomeTeamTargets` (1), `killHomeTeamTargets` (1) |
| 3 | gui | (root) (6) | 3 | `systemInit` (1), `userDestroy` (1), `userInit` (1) |
| 3 | gui | Terrain (4) | 3 | `RevealAll` (1), `TacticalMap::handleChatMessage` (1), `TacticalMap::scrollMap` (1) |
| 3 | gui | logistics (6) | 3 | `SMUTI::process` (2), `destroyAllFITFiles` (1) |
| 3 | Sound | Terrain (4) | 3 | `VideoWindow::SetStar` (2), `TacticalMap::GetVideoRect` (1) |
| 3 | gui | Camera (4) | 2 | `Camera::inverseProject` (1), `Camera::scrollCamera` (1) |
| 3 | gui | Engine (4) | 1 | `writeTGA8Bit` (1) |
| 3 | Sound | mission (5) | 1 | `Scenario::checkAnyoneInCombat` (1) |
| 4 | Terrain | Object (5) | 18 | `SensorSystem::getSkilledRange` (5), `SensorSystem::enabled` (4), `BaseObject::destroy` (1), `BaseObject::operator_delete` (1), `BaseObjectWatcher::free` (1), `ObjectBlockManager::destroy` (1), and 5 more |
| 4 | Terrain | iface (5) | 6 | `InterfaceObject::CallStrike` (2), `InterfaceObject::IsSelected` (2), `InterfaceObject::AnySelected` (1), `InterfaceObject::JumperSelected` (1) |
| 4 | Camera | Object (5) | 4 | `ObjectQueue::render` (2), `ObjectQueue::findObjectFromPart` (1), `ObjectQueue::findObjectId` (1) |
| 4 | Terrain | ai (5) | 4 | `TacticalOrder::destroy` (3), `TacticalOrder::init` (1) |
| 4 | Camera | iface (5) | 2 | `InterfaceObject::HideTags` (1), `InterfaceObject::handleEvent` (1) |
| 4 | Engine | ai (5) | 2 | `ScenarioMap::worldToMapPos` (1), `ScenarioMap::worldToMapTilePos` (1) |
| 4 | sprite | Object (5) | 1 | `BattleMech::createJumpFX` (1) |
| 4 | Camera | mission (5) | 1 | `Scenario::render` (1) |
| 4 | Camera | LinkUp (7) | 1 | `SessionManager::GetStats` (1) |
| 4 | Terrain | mission (5) | 1 | `Scenario::checkObjectiveTimer` (1) |
| 5 | Object | network (7) | 27 | `MultiPlayer::addWeaponHitChunk` (12), `MultiPlayer::addMineChunk` (8), `MultiPlayer::addLightOnFireChunk` (4), `MultiPlayer::addArtilleryChunk` (1), `MultiPlayer::addPilotKillStat` (1), `MultiPlayer::addToTurretRoster` (1) |
| 5 | mission | (root) (6) | 25 | `Logistics::showLogScreen` (6), `Logistics::init` (4), `Logistics::getCurrentMission` (3), `Logistics::destroy` (2), `Logistics::loadCampaign` (2), `Logistics::setUpBriefingScreen` (2), and 5 more |
| 5 | mission | network (7) | 15 | `MultiPlayer::processReceiveList` (4), `MultiPlayer::addToLocalMovers` (1), `MultiPlayer::addToMoverRoster` (1), `MultiPlayer::addToPlayerMoverRoster` (1), `MultiPlayer::destroy` (1), `MultiPlayer::leaveSession` (1), and 6 more |
| 5 | iface | network (7) | 9 | `MultiPlayer::sendPlayerOrder` (7), `MultiPlayer::sendPlayerArtillery` (1), `MultiPlayer::sendPlayerMoverGroup` (1) |
| 5 | mission | logistics (6) | 7 | `CancelToMPlayer` (1), `MissionLogisticsBridge::missionResultsStartingFitWriter` (1), `ReusableDialog::activate` (1), `ReusableDialog::setText` (1), `ReusableDialog::setTwoButton` (1), `lButton::setDownPicture` (1), and 1 more |
| 5 | mission | LinkUp (7) | 7 | `FLinkedList<char>::Del` (5), `SessionManager::GetPlayerNumber` (2) |
| 5 | iface | LinkUp (7) | 6 | `SessionManager::GetPlayerNumber` (6) |
| 5 | ai | network (7) | 4 | `MultiPlayer::addWeaponHitChunk` (4) |
| 5 | abl | network (7) | 2 | `MultiPlayer::addMissionScriptMessageChunk` (1), `MultiPlayer::processReceiveList` (1) |
| 6 | logistics | LinkUp (7) | 61 | `SessionManager::SendMessageToGroupGuaranteed` (10), `SessionManager::GetPlayers` (8), `SessionManager::RemovePlayerFromGroup` (5), `SessionManager::FindMatchingSession` (4), `SessionManager::GetPlayer` (4), `MessageTagger::Clear` (3), and 18 more |
| 6 | (root) | LinkUp (7) | 33 | `SessionManager::GetGlobalPointer` (6), `SessionManager::GetPlayer` (5), `FLinkedList<char>::Del` (3), `SessionManager::SendMessageToGroupGuaranteed` (3), `FIDPPlayer::IsInGroup` (1), `FIDPSession::FIDPSession` (1), and 14 more |
| 6 | (root) | network (7) | 31 | `MultiPlayer::destroy` (6), `MultiPlayer::operator_delete` (6), `MultiPlayer::playersOnHomeTeam` (5), `MultiPlayer::init` (4), `MultiPlayer::numPlayers` (2), `MultiPlayer::operator_new` (2), and 6 more |
| 6 | logistics | network (7) | 18 | `MultiPlayer::createSession` (3), `MultiPlayer::sendChat` (3), `MultiPlayer::init` (2), `MultiPlayer::joinSession` (2), `MultiPlayer::leaveSession` (2), `MultiPlayer::playersOnHomeTeam` (2), and 4 more |
<!-- /deps -->

## The epics, in order

| Order | Epic | Steps |
|--:|---|---|
| 1 | MC1-13, file formats | 1, and each format with the step that reads it |
| 2 | MC1-14, the engine layer on SDL 3 | 2, 3, 4 |
| 3 | MC1-17, video and music | with step 3 |
| 4 | MC1-15, game logic | 5 |
| 5 | MC1-16, front end | 6 |
| 6 | MC1-18, packaging | once a mission plays from a player's install |
| 7 | MC1-19, multiplayer | 7 |
| 8 | MC1-20, the mission editor | after the game |
| 9 | MC1-21, bug hunt | last |

The file formats come first because every later step reads through them, and their tests are the simplest. Video
and music go with the shell, since the opening movie and the menus' music are among the first things the port
shows. Packaging (the setup kit's importer) needs only the install's layout (`game-files.md`) and can start
whenever a developer is free; it is placed where it is first needed.

## How to break down the next epics

- **MC1-13:** one story per format reader, in the order the steps need them: FastFiles and LZ (MC1-24), packet
  files, FIT files, shapes, palettes, TGA, terrain and maps, mission files, ABL scripts, sounds.
- **MC1-14:** one story per object group above, from the hooks table: the VFX primitives (several stories, by
  primitive), fonts and palettes, the screen and window, the event loop and input, the timer thread, the sound
  renderer, then the engine's folders.
- **MC1-15:** by the order inside step 5, a story per class or class family, each with its differential tests.
