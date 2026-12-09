# The in-mission interface (MC1-190 part 1, MC1-214 part 2, MC1-215 part 3, MC1-216 part 4)

`InterfaceObject` (`src/iface/iface.h`, Iface.cpp in the original) is the mission's interface: the control bar of
unit buttons and lance icons, the floating tags, the key table, the order picked and the selection. It has no vtable
and lives on guiHeap (0x28c bytes). `aSystem::start` makes it and runs its `init` (`0x613a95`..`0x613ad6`);
`aSystem::stop` destroys it (`0x613c4c`). The global is `theInterface` (`0x7ab1dc`), typed `InterfaceObject*` in
`events`. Its fields keep their original offsets in comments; the port's layout is larger (64-bit pointers), so the
other systems read its fields by name, never by offset.

## Ported in part 1

- `InterfaceObject`: `operator new` `0x6cb8e0`, `operator delete` `0x6cb900`, the constructor `0x6cb820`, `init`
  `0x6cb920`, `destroy` `0x6cc450`, `StartScenario` `0x6d01c0`, `EndScenario` `0x6d0320`, `AddMech` `0x6d0450`,
  `ActivateMech` `0x6d05a0`, `RemoveMech` `0x6d05f0`, `UpdateInterface` `0x6d0780`, `GetMechIconFromID` `0x6d34d0`.
- `aMechBar` (the control bar: `aObject` with the virtual base `aBaseBar` at +0x4f4, 0x514 bytes, vtable
  `0x780800`): the constructor `0x6c9eb0`, `init` `0x6c9fe0`, `destroy` `0x6ca070`, `display` `0x6ca090`,
  `handleEvent` `0x6ca290`, `resize` `0x6ca2f0`, `cleanUp` `0x6ca330`, `AddButton` `0x6ca390`, both `RemoveButton`s
  `0x6ca420` and `0x6ca4e0`, `GetButtonFromIndex` `0x6ca550`, `GetButtonFromID` `0x6ca590`, `PlaceButtons`
  `0x6caba0`, `InitLances` `0x6cae40`, `DestroyLances` `0x6caf10`, `GetLanceIconFromID` `0x6caf50`; the callbacks
  `CompareButtons` `0x6cab60` and `DancingButtons` `0x6ca610`.
- `LanceIcon` (0x4d0 bytes, vtable `0x78093c`): `init` `0x6caf90`, `destroy` `0x6cb1d0`, `display` `0x6cb2c0`,
  `handleEvent` `0x6cb400`, `enter` `0x6cb640`, `leave` `0x6cb770`, `ShowTest` `0x6cb790`, `getNumActiveMovers`
  `0x6cb7d0`.

## How the bar works

`init` makes the bar 640 by 61 at the bottom of the screen (depth 0x4b), reads `iface.fit`'s `Parameters` block
(`Drag Distance`, else Windows' drag width; `Scroll Speed`, `Tac Scroll Speed`, `Scroll Start`, `Shuffle Frames`,
else 15), makes the 12 floating tags and fills the key table (`keys`, +0x118: the scan code in the low word, shift
at bit 16, ctrl at 20, alt at 24; +0x168 is -1, no key). `StartScenario` swaps +0x210's key between 0x1f and 0x2e
by whether the game is networked.

Each unit gets a `FriendlyMechIcon` (52 by 46) through `AddMech`: on the bar (`lance` its group's id) or, for units
not on the bar, in the reserve (lance 5). `PlaceButtons` sorts the buttons by lance, then by x (a marked button,
+0x528, first in its lance; a sleeping one last) with the C library's `qsort`, which leaves equal keys in VC6's
order, so the port uses `crt_qsort`. Each lance's icon goes before its buttons, 1 pixel apart. Called with 1, the
buttons "dance" to their new places: `DancingButtons` runs each frame from a callback. Frames 0..2 drop the lance
icons by a third of their height and lift the buttons that move left. Then the buttons slide by `step` a frame for
`Shuffle Frames` frames. Then everything goes back up, the callback ends, and sample 0x43 plays (0x42 at the start).

## Ported in part 2 (MC1-214)

- The unit buttons. `aMechIcon` (0x518 bytes, vtable `0x780cd8`): `init` `0x6c8c60`, `destroy` `0x6c8d50`, `draw`
  `0x6c8db0`, `enter` `0x6c8e10`, `leave` `0x6c8e40`, `DrawParts` `0x6c8ea0`, `GetColors` `0x6c9150`, `display`
  `0x6c9310`, and `SetID` `0x6c9360` and `SetFullUpdate` `0x6c9430` (never called; preserved). `FriendlyMechIcon`
  (0x538 bytes, vtable `0x780ba4`): `init` `0x6c9450`, `destroy` `0x6c94f0`, `enter` `0x6c9530`, `draw` `0x6c97b0`,
  `display` `0x6c9830`, `drawBox` `0x6c9840`, `DrawPilot` `0x6c9920`, `DrawWeapon` `0x6c9a90`, `SetID` `0x6c9bf0`.
  `aSalvageIcon::display` `0x6c9e10`: no vtable and no call in MCX.EXE holds it (a byte search of the exe for its
  address finds none), so it is never called; preserved.
- The callbacks (iCallbk.cpp): `mechIconHandleEvent` `0x6c7f90` (each button's event routine), and `PaintSelBox`
  `0x6c87f0` and `SelBoxEvent` `0x6c8880` (no reference to either in the exe: never called; preserved).
- The selection, on `InterfaceObject`: `IsSelected` by part `0x6d0790` and by lance `0x6d07d0`, `SelectMech`
  `0x6d0810`, `SelectVisibleMechs` `0x6d08a0`, `DeselectMech` `0x6d09c0`, `SelectEnemy` `0x6d0b10`, `DeselectEnemy`
  `0x6d0b70`, `SelectLance` `0x6d0bb0`, `DeselectLance` `0x6d0cc0`, `ClearMechSelection` `0x6d0d70`, `IsOurs`
  `0x6d0e30`, `ObjectAttacked` `0x6d0ea0` (empty), `JumperSelected` `0x6d2c00`, `AnySelected` `0x6d2f70`, `setUnit`
  `0x6d3070`, `setPoint` `0x6d3180`. `GetCommandParser` (`0x6c87e0`) is a getter, folded into its callers.
- The parser (`src/iface/parser.cpp`, Parser.cpp in the original): the whole class, `CompareDistance` `0x6d3a70`
  and `SortMoverList` `0x6d3ab0`.

## The buttons

A button shows its unit's damage picture (`mi%02i.shp` for a mech, at 2,14; `vi%i.shp` for the others, at 14,14;
the number is the unit type's +0x28), over `guiub00.tga`. Each body location is a shape in that table, drawn in its
color: 0xb at 76% or more of its armor left, 0xf2 at 51%, 0xeb at 26%, else 0xef, and 0x19 when the location is
destroyed. A mech's torsos (locations 1 to 3) take the lower of their front and rear armor (rear at location + 7).
The percent is `floor(cur * 100 / max)` through `_ftol`, kept to 16 bits. A color other than 0xb is drawn through
one of the palette's fade tables (the row by color, `numBitmapHazeLevels` from the palette's +0x7c). A location
whose structure isn't whole is marked changed; with `flash` set, changed locations draw in 0x10. `display` redraws
at most every 500 ms (`GetTickCount`).

The weapon bar (`DrawWeapon`) is `floor(effectiveness * 25)` long, 3 for a little left, in 0xe at half or more, 0xf2
above a fifth, else 0xef. The pilot's picture (`DrawPilot`) changes to art packet 3 at 6 wounds or more and to 4 when
the pilot's +0x34 is 3, 5 or 6; wounds draw a bar of 47 - 3 * wounds. A mech's button writes the pilot's callsign; a
class 3 unit with a name writes its name instead of the pilot.

`FriendlyMechIcon::enter` shows the floating tag (callsign and unit name, when the unit is seen this turn) and sets
the cursor by the order picked: 6 for 0xb and 0x10, 2, 3, 4 for 0xc, 0xd, 0xe, 5 for 0xf and 0x17..0x1e (those only
when a chosen unit has weapons), 0xe for 0x33; else, with one chosen class 3 unit that has refit points and this unit
needing a refit, cursor 10 and order 9.

`mechIconHandleEvent` (event 1 grabs, event 4 on the grabbed button acts, event 6 sends the camera to the unit):
the attack orders (0xb..0x10, 0x17..0x1e; a non-mech's 0x17..0x1e is 0xb) send order 0x10 at the unit with range
-1, 2, 1, 0 for 0xb..0xe and 0xf's `field108` 0, sorted; 0x13 is order 10 at it, 9 is order 0x16 at it; 1, 2, 0x15,
0x16 give the unit itself orders 0xf, 0x12, 0xc, 0xd (over the network when this machine isn't the server); 0x29..0x2c
make the chosen units lance 0..3 (`setUnit`), the button's unit its point; 0x33 shows the unit on the tactical map;
0 chooses (with shift: adds, or takes away when chosen).

## The selection and the parser

Up to 12 parts (`selected`, +0xb8) and 4 lances (`selectedLances`, +0xe8; count +0xf8) are chosen. A unit chosen is
told with an object event 0x1c (its +0x54 the place in the list), one let go with 0x1d. `SelectLance` of a lance made
whole (`setUnit` marks its lance icon's +0x4cc) chooses the lance and its units; of one not whole, its units one by
one as the parser's subjects. `DeselectMech` of a unit in a chosen lance lets the lance go and chooses its other
units. `DeselectMech` writes 0 at `selected[count]` after the shift, the slot past the last (at 12, `selectedLances[0]`'s
place, +0xe8: kept, as `RemoveMech`). `AnySelected(1)` asks whether a chosen unit, or one in a chosen lance, has
weapons; `AnySelected(0)` only whether anything is chosen. `setUnit` marks the lance icon of the lance it was given
on each of its four passes, whichever group the pass is on.

The parser holds the order's subjects: up to 12 parts and 3 groups (its `AddSubject` of a group refuses a fourth:
`cmp eax, 4` at `0x6d3642`, with room for four), each refused with 0xbbbb0000. A group added takes its units out of
the parts. `RemoveSubject` of a part that isn't one but whose group is a subject takes the group out and adds its
other units as parts. `SendTacOrder` plays sample 0xf, gives the order to each part (not to the order's target), then
to each group (a group of one through its unit, else the group's own `handleTacticalOrder`), plays 0x11, and clears
the order picked when the interface's +0x18 is set. Sorted, each part's order carries its place by distance to the
goal (`SortMoverList`: the distance `sqrt(dy * dy + dz * dz + dx * dx)` in doubles with dz from floats, as
`0x6d3b02` computes it; a part with no object sorts last at 3.4e38). A jump (code 5, or 0x10 with attack kind 1) is
made code 4 at the target, with each unit's goal from `CalcJumpGoals`. `PatrolUp` and `TraverseUp` send the path
picked (`AddObjectLoc`) as order 7 or 6.

## Ported in part 3 (MC1-215)

- On `InterfaceObject`: `UpdateMouseState` `0x6d0eb0`, `CallStrike` `0x6d2990`, `HideTags` `0x6d2ba0`, `JumpOK`
  `0x6d2c60`, `setCursorOffset` `0x6d31b0`, `refitCheck` `0x6d3330`, `getFixedCheck` `0x6d33c0`; `AddSalvageIcon`
  `0x6d2b60` and `WhackTags` `0x6d2bd0` (no call to either in mcx.asm: never called; preserved).
- The callbacks (iCallbk.cpp): `UpdateMouseStateCallback` `0x6c88a0` (the application's interface callback, set by
  `Mission::init`), and the cheats `HealAll` `0x6c88c0` and `DeadEye` `0x6c8a20` (the cheat keys, `docs/input.md`);
  `Test3` `0x6c8ac0` (no reference in the exe: never called; preserved).
- What stood for them is retired (`docs/fixes.md`, `InterfaceHooks::strikeCalled`): the camera's and the mission
  results' `HideTags`, the mission's callback, the cheat keys, the cursor base the events read, the ABL's
  `callStrike`, and the tactical map's reads of the scroll speeds and the order picked.

## The cursor

`UpdateMouseState` runs from the application's callback each frame after turn 1, with no event: it takes the mouse
from the screen (the bar counts as the active pane) and the window under it. Leaving the bar hides the tags and
clears the bar's highlight. Over a window with a camera, it finds the object under the mouse and sorts it into
`mouseClass` (+0x10c):

| Class | What is under the mouse |
|---|---|
| 0 | one of your units (or a unit button on the bar): the tag shows its pilot, its name (and in a network game its player) in color 0xb, and the bar highlights its button |
| 1 | an enemy unit seen and not destroyed (color 0xef); a train car not yours |
| 2 | an enemy unit disabled |
| 3 | an allied or captured unit, or (network) a unit of your side (color 0xc on 0x1f) |
| 4 | an object known by sensors only |
| 5 | a building or terrain object of your side, destroyed, or a kind-5 terrain object; class 0x1c |
| 6 | an enemy building or other object |
| 7 | nothing, out of sight, or a class 7, 0x13 or 0x14 object |

Over an enemy unit not in visual contact, or destroyed and not disabled, the class stays what it was before.

A building under the mouse is marked selected (`setSelected`, vtable +0xfc) until the mouse leaves it. Then
`order` (+0xa0) is adjusted: 9 (refit) when `refitCheck` allows it and 10 (get fixed) when `getFixedCheck` does,
back to 0 when no longer. `refitCheck`: one unit chosen, a vehicle with refit points, the target a unit of ours that
needs refitting (ammo only by the refitter's +0x7c4). `getFixedCheck`: a repair bay (class 0x1b) of our side with
points, one unit chosen that needs refitting, a mech for a mech bay or a vehicle for a vehicle bay, nearer than 100.
The capture flags (+0x20, +0x24) are set for a capturable enemy in sight (blocked when `getCaptureBlocker` names
one). The tactical map's order palette is updated, and the cursor (`aSystem::SetCurrentCursor`) is picked from the
class and the order. With the jump order (0x11) or in jump mode (+0x284), `JumpOK` decides: every chosen unit (from
its last queued way point when queued) and every chosen lance's units (always from the queue's end) must be within
their jump range (vtable +0x340) of a passable spot. A unit with 15 or more queued orders shows "no" (8).

`setCursorOffset` turns the arrow cursors toward the mouse: the slope from the chosen units' mean screen position
is matched against `slopeTest` (`0x7889d4`, 9 floats) for one of 8 steps in each quarter; `cursorBase` (+0x28)
counts 0..0x1f around the circle (6 on the tactical map or with none chosen; the mean with none chosen divides by
0, as the original does). The event code adds `cursorBase` to its move and attack cursors.

`CallStrike` maps a strike type (0xf8..0xfa, 0x1fb..0x1fd, 0x204) and the team (the home commander's, the Clans'
or Inner Sphere's) to an artillery kind; kinds 0, 1, 4 and 5 need the spot in the team's sight (else sample 0x33).
A network client sends it to the server (`sendPlayerArtillery`); else `CallArtillery`.

## Ported in part 4 (MC1-216)

- `InterfaceObject::handleEvent` `0x6cc4c0`: the mission's keys and clicks. Its callers (mcx.asm) are the event
  loop's game events, the camera window, the text boxes, the bar (`aMechBar::handleEvent`) and `SelBoxEvent`; they
  reach it through `interfaceHandleEvent`, which does nothing with no interface (FIX (A), `docs/fixes.md`).
- What stood for it is retired: `eventHooks.interfaceEvent` is gone. `interfaceHooks.handleEvent` is set by the
  callers' differential tests only (FIX (A), `docs/fixes.md`); production never sets it, and the real function has
  its own differential test.

## Keys and clicks

`handleEvent` splits by the event's type: 9 key down, 8 key up, 1 left button down, 4 left button up, 7 mouse move,
6 clears the selection, 0x1402 removes a unit (`RemoveMech`), 0x1403 and 0x1404 destroy or make a part's object
through the scenario. Any other type does nothing.

**Keys.** A key's command code is its scan code (0x138 and 0x11d as their left keys), with shift at bit 16, ctrl at
20 and alt at 24; the key table (+0x118, from iface.fit) maps each command to a code. Key down works only in a
mission (a scenario): the jump keys (and ctrl) set jump mode and mark the chosen movers (+0x89c); the view and map
direction keys; the map display keys (`SetDisplayType` 0..3, the map's messages 0x1a and 0x1b); zoom in and out
(camera scale 100 or 1, not while paused, asked, in a network game or with only45Pixel, then the map's zoom
button); in a network game the chat key gives the map's chat line the keyboard; the order keys pick an order
(+0xa0) and some send one at once (0xb, 0xc and 0xd); the attack keys need an armed unit chosen; the un-lance
key takes the chosen units out of their lances; the lance keys choose a lance (with shift, add it); the artillery
keys arm one of the map's four artillery buttons; the palette key; BunnyStrikesOn's strike key; and a mine layer's
key picks order 0x1f. Key up ends jump mode, resets the scroll, toggles the map, releases artillery, picks the
lance orders 0x29..0x2c and chooses every visible unit.

**Clicks.** A button press on the active pane (`mainHolder`'s, vtable +0x154) keeps the point (+0xfc, +0x100). In
jump mode it gives every chosen unit's pilot a jump to the point under the mouse at once (queued: code 2, or 4
over a jump cursor 2), a network client also sending it. A move with the button held past the drag distance (+0xa8)
starts a drag box in the pane: from the press point (absolute) to the mouse (relative to the pane), kept at the
pane's +0x4c0..+0x4cc. Letting go of a drag chooses every unit whose screen point lies in the box (shift adds to the
choice). Letting go of a click on another pane makes it the active pane. Otherwise the click is an order by what is
under the mouse (`mouseClass`, from `UpdateMouseState`) and the order picked; with no order the click does the
class's own thing. Class 0 (one of ours): the unit is chosen (shift adds or takes it out); the orders attack it,
jump to it, guard or follow it, or make a lance of the choice (0x29..0x2c) led by it. Classes 1 and 6 (an enemy):
attack it, or capture it when it can be. Class 2 (an enemy disabled): with nothing chosen it is marked and shown on
the map; else the units move to it. Class 3 (an ally): the units follow it. Class 4 (a sensor contact): they move to
it. Class 5 (a building or terrain object of ours, or destroyed): a destroyed one is moved to, one of ours is reached
by a path, the others attacked. Class 7 (the ground): a move (a run with order 3), a jump and orders 0x13 and 0x1f
to the spot under the mouse; order 0x4a lets the camera go and centers it there. Order 0x32 calls an artillery
strike at the spot (one of the home commander's large strikes) and redraws the map's artillery buttons.

## Stood in for

`tacticalMapHooks.setDisplayType` stands for
`TacticalMap::SetDisplayType` (MC1-208), `tacticalMapHooks.togglePalette` for `TogglePalette` (`0x73ec90`,
MC1-206); `parserHooks` for `MultiPlayer::sendPlayerOrder` and `sendPlayerMoverGroup` (MC1-171). Unset, nothing
happens.

The other systems call the interface through `interfaceStartScenario`, `interfaceEndScenario`, `interfaceAddMech`,
`interfaceActivateMech`, `interfaceRemoveMech`, `interfaceMechIcon`, `interfaceSetPoint` and
`interfaceObjectAttacked`. With no interface, these do nothing (FIX (A),
`docs/fixes.md`). The callers (mcx.asm): `Mission::StartScenario` and
`EndScenario` (`0x72bb34`, `0x72bd48`); `MoverGroup::addToGUI` (`0x667a44`); `ActivateMech` from the ABL's unit
activation (`0x632f46`, `0x632fa6`) and `TacticalOrder::status` boarding a vehicle (`0x6c792f`); `RemoveMech` from nine deaths and removals (`0x65b473`, `0x65df51`,
`0x65e33e`, `0x65e6b6`, `0x66a1f8` (`GroundVehicleType::handleDestruction`, MC1-217), `0x675ffe`, `0x67d563`,
`0x67e7b6`, `0x6cee3c`); `GetMechIconFromID` from the mission results screen (`0x72dfe4`, `0x72e67d`, `0x72f30e`); `setPoint` from
`MoverGroup::disband` and `setPoint` (`0x667855`, `0x667897`, `0x6678ab`); `ObjectAttacked` from
`MechWarrior::handleTargetOfWeaponFire` (`0x6aacf1`). The tactical map's video window writes the bar's pressed id
(`0x7401c4`) and asks `IsSelected`, `AnySelected` and `JumperSelected` directly. `interfaceHooks.called` lets the tests watch these calls: it changes
nothing and returns nothing.

The original leaves some of the interface's fields to whatever the heap held (the constructor sets only some;
`FriendlyMechIcon`'s +0x4ac and +0x51c..+0x528 are set only when used). The port starts them at 0, and so does
the differential test's original side, so the test compares them.

## Tests

- `tests/differential/test_iface.py`: the original against the port (see its docstring). Over 40 scripted units it
  covers init over random `iface.fit`s, the bar's calls, the dance frame by frame, display's pixels, the buttons'
  drawing (their ports' pixels), enter, leave and events, the selection, the parser and its orders.
  Part 3 adds the cursor over scripted worlds (units, a repair bay, the three object lists, a camera window, a
  network game with its player table), `JumpOK` with queues and lances, the cheats, `CallStrike` and the tags.
  `AddSalvageIcon` is left out: its icon is never made, and both sides read through address 0.
  Part 4 runs `handleEvent` with every event kind over a full interface: a tactical map, its artillery and palette
  buttons, a main holder, a camera window with its drag box, and the pilots' order queues; keys from the key
  table, presses, drags, releases and clicks in every mouse class.
- `tests/test_iface_bounds.cpp`: the guards in `docs/fixes.md`, a mission's start and end, `setUnit`, a lance made
  from a button, `handleEvent` with no pane, drags in panes with and without a box, the un-lance and chat keys and a
  lance from a click, and what MCX.EXE never calls, under the address sanitizer.
