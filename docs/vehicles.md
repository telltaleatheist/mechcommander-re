# Ground vehicles

`GroundVehicle` (`src/Object/gvehicl.h`, the original's `gvehicl.cpp`) is the vehicles' own class, class 3, a `Mover`
(`docs/movers.md`) with the tail below. Ported so far: making one, its profile, its control, its combat value, its
crew and the refit calls (MC1-108, MC1-118); the vehicle's movement, firing and drawing are later stories. The type
(`GroundVehicleType`) is in `docs/objects.md`.

## The object

| Class | Size | Heap | What |
|---|--:|---|---|
| `GroundVehicle` | 0x948 | `objectCache` | class 3 (+0x4), vtable `0x0077e208`, a `Mover` and from +0x8a0: +0x8a0, +0x8a4 (1), +0x8a8 (1), the turret's rotation (+0x8ac), +0x8b0, +0x8b4 and +0x8b8 (written with the appearance's class), the status window (+0x8bc), its smoke (+0x8c0), +0x8c4 (set for a captured vehicle), whether it refits (+0x8c8), 1 while it refits a unit (+0x8cc), its type's MineSweeper (+0x8d0), +0x8d4 (-1), laying mines (+0x8d8), its type's MinesToLay (+0x8dc), +0x8e0 and +0x8e4 (-1), whether it can carry elementals (+0x8e8), the ten it carries (+0x8ec), four seated pilots (+0x914), how many seats (+0x924), the crew's name (+0x928, `systemHeap`), NotMineYet (+0x92c), the marine `createVehiclePilot` made (+0x930), +0x934, the profile's BattleRating (+0x938, -1 none), DescIndex (+0x93c), NameIndex (+0x940), +0x944 |

`GroundVehicleType::createInstance` (`0x0066a220`) runs the chain the original's constructors inline, as the
elementals' (`docs/elementals.md`):

1. `BaseObject::init`, `GameObject`'s constructor, `BigGameObject::init`.
2. The frame reset to the world's, the status and move chunks' `init`, `Mover::init` and `GroundVehicle::init`
   (`0x0066a5b0`: the body locations (five, from `objectCache`), the armor block (0x28 bytes) and the tail's defaults).
3. `init(type)`. When it fails, there is no object and the block stays in the heap, as the original.
4. Its id, the next one.

What no init writes is what `objectCache`'s block held, on the original: +0x8a0, +0x8b8 (so a vehicle of a
`PUAppearance` keeps 0), BattleRating and DescIndex until a profile is read.

`init(type)` (`0x0066a6b0`) copies the type's side, chassis, tonnage class, crash and yield settings, mine sweeper and
mines, refit points (a refit vehicle when there are any), whether it carries elementals and its seats; then:

- makes its dynamics from the type's: `-0x5fff8` with none;
- makes an appearance by the type's class: a `GVAppearance` (`0x05xxxxxx`) or a `PUAppearance` (`0x09xxxxxx`).
  `-0x2fff7` when the list has no such appearance, `-0x2ffff` with no room, `-0x2fff6` when the appearance isn't of the
  class. The disc's vehicle types all take the first.

`setControl` (`0x0066a970`) takes a control kind and an orders kind, as the elementals': 1 the player's, 2 the
AI's, 3 keeps the one it has. The failures answer `-0x5fff9` (orders), `-0x5fffa` and `-0x5fffb`, as the original.

`destroy` (`0x0066b8b0`, run by the destructor) lets the crew's name go and, when it has a status window, closes it
through the virtual at +0xf4 (`closeStatusWindow`, `0x006724b0`, not ported: the base class's answers 0).

## The profile

`init(FitIniFile*)` (`0x0066ab80`) reads a vehicle's profile (`PV*.FIT`, 63 on the disc) in the elementals' order
(`docs/elementals.md`, "The profile"). A missing entry's error is the answer, and what was read before it stays.

- **Header:** FileType must be "GroundVehicleProfile", else -1.
- **General:** Crew (the crew's name, from `systemHeap`), NotMineYet, DescIndex (the interface name is string
  `700 + DescIndex`, from `systemHeap`), NameIndex, CurTonnage, Status, icon (into the mover's name field),
  BattleRating (-1 when missing).
- **Engine:** Tonnage, Rating, MaxMoveSpeed (a byte). An optional **MovementSystem** block gives the crash settings
  (CrashAvoidSelf, CrashAvoidPath, CrashBlockSelf, CrashBlockPath, CrashYieldTime), each kept when missing.
- **Armor:** Type, Tonnage.
- **InventoryInfo and the items:** as the elementals' (`docs/elementals.md`): NumOther, NumWeapons, NumAmmo, then
  each "Item:<n>" block: the sensor, the anti-missile systems, each weapon's effectiveness, its 31 range ratings and
  effect, the ammo. -2 when there is no room for the inventory.
- **The five locations** (Front, Left, Right, Rear, Turret): CurInternalStructure, MaxArmorPoints, CurArmorPoints.
  A location's state follows from its structure left over its most (the type's): none is destroyed (2), over a half
  whole (0), else damaged (1).

Then the ammo totals, each weapon's and each anti-missile system's ammo type, the longest-range weapon, the weapons'
effectiveness (most, then now) and the combat values (whole, now). A refit vehicle's fifth plate takes its type's
RefitPoints, whole and now.

## Combat value

`calcCV(maximum)` (`0x0066b710`) answers the profile's BattleRating when it has one (not -1). Otherwise it adds:

- the weapons' CVs (all with maximum, else the working ones), times `(speed - 18) / 18 + 1`;
- the five locations' structure and the five plates' armor points (whole with maximum, else now);
- the float in bytes 0x1c to 0x1f of the mover's name field (+0xe4), as the elementals' (a kept quirk);
- ten times the target-movement modifier for its speed (`TargetMoveModifierTable`, as the elementals'; a speed past
  the last row reads `MechClassWeights[1]`'s bits, FIX (A));
- the other items' CVs.

The sum goes through `_ftol`.

## Crew, disable, effectiveness

- `createVehiclePilot` (`0x0066dc40`) makes the vehicle's marine: the elemental type `DefaultPilotId` (653), its profile
  `marineProfileName` ("PEM00001") from `profilePath`, the vehicle's pilot taking it as its unit (and its orders
  cleared, then sent to the point (0, 0, 0)), the vehicle's side, position and frame. Its part id is `0xfff` less
  the marines made so far, its list the side's mech list, its palette the side's (`0x1d` Clan, else `0x20`). With no
  marine made, a Fatal, and the vehicle has none (FIX (A)).
- `disable(cause)` (`0x0066d830`): `Mover::disable`, +0x794 cleared and a smoke (object type `0x1c2`) made, owned by
  the vehicle and put at its position.
- `getTotalEffectiveness` (`0x00672520`): 0 when destroyed or disabled; otherwise the pilot's wounds (a table of seven
  steps: 1, 0.95, 0.85, 0.75, 0.5, 0.3, 0) times the four sides' plates (`current / most * 0.6 + 0.4` each), the
  turret's (1 when it has no plate) and the weapons' share (1 when none can fire).
- `getPositionFromHS` answers its position; `getIfaceName` its interface name.

## Guards (FIX (A))

Each is listed in `docs/fixes.md` and tested in `tests/test_gvehicles_bounds.cpp`, plain and under the address
sanitizer:

- **Type:** a type with no dynamics, or no appearance list, answers the errors above; the original calls through 0.
- **Crew and name:** no Crew in the profile gives an empty name; no room for the crew's or the interface name leaves
  none.
- **Profile:** no sensor left sets none; no room for the ratings clears none; an effect number past the table loads
  none; no ammo totals matches no ammo type.
- **`calcCV`:** a speed past the table's last row.
- **`getTotalEffectiveness`:** no pilot is no wounds; wounds outside 0 to 6 (or NaN) take the table's ends.
- **`createVehiclePilot`:** no marine made leaves it at the Fatal; no pilot leaves the pilot's calls out.

## Tests

- `tests/differential/test_gvehicles.py` (`diff_gvehicles`, about 80 s) builds vehicles from the disc's vehicle types
  on both sides and compares the 0x948 bytes, the body locations, the items, the armor, the control, the appearance
  and the heaps. It gives each the disc's `PV*.FIT` profiles and random ones (lines missing, a wrong FileType; the
  Crew line is always written: without it the original copies stack garbage), then runs 1200 random calls: `setControl`,
  `calcCV`, `getTotalEffectiveness`, `disable`, `destroy`, `createVehiclePilot` (the marines it makes are compared
  too), `getPositionFromHS`, `getIfaceName`.
- What it masks: the fresh block, zeroed on the original as it hands it out; the C++ parts' blocks (compared field by
  field); the slack past what was asked in the crew's name and the armor block; the marines' map records and the
  string cache's blocks.
- Never asked of the original, which crashes (the bounds tests' for the first three): a type with no dynamics, a status
  window on a vehicle (the original calls a function we haven't ported), a pilot-less vehicle's effectiveness. A
  pilot-less vehicle's `createVehiclePilot` is asked of the port alone, at the end.
- The refit calls (MC1-108): `tests/differential/test_refit.py` and `test_refit_direct.py`.

## Refit and capture

- `isCaptureable` (`0x0066a340`, slot 0x120): marked (+0x8c4) or with salvage, not yet captured and not destroyed.
- `getRefitPoints` (`0x0066a390`, slot 0x1b0): a refit vehicle's points, its fifth armor location's number; 0 for
  another. FIX (A): no armor block, none.
- `burnRefitPoints(points)` (`0x0066a3b0`, slot 0x1b4): spends the points when it has that many (a NaN counts as
  enough: the x87's flags): 1, else 0 and nothing spent. FIX (A): no armor block, none spent.

The orders that use them are in `docs/pilots.md` ("Capture, refit and carrying").
