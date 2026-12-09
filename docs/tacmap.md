# The tactical map (MC1-182 part 1, MC1-205 part 2)

`TacticalMap` (`src/Terrain/terrmap.h`, `0x784280` vtable) derives from `aObject` and keeps the original's layout
(0x918 bytes in the original; the port's is larger, pointers being 64-bit, so tests reach fields through probes, never
raw offsets). Every field has its original offset in a comment.

Ported in part 1: the constructor `0x7404d0`, the deleting destructor `0x7405c0`, `resize` `0x740590`, `destroy`
`0x742120`, `HideMe` `0x745d50`, `worldToTacMap` `0x7436d0`, `tacMapToWorld` `0x7437d0`, `positionOnMap` `0x747600`,
`scrollMap` `0x745500`, `setScrollMapPosition` `0x745600`, `centerOnObject` `0x7454c0`, `toggleZoom` `0x7475e0`,
`GetVideoRect` `0x745770`, `handleChatMessage` `0x7476e0`, `activateArtillery` `0x747790`, and the scroll and zoom
callbacks `TMCUp` `0x73edf0`, `TMCLeft` `0x73eed0`, `TMCDown` `0x73efb0`, `TMCRight` `0x73f090`, `TMCZoomIn`
`0x73f170`, `TMCZoomOut` `0x73f340`. The retired hooks: `removeTacticalMapChild`, `refreshTacticalMap` (`commanderHooks`)
and `scrollTacticalMap`; callers use the map's own calls.

The palette, the artillery buttons and the tab strip (MC1-206): `TogglePalette` `0x73ec90`, `BlinkerHandleEvent`
`0x73eda0`, `ArmorFrontButton`, `PayloadButton`, `RearButton` (`0x73f520`..`0x73f540`), `ToolPalButton` and
`ArtilleryButton` (`init`, `draw`, `handleEvent`, `enter`, `leave`: `0x73f550`..`0x73fbf0`), the four switches
(`MapSwitch` `0x73fc20`, `SalvageSwitch` `0x73fc50`, `InfoSwitch` `0x73fd00`, `MissionSwitch` `0x73fdb0`),
`ToolPaletteButtonEvent` `0x73fe60`, `TabStripEvent` `0x73ff50`, `TabTopEvent` `0x7400a0`, `TabBottomEvent` `0x7400f0`.
An artillery button's kind is its +0x4c8 (the word a palette button keeps its pushed state in); its help text is the
0x34 bytes from +0x4cc.

Still stood in for: `draw`
(`tacticalMapHooks.draw`, MC1-210) and `SetDisplayType` (`tacticalMapHooks.setDisplayType`, MC1-208). `init` is ported
(MC1-207); `terrainHooks.tacticalMapInit` is a test seam for the callers' tests (docs/fixes.md). The interface object's step
(`tacScrollSpeed`) and edge wait (`scrollStart`) are its fields since MC1-190 (`docs/iface.md`).

`tests/differential/test_tacinit.py` (the real `init` on both sides over six worlds: the map's fields, ports and their pixels, children,
callbacks and routines, strings and heaps; the art is `tacmapart.py`'s generated TGAs).

Tests: `tests/differential/test_tacmap.py` (the original against the port over two maps: results, fields, button words,
the virtual calls each child sees, timers and samples), `tests/test_tacmap_bounds.cpp` (the guards in `docs/fixes.md`).
Part 3 (the palette, artillery buttons and tab strip): `tests/differential/test_tacbuttons.py` (the same maps, with
the application's grab, release and cursor, `cLoadString`, `SetDisplayType`, `CallStrike` (through
`interfaceHooks.strikeCalled`) and `ToggleZoom` stood in for on the original's side; compared: the map's words, the
buttons' words, the application's words, the help line, the virtual calls, the samples, and the canvas an artillery
button draws on with three dot fonts). Not reached: a click on a pane of the main view (the pane's camera is none, so
`Camera::inverseProject` is never called) and `ToggleZoom`'s own work.
x87 arithmetic is ported in double with float stores where the original stores (`fstp`).

## Part 2 (MC1-205): the salvage list and the video window

Ported: `AddSalvageString` `0x745830`, `UpdateSalvage` `0x745c60`, `RefreshSalvage` `0x745cd0`, `SetID` `0x7465e0`,
`updateOrderPalette` `0x747410`, `SetDataDisplayMode` `0x747570`, and `VideoWindow` (`0x7844f4` vtable): `init`
`0x740140`, `draw` `0x740170`, `display` `0x740390`, `SetStar` `0x7403f0`. `AddSalvage` and `RemoveSalvage` call
`AddSalvageString` and `RefreshSalvage` themselves. The retired hooks: `addSalvageString`, `refreshSalvage`,
`refreshWindow`.

The salvage list is the map's scroll text window (`text`, +0x740): a header line per item (class 2: the mech's
abbreviation, class 3: its master component's, buildings 0x10 and 0x1b: the name), the item lines under it. A refresh
clears the window, prints every salvage again and puts the scroll tab back.

`VideoWindow` shows the pilot (`star`, +0x4ac, was `movie` in part 1): its callsign, a line from the pilot's mech on
the map, the pilot's icon blinking on the interface every half second of scenario time.

Still stood in for, by hooks on the unported `InterfaceObject`: `TacticalMapHooks::setPilotIcon`
pilot-icon slot), `isSelected` (`0x6d0790`), `anySelected` (`0x6d2f70`), `jumperSelected`
(`0x6d2c00`). Unset: nothing is written, nothing is selected.

Tests: `test_tacmap.py` adds `setstar`, `datamode`, `orders`, `vdraw`, `vdisplay` and `setid` steps. The first three run the
original's code and compare the interface answers, the vehicle's calls and the pilot icon; `vdraw` and `vdisplay` run
`VideoWindow::draw` and `display` on both sides over a 32 by 32 canvas, the map's 64 by 64 frame and a font table in the
line font's format (the pixels, the font's fields, the window's state and the icon slot compared, with a star and
without); `setid` runs `SetID` with ART.FST in a second fast file slot on both sides (a mech with its pilot, or a ground
vehicle with its seats' pilots): the pilots' pictures, the first button's three pictures (size and a checksum of the
bits), the copied background, the damage shape's bytes, the virtual calls and the map's fields compared. SetID's classes
4 and 8 are not run: the original names a file from an unwritten buffer (FIX (A)). `diff_refit_direct` counts the headers
and refreshes through a counting text window (`tests/tacmap_text.h`); `test_tacmap_bounds.cpp` holds the guards, among
them SetID with no damage shape file (Fatal's text).
