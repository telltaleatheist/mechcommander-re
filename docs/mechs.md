# Mechs

`BattleMech` (`src/Object/mech.h`) is the mechs' own class, class 2: 0x958 bytes, vtable `0x0077ecb0`. MC1-108 ported
what the pilots' orders reach; MC1-126 ported how a mech is made, set up from its profile and saved.

- Tail fields past a mover's 0x8a0 bytes (every one in `mech.h` with its offset): +0x8a0 the weight class
  (`getMechClass`'s), +0x8a4 the chassis rating, +0x8a8 the legs' status (0 sound, 2 one leg gone, 3 both gone),
  +0x8a9 the torso's (1 when its location is hurt but not destroyed), +0x8aa..+0x8ad the arms' and legs' actuators'
  items, +0x8ae the gyro's, +0x8af the jump jets counted, +0x8e0..+0x8e8 the torso's and arms' rotations, +0x8f4 the
  status window, +0x934 the most damage it can do a volley, +0x938 its description (`systemHeap`), +0x93c the
  profile's pilot, +0x940 set when a mech was left whole for salvage, +0x944 the profile's NotMineYet,
  +0x94c..+0x954 its description, name and variant numbers.
- **`calcLegStatus`** (`0x006785b0`) works the legs' status out from body locations 6 and 7: both destroyed is 3 (the
  pilot's alarm 6 goes off, 0x42), one is 2 (the pilot radios 0x1e; with the right leg gone it is said once, not again while the status stays 2, but
  with only the left leg gone it is said on every call), neither 0. FIX (A): no pilot, no radio message (the
  alarm's pilot test is the original's).
- **`calcTorsoStatus`** (`0x00678630`): 1 when location 1's state is 1.
- **`isCaptureable`** (`0x00682a80`, slot 0x120): left whole for salvage (+0x940), on the home team's side and not
  destroyed. FIX (A): no home team, no capture.

Checked against the original in `tests/differential/test_refit_direct.py` (the two statuses, the slot) and
`test_refit.py` (the slot in the capture order).

## Made, set up and saved (MC1-126)

- **`BattleMechType::createInstance`** (`0x00676820`): the block (0x958), the base classes' inits in the
  original's order, `init()`, then `init(ObjectType*)`; a failure answers none (the block isn't let go, as the
  original's), success takes the next object id.
- **`init()`** (`0x00676b60`): eight body locations (0xa0 bytes in `objectCache`, each cleared but its last byte)
  and eleven armor plates (0x58 bytes, not cleared: the heap's until a profile reads them), and the tail's starting
  values (the weight class 1, +0x8b0 -100, +0x8c4 -1).
- **`init(ObjectType*)`** (`0x00676c70`): the type's structure per location, chassis, alignment and crash numbers;
  its dynamics (`-0x5fff8` when none is made); its MechActor (the appearance type must be a mech's, `0x01xxxxxx`,
  else `-0x5fff6`); +0x7c8 1000.
- **`setControl`** (`0x00676eb0`): kind 1 a player's control, 2 the AI's, 3 the network's, each dropping the old
  one; any other kind `-0x5fffb`. The orders' kind must be 1 or -1 (`-0x5fff9`).
- **`init(FitIniFile*)`** (`0x006770c0`) reads a `MechProfile`: General (Name, ChassisBR, CurTonnage, DescIndex
  and its string, +300, NameIndex, NameVariant, Pilot, icon, NotMineYet), Engine, MovementSystem (optional: the
  crash numbers, and the yield-time bug in `docs/discoveries.md`), Armor, MaxArmorPoints and CurArmorPoints (11
  plates), the items (other, weapons, ammo, as the elementals' and vehicles'), then the eight locations: each its
  CASE, structure, hot spot and critical spaces (`uc[2] Component:%d`: the item and a second number). A space's
  item is told its location and, by its form, becomes the mech's cockpit, engine, life support, sensor, gyro, ECM,
  probe, jammer or an arm's or leg's actuator; anti-missile systems are listed at +0x151 (the count read as a
  signed byte, as the elementals'; a Fatal at 16). Then the ammo types, the longest range, the legs' and torso's
  statuses, the combat values, the most damage and the weight class. A location's state is 2 when its structure is
  gone (or the fraction is NaN: a type with 0), 1 at half or less, else 0.
- **`write`** (`0x00678230`) saves the mech after BigGameObject's fields: its names, the type's numbers, each
  location (its CASE, its critical spaces' raw bytes with their padding, its structure), the armor's raw 0x58 bytes,
  the item counts and the items' records, and the tail's items and speed. Its three item loops each start at item 0
  (`0x00678363`, `0x006783c5`, `0x0067842b`; `docs/discoveries.md`). `init(File*)` (`0x00678220`), its reader,
  does nothing.
- **`calcCV`** (`0x00678530`), **`calcMaxTargetDamage`** (`0x00682ac0`: each weapon's damage a volley, missiles by
  whole clusters of `ClusterSizeSRM`/`ClusterSizeLRM`, times 10 over its recycle time, times 100),
  **`damageLoadedComponents`** (`0x00683000`: every critical space with a nonzero second number hits its item once,
  through slot +0x308), **`destroy`** (`0x00678830`: the description let go; an open status window closed through
  slot +0xf4), **`getPositionFromHS`** (`0x0067ad50`: a hot spot's point for the appearance's gesture and frame,
  turned by the mech's facing (through `frame_of_ref::my_acos`, `0x0067af50`) and its torso's or arm's rotation,
  in steps of 11.25 degrees) and the small slots (`isCrippled`, `getWeaponHeat`, `canMove`, `canJump`,
  `canPowerUp`, `getIfaceName`).
- Not here: `hitInventoryItem` (`0x0067e800`, MC1-133; until then `battleMechHooks.hitInventoryItem`, else 0) and
  the status window (`closeStatusWindow` `0x00682a20` and `MechStatusWindow`, MC1-131).

Checked against the original in `tests/differential/test_mechs.py` (every BattleMechType packet, the disc's 89
profiles and the test's, write's file byte for byte) and `tests/test_mechs_bounds.cpp` (the guards).

