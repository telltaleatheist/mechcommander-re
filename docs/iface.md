# The in-mission interface (MC1-190 part 1; MC1-214, 215, 216 after)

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

## Stood in for (MC1-214, MC1-215)

`interfaceHooks` (each named with its story): `FriendlyMechIcon`'s `SetID` and its overrides (`init`, `destroy`,
`draw`, `display`, `drawBox`: unset, `aObject`'s run), its event routine, `IsSelected` (by part and by lance),
`IsOurs`, `ClearMechSelection`, `DeselectEnemy`, `SelectLance`, `DeselectLance`, the `Parser` (`new` and
constructor, `delete`, `init`, `ClearSubjects`, `AddSubject`, both `RemoveSubject`s) and `HideTags`. Unset, nothing
happens and nothing is selected.

The other systems call the interface through `interfaceStartScenario`, `interfaceEndScenario`, `interfaceAddMech`,
`interfaceActivateMech`, `interfaceRemoveMech` and `interfaceMechIcon`. With no interface, these do nothing (FIX (A),
`docs/fixes.md`). The callers (mcx.asm): `Mission::StartScenario` and
`EndScenario` (`0x72bb34`, `0x72bd48`); `MoverGroup::addToGUI` (`0x667a44`); `ActivateMech` from the ABL's unit
activation (`0x632f46`, `0x632fa6`) and `TacticalOrder::status` boarding a vehicle (`0x6c792f`); `RemoveMech` from nine deaths and removals (`0x65b473`, `0x65df51`,
`0x65e33e`, `0x65e6b6`, `0x66a1f8` (`GroundVehicleType::handleDestruction`, MC1-217), `0x675ffe`, `0x67d563`,
`0x67e7b6`, `0x6cee3c`); `GetMechIconFromID` from the mission results screen (`0x72dfe4`, `0x72e67d`, `0x72f30e`). `interfaceHooks.called` lets the tests watch these calls: it changes
nothing and returns nothing.

The original leaves some of the interface's fields to whatever the heap held (the constructor sets only some;
`FriendlyMechIcon`'s +0x4ac and +0x51c..+0x528 are set only when used). The port starts them at 0, and so does
the differential test's original side, so the test compares them.

## Tests

- `tests/differential/test_iface.py`: the original against the port (see its docstring). It covers init over random
  `iface.fit`s, the bar's calls, the dance frame by frame, display's pixels, and the calls made of MC1-214's
  functions.
- `tests/test_iface_bounds.cpp`: the guards below, and a mission's start and end under the address sanitizer.
