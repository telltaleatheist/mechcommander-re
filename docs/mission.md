# The mission flow

`Mission` (`src/mission/mission.cpp`, MC1-187; the original's `L:\mcx\mission\mission.cpp`, `0x00729ae0`..
`0x0072c360`) is the game's flow: the campaign's movies, the logistics screens, each mission's start and end, and the
game states between them. One `Mission` (0x48 bytes) is made in `userInit` (`0x0075a7e0`, its constructor inline:
+0, +4, +8, +0xc, +0x2c, +0x30, +0x44 at 0, +0x3c at 1) and held in `mission` (`0x008087a8`).

## Functions

| Address | Function |
|---|---|
| `0x00729ae0` | `playScenario`: the scenario's callback; the global pane from the screen port, `Scenario::run` until a result, the sound |
| `0x00729b40` | `RunMission`: the mission's callback; `run`, and with no scenario the frame length from the clock |
| `0x00729b90` | `init(name)`: the mission file, its campaign file, the movies, the scenarios, GameSys, Logistics |
| `0x0072a7a0` | `initAgain(name)`: a campaign file read again (a new heap, the old one and its names let go) |
| `0x0072ab70` | `SetupNextSegment(segment)`: `GameSegment<n>`'s state, movie, scenario and next state |
| `0x0072ac20` | `init()`: the words cleared, `RunMission`'s callback made once |
| `0x0072ac80` | `destroy` |
| `0x0072af00` | `run`: the state machine (below) |
| `0x0072b720` | `StartScenario(name)`: the results screen, the logistics' end and time, the scenario made and loaded, the callbacks |
| `0x0072bc20` | `EndScenario`: the scenario let go, then logistics again, the campaign's next mission, or the end |
| `0x0072c170`, `0x0072c290` | `saveWindowStatus`, `loadWindowStatus`: `windows.fit`'s `Info` block |

## The words

| Offset | Field |
|---|---|
| +0x00 | `state`: `run`'s state |
| +0x08 | the results screen (`MissionResultsScreen`, made by `StartScenario`) |
| +0x0c | `RunMission`'s callback |
| +0x10, +0x18 | `NumMovies` and the movie names (in the mission's heap) |
| +0x14 | `SmackerMovieId`: the movie to play next |
| +0x1c, +0x24 | `NumScenarios` and the scenario names (in the heap) |
| +0x20 | `ScenarioId`: the mission to play next |
| +0x28, +0x2c | `HeapSize` and the heap |
| +0x30 | the campaign file, open while segments are read |
| +0x34, +0x38 | the wait timer and `WaitTime` (120 when the file has none) |
| +0x40 | the `Logistics` (also `globalLogPtr`, `0x00808634`) |
| +0x44 | `over`: the mission ended by the network (the results screen and `Scenario::getResourcePoints` read it) |

## The files

The mission file (`missionPath` + name + `.fit`) has `Control`'s `NumCampaigns` and, with one campaign,
`Campaign0`'s `CampaignFile`; its file name, path and extension dropped, names the campaign file in `missionPath`.
That has `HeapInfo` (`HeapSize`), `Movies` (`NumMovies`, `InDemo`, `Movie<n>`, `WaitTime`), `Scenarios`
(`NumScenarios`, `LastScenario`, `Scenario<n>`) and `GameSegment<n>` (`GameState`, `SmackerMovieId`, `ScenarioId`,
`NextGameState`). With a game segment set (`globalGameSegment`), `init` reads the named file as the campaign file
directly and skips the demo flag, the cheat file, `LastScenario`, GameSys and Logistics. A missing block or key
returns its error at once, leaving what was read. With more than one campaign the original splits a name it never
read (its stack's leftovers): the port's starts empty (docs/fixes.md).

GameSys (`gamesys.fit`) is read only when the parts list isn't made yet: `MaxVisualRange`, `MaxWeaponRange` and
`BaseSensorRange`, then `compbas.csv` with the visual range over the weapon range. Its asserts take each read's
result, the last one `BaseSensorRange`'s (also for `compbas.csv`'s). The file is closed and never deleted.

## The states (`run`)

| State | What runs |
|---|---|
| 0 | the movie (`-1`: nothing); a next state of 10 goes to 10; else the full screen reset and the logistics (3) |
| 3 | logistics: the screen shown if it isn't, the cursor, the music (0x17 on the main screen, 0x16 on the others), the network's messages |
| 6 | the network's messages, while there is a session |
| 7 | the mission over (a result, or `over`): with no noise in the scenario, `setupBonus`, the results screen's `activate`, state 6 |
| 8 | after a full-screen movie: with a next state of 10 the next movie (to 2: logistics next; to 5: the end); game over to 16; else logistics |
| 10 | the movie: `CDmoviePath` + its name + `.smk`; the opening (movie 1) looked for on each CD drive from C: when it isn't there; escaped: game over to 16, else logistics |
| 11 | the mission: the network's from Logistics' +0x1904, or `Scenario<ScenarioId>`; `StartScenario` |
| 13 | after a movie in a window: the next movie, the demo's end (movie 2: 20), game over at movie 3 (16), else logistics |
| 16 | the window closed (`WM_CLOSE`) |
| 20 | the features screen (`features.tga`, from `artPath` or the current folder): shown until `featureScreenDone`, then 16 |

Every state ends with the sound updated while there is no scenario or the results screen has the events.

## A mission's start and end

`StartScenario` checks the CD (a solo game only), plays Betty's 0x13, makes the results screen, has Logistics write
the bridge (`prepareScenario(name, "bridge")`) and lets Logistics go, then times the logistics phase:
`logisticsStart` to `logisticsEnd` through Win32's FILETIMEs (the difference over 2^32 split into two words,
`FileTimeToSystemTime`'s hours, minutes, seconds and whole seconds of its milliseconds into
`totalLogisticsTime`). The days are dropped. It makes the scenario (its inline constructor: +0x1b0 and +0x290 at -1,
+0x21c at 2, the rest it names at 0) and loads `bridge` (or the name, in a game segment), then the callbacks.

`EndScenario` keeps the scenario's time, writes the mission's result to the bridge file (solo, no segment), lets the
callbacks, the interface's mission and the scenario go, then by the result (`scenarioResult`: above 3 won, below 3
lost, 3 neither) and the game:

| Case | Next |
|---|---|
| result above 3, `Solo` | logistics' main screen; `Solo` cleared |
| result below 3, `Solo` | the campaign `start1` again from mission 0 (`Solo` kept) |
| a game segment or game over (won the campaign's `LastScenario`) | state 16, `ScenarioId` -1 |
| a network game | logistics' main screen; the network let go when the mission was held |
| otherwise | the campaign `start<n>`: won, the next mission; else the same one again |

## What is hooked

`missionHooks` stands for what isn't ported, logged by the tests: Logistics and the bridge (MC1-211), the interface
(`InterfaceObject::StartScenario`, `EndScenario`, its windows, `UpdateMouseStateCallback`: MC1-190), the network
(`setupLobbyGame`, `MultiPlayer`'s destroy: MC1-171), the CD check and `killTheGame` (MC1-191). GetSystemTime and
GetDriveTypeA are hooks (docs/fixes.md); PostMessageA is the port's message queue.

## Tests

- `diff_mission` (`tests/differential/test_mission.py`): `init`, `initAgain`, `SetupNextSegment`, `init()`,
  `destroy`, `run`, `playScenario` and `RunMission` against the original on the results screen test's world, with the
  hooks' targets stood in for and logged the same way on both sides: 731 calls.
- `diff_mission_run` (`tests/differential/test_mission_run.py`): on `test_scninit_finish.py`'s world, mis0101 is
  loaded on both sides and compared; then, on the port alone, ten missions are started and ended: `StartScenario`
  loading mis0101 through the whole of `Scenario::init`, run's state 7 (with the noise on, then off: `setupBonus` and
  the results screen's `activate`), the screen's timer 10, its `destroy` and `EndScenario`, which lets the whole world
  go. Each case's ending is checked against the original's code as read (the table above): a solo mission won, lost
  and neither, a campaign mission won and lost, the last one won (the movie, or the demo's end), a game segment, and
  a network game held or not. Its ending cases are the asm's, kept as a second check beside `diff_mission_flow`.
- `diff_mission_flow` (`tests/differential/test_mission_flow.py`, MC1-212): the same ten missions against the original.
  One world holds both what `test_scninit_finish.py` loads (mis0101, the heaps, the terrain, the objects) and the
  interface's screens (`test_widgets.py`'s guiHeap, art.pak, the fonts, the application and screen, the main window,
  the results screen's stand-ins), so the original's `StartScenario` runs straight through `Scenario::init`; the
  section fixups the stepped runs do between the sections are code hooks at the section addresses. After
  `StartScenario`, run's state 7 (the noise on, then off), the timer 10 and `EndScenario` (`Scenario::destroy`
  through each branch: the result above, at and below 3, Solo, network held, gameOver, a segment), Mission's words, the
  globals, the callbacks, the hooks' log and the state words (scenario, callbacks, `gamePaused`, `nextGameState`,
  `Solo`, `gameOver`, `scenarioResult`, the network's callback, the application's fields, the main window) are
  compared. Each case runs in a process of its own (a world is spent by a case): about 2 minutes for the ten.
  Stood in for on the original and logged as the port's hooks: `Logistics::prepareScenario`, `loadCampaign`,
  `setUpBriefingScreen`, `InterfaceObject::StartScenario` and `EndScenario`, the bridge writer, and
  `MultiPlayer::destroy` with its `operator delete`. The tactical map's text window is a plain `aObject` on both
  sides (the scroll text's own behavior is `test_missionres.py`'s; the port's probe makes it only when the test asks, because
  its block moves the gui heap and `test_mission_run.py`'s ten missions in one process then meet a shape table
  registered over a stale one under ASan: a latent block freed without `forgetTable`, not found yet); `CameraList::destroy` lets the main window go
  in `EndScenario` on both sides (the port's probe sets `cameraHooks.destroyMainHolder`). The world's heap copy of a
  let-go type block (`objtypes.py`) is skipped for blocks outside the type heap (a bus error now and then).
- `tests/test_missionres_bounds.cpp`'s `mission_*` tests: the guards (an empty name for a movie past its table or
  let go with its heap, the results screen let go with no mission), the window status in the write folder, the
  demo's features screen (state 20).

Both differential scripts also run on the ASan build's probe (docs/testing.md).
