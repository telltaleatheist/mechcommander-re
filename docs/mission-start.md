# Starting straight in a mission (`--mission`, MC1-222)

The original always goes through logistics (the screens between missions) to reach a mission. Logistics isn't ported,
so `mcg --mission NAME` is a debug start that goes in directly (FIX (A): docs/fixes.md, `AppOptions::mission`).

## Run it (Mac)

```
build/mcg --game <the game's install folder> --write-dir <a scratch folder> --mission mis0101
```

- `--game`: the folder with `MCX.EXE`, `data` and the `.FST` files (the player's own copy of the game).
- `--write-dir`: where the game writes (saves, `windows.fit`, `mcg.cfg`, screenshots); give it a scratch folder, not
  the game's. The game folder is not written to.
- `--mission NAME`: the mission file's name without `.fit` (`mis0101` is the first). A name the campaign doesn't
  list says "no mission NAME" and the program ends with exit code 252 (`RealWinMain`'s -4). It first stops the mouse
  timer's thread and the sound and closes the window, as `killTheGame` does; left running, they aborted the program at
  its exit (MC1-456, `mcg_refuses_a_mission_it_hasnt_got`).
- `--frames N` quits after N game steps (1/30 s each, whatever the frame rate; MC1-192); `--screenshot-every N` and `--screenshot-frame N` write `scrn0001.tga`, ...
  into the write folder (colors of the game's palette, 640 x 480).
- Headless (no window, no sound): `SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy`.

## What it does

The game's own segment start: the original's `-mission N` makes `Mission::init` read the mission list file
(`MechCmdr1.fit`, block `GameSegmentN`, 0x0072ab70) and go to state 0xb, which calls `StartScenario(scenarios[scenarioId])`
(0x0072b240) and, with a segment set, loads the scenario by name and skips the logistics' bridge file
(`globalGameSegment` tested at 0x0072b7e0, 0x0072bd..). `--mission NAME` sets segment 1 if the command line gave none and
then sets `Mission::scenarioId` (+0x20) to NAME's index in `Mission::scenarios` (+0x24), which is what logistics'
launch does before it calls `StartScenario` (0x006dcd88: `mov edx,[ecx+0x20]; mov eax,[ecx+0x24]; mov edx,[eax+4*edx]`).
The camera's windows are the real ones (`useViewWindows`, which the normal start doesn't install yet).

## What the first run showed (2026-12-09, mis0101, 300 frames asked)

- It reaches the scenario and draws frame 1: the interface's tactical panel (map, data, briefing and salvage tabs, the
  map controls, the command palette) and the lance bar with three pilots (BURNOUT, GATOR, REBEL) and their mech
  pictures. The minimap is solid magenta (no map picture drawn) and the main view is uninitialized noise: `Scenario::render` draws the camera list only after turn 1 (0x0072fc30),
  so frame 1 never draws it, and the crash comes before turn 2. The same cause as the crash (not checked past it).
- It crashes on frame 1's scenario run (after the screenshot): a null read in `execHbGetWeaponRanges`
  (`ablxgame.cpp:2227`). Stack: `MechAIControl::update` <- `BattleMech::update` <- `ObjectQueueNode::update` <-
  `ObjectQueue::update` <- `Scenario::run` <- `playScenario`; the ABL pilot brain (`MechWarrior::runBrain` <-
  `mainDecisionTree` <- `pilotThink`) runs the routine.
- Cause (MC1-223): the mover's inventory (+0x114) is written by `BattleMech::init(FitIniFile*)` (0x006770c0) from the
  part's profile (`createPartObject` 0x00737290), which does run for all 20 parts (their profiles are in
  `data\missions\profiles`). The ABL built-ins read mover fields through `ablGameHooks.classField` (docs/abl.md), which
  nothing installs in the real game: the field reads a cleared word of the port's own, so the weapon index is 0 (not
  0xff) and the inventory 0. The fix is installing the real field readers, not the debug start.
- `mcg_mission_start_draws_frame_1` (`tests/test_window.cpp`, plain and under ASan) starts the mission in a process of
  its own for one frame with a screenshot, and checks the output has no assert or Fatal and that the panel and the lance
  bar are drawn (many colors in each). It doesn't check the exit status: the run ends in the crash above (MC1-223 adds
  the test that runs N frames). `mcg_refuses_a_mission_it_hasnt_got` checks the stop on an unknown name.

## After MC1-223 (2026-12-09, mis0101, 3000 frames, screenshots every 1000)

- The mission now runs 3000 turns without an assert or crash (exit 0). `mcg_mission_runs_300_frames` runs 300 and
  checks the exit status, the output and a screenshot at frame 300.
- The real hooks are installed by `installHonorB` (`installGameHooks`, `src/abl/ablgamereal.cpp`), and a mover's
  fields are read through `moverField` (`mover.cpp`), as `buildingField` does for the buildings. The inventory and
  body locations, whose strides differ in the port (wider pointers), are read through the real members
  (`inventoryMaster`, `bodyLocation` in `ablxgame.cpp`).
- Still not drawn (MC1-224 below): the main view was black and the minimap magenta. The frame-1 noise was
  `Scenario::render` skipping turn 1.
- The lists of hooks: docs/fixes.md (installGameHooks).

## After MC1-224 (2026-12-09, mis0101, 3000 frames)

- The main view shows the terrain and the lance. The cause was the cursor:
  - (Also ported, not needed for this view: `cameraHooks.followTarget` and `objectPosition` were unset, so the
    ObjectCamera (part 512, `MoverRoster[0]`) could not follow its mover; `cameraFollowTarget` 0x006aebc3 to
    0x006af339 and `cameraObjectPosition` 0x006afb30 are now the defaults. On turn 1 the mover is not revealed, so the
    camera keeps its start position, as at 0x006aec41.)
  - The debug window's cursor started at 0,0, outside `ScrollScreen`'s rectangle (1,1 to 636,476), so from turn 5 the
    view scrolled to the map's corner and showed black. `--mission` puts the cursor at 320,240 (`userInitLimited`).
- The window: the install's `prefs.cfg` has `DirectDraw = T`, which `systemInit` turns into full screen
  (`gFullScreen`, 0x7599be). A `--mission` run now opens in a window (`startWindowed`, `HonorB.cpp`); the real start
  is unchanged.
- The magenta minimap is the screenshot's palette, not the game's: `writeTGA8Bit` writes the game palette, whose
  entries 0 and 255 are magenta, and the minimap's unseen cells are index 0 (the fog layer, `VFX_map_polygon` mode 2
  leaves only 0xff clear). The display's own colors (`dibColors`) have the static black at 0 and white at 255
  (`startupDirectDraw`). Not checked on the real window's pixels.
- Test: `mcg_mission_main_view_shows_terrain` (300 turns, the lower right of the screenshot is not black).
