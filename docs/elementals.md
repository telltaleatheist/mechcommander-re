# Elementals

Elementals are the Clans' armored infantry, and the marines a building sends out are elementals too (the scenario's
`DefaultPilotId` 653 is the `ElementalType` "Hicks", its profile `Pem00001.fit`; how a building makes them:
`docs/buildings.md`, "Marines"). The original's `elemntl.cpp` (`L:\mcx\Object\`, 33 functions, about 14.4 KB) is
ported in three parts:

- **Part 1 (MC1-109):** making one, its profile, its control, hits, its combat value and the small virtuals.
- **Part 2 (MC1-110):** movement.
- **Part 3 (MC1-111):** drawing and firing.

The type (`ElementalType`), the actor (`ElementalActor`, `docs/sprites.md`), the AI control and its orders
(`ElementalAIControl`, `ElementalControlData`, `docs/objects.md`) and the dynamics were ported before.

## The object

| Class | Size | Heap | What |
|---|--:|---|---|
| `Elemental` | 0x8d8 | `objectCache` | class 4 (+0x4), vtable `0x0077d424`, a `Mover` (`docs/movers.md`) and from +0x8a0: jump range (+0x8a0, the profile's), +0x8a4 (-100), jumping (+0x8a8), the jump's goal (+0x8ac), +0x8b8, +0x8bc, its health whole and now (+0x8c0, +0x8c4: `init()` sets both to 11, then the type gives the whole and the profile the now), +0x8c8, whether its type can jump (+0x8cc), +0x8d0, the unit carrying it (+0x8d4) |

`createInstance` (`0x0065b4b0`) runs the chain the original's constructors inline:

1. `BaseObject::init`, `GameObject`'s constructor, `BigGameObject::init`.
2. The frame reset to the world's (`frame_of_ref::reset_to_world_frame`, `0x0065b550`).
3. The status and move chunks' `init`, then `Mover::init` and `Elemental::init`.
4. `init(type)`. When it fails, there is no object and the block stays in the heap, as the original.
5. Its id, the next one.

`init(type)` (`0x0065bd10`) does the following:

- gives it its type's side and whole health;
- makes its dynamics from the type's (`-0x5fff8` with no room);
- makes an `ElementalActor` for the type's appearance: `-0x2fff7` with no such appearance, `-0x2ffff` with no room,
  `-0x5fff6` when the appearance isn't an elemental's (`0x08xxxxxx`), the actor already made;
- sets its class to 4 and +0x7c8 to 1000;
- copies whether the type can jump (+0x8cc).

What no init writes is what `objectCache`'s block held, on the original. Mover's fields like that are listed in
`mover.h` ("init leaves it").

`setControl` (`0x0065bf00`) takes a control kind and an orders kind:

- **Control 1** is the player's control (`PlayerControl`), **2** the AI's (`ElementalAIControl`), **3** keeps the one it has. Anything else answers `-0x5fffb`.
- 1 and 2 let the old control go, but not its orders: those stay in the heap, in both.
- **Orders 3** are `ElementalControlData`. Any other kind answers `-0x5fff9`, with the control already set.

## The profile

`init(FitIniFile*)` (`0x0065c0b0`) reads the profile in a fixed order. A missing entry's error is the answer, and
what was read before it stays.

1. **Header:** FileType must be "ElementalProfile", else -1. `PE000001.FIT` on the disc is a ground vehicle's profile, and answers -1.
2. **General:**
   - Name: the interface name, from `systemHeap`;
   - CurTonnage, CurHealth;
   - icon: 19 bytes, into the mover's name field.
3. **Engine:** MaxMoveSpeed (a byte), JumpRange (a float).
4. **InventoryInfo:** NumOther, NumWeapons, NumAmmo (bytes). The items come from `objectCache`: -2 when there is no room, which includes a profile with no items at all. The inventory pointer is then null: an inventory from an earlier profile is let go of, not freed.

Then the items, each from its own block "Item:<n>":

- **The other items** (MasterID). A cockpit, engine, life support, ECM or probe has its index kept. A sensor gets a sensor from the manager, set to its part's range. An anti-missile system (by its master id, either side's) is added to the list at +0x150 (a count, then the indices). The 16th is a Fatal, "Too many Anti-Missile Systems", and the list goes on: past the 31st its indices are written over the fields after it (+0x170 on: the float at +0x170, the speed at +0x178, the frame flags, the group pointer, up to +0x1d0), and from the 128th, its count read as a signed byte, over the fields before it (+0xd1 to +0x150: the name's end, the inventory and ammo pointers and counts, the pilot and sensor pointers, the weapon ranges), the 255th over the count itself. Kept, as the original: it stays inside the object.
- **The weapons** (MasterID, FacesForward):
  - Effectiveness is damage × 10 / recycle time, then times the long range × (1/24 as a float), each step through `_ftol`.
  - Each weapon has 31 range ratings, 8 bytes each, cleared, from `objectCache`. With no room, it's a Fatal.
  - The weapon's effect type is loaded, its number from `weaponFXTable` (32 words at `0x00793dd0`).
  - An anti-missile system among the weapons goes on the list too.
- **The ammo:**
  - Amount is read as a long, else as a byte; -1 means the part's own count.
  - The type is -1 until matched.
  - Its health is the part's.

Then:

- the ammo totals (`Mover::calcAmmoTotals`, `docs/movers.md`);
- each weapon's and each anti-missile system's ammo type;
- the longest-range weapon;
- the weapons' effectiveness, the most it can be, then now;
- the combat values, whole and now. An elemental whose type can't jump (a marine) gets 50000 for both.

`loadElementalGameSystem` (`0x0065a8b0`) reads `gamesys.fit`:

- `[Elemental:Collision]`: DamageOnImpact (`0x007dd0c8`).
- `[Elemental:Combat]`: NoJumpRange (`0x0078f100`, 75 by default). Missing, it is an Assert, and the answer is still 0.

## Combat value

`calcCV(maximum)` (`0x0065c9c0`) adds up:

- the weapons' CVs (all of them with maximum, else the working ones), times `(speed - 18) / 18 + 1`;
- its health (whole with maximum, else now);
- **the float in bytes 0x1c to 0x1f of the mover's name field** (+0xe4). The icon name is read into the first 19 bytes of that field, so this is whatever the field's tail holds. A kept quirk.
- ten times the target-movement modifier for its speed. `TargetMoveModifierTable` (`0x00790d58`) is five rows: up to 6, 12, 18, 27 and 999 m/s give 0 to 4. A speed past 999 reads the word after the table, which is `MechClassWeights[1]`'s bits read as an integer; the port reads that global by name (FIX (A)).
- the other items' CVs.

The sum goes through `_ftol`.

## Hits

`handleWeaponHit` (`0x0065e600`) ignores a hit in these cases: no shot, no damage, hit location -1, or the elemental is already destroyed. Otherwise:

- The attacker becomes `BadGuy`.
- The damage comes off its health through `_ftol`.
- **At under 1 health,** its pilot hears it is incapacitated.
  - A marine (its type can't jump) has its pilot's alarm 7 triggered. +0x794, +0x8b8 and +0x798 are cleared, its status is 2 (destroyed), and the interface's `RemoveMech` gets its part id.
  - A jumper is its type's to destroy (`ElementalType::handleDestruction`).
- **Either way:**
  - The damage is added to +0xf4 and the damage rate's tally.
  - The pilot's alarm is triggered: 1, or 10 for a shot with no weapon (master id below 0) from an attacker, the cause being the attacker's part id.
  - The combat value is worked out again.

## The rest

- `isJumping` answers +0x8a8 and copies the jump's goal.
- `getJumpRange`, for one whose type can jump: 32 offsets at a cost of 20, and a range of a vertex's width in world units. For one that can't, 0, with the counts untouched.
- `getVitalInfo`: Mover's record, then the jump range, +0x8bc and the two healths, each word copied as it is.
- `calcAttackChance` is Mover's (`0x0068c770`) for a weapon index, and -1000 for anything else.
- `getThrottle` is the orders' throttle.
- `canJump`: the jump range is over 0.
- `getPositionFromHS` is its position.
- `getBodyState`, `calcHitLocation`, `hitInventoryItem`: 0.
- `inTransport`: it has a carrier. `isMarine`: it can't jump (no jump range; not the type's flag, which the hit reads). `canFireWeapons`: it isn't jumping.

## Hooks

Each is unset until its code is ported:

- `elementalHooks.moverAttackChance`: `Mover::calcAttackChance` (`0x0068c770`, not ported yet). Unset, it answers 0.
- `elementalHooks.removeMech`: `InterfaceObject::RemoveMech` (`0x006d05f0`).
- `objectTypeHooks.handleDestruction`: `ElementalType::handleDestruction` (`0x0065b3b0`).

## Guards (FIX (A))

Each is listed in `docs/fixes.md` and tested in `tests/test_elementals_bounds.cpp`, plain and under the address
sanitizer:

- **No pilot:**
  - `handleWeaponHit` tells no one; the original calls the pilot's functions through 0.
  - `getThrottle` with no control or orders answers 0.
- **Controls:** `setControl(3)` with no control answers `-0x5fffa`; the original writes the orders through address 8.
- **Profile, `init(FitIniFile*)`:**
  - With no Name, the name is empty; the original copies its stack buffer's leftovers.
  - With no room for the name, there is none.
  - A sensor when the manager has none left is not set.
  - No room for the ratings: nothing cleared.
  - An effect number past the table loads nothing.
- **Weapons and ammo:** `getWeaponShots`, `calcAmmoTotals` (`docs/movers.md`, "The weapons").

## Tests

- `tests/differential/test_elementals.py` (`diff_elementals`, about 20 s) runs on `test_buildings.py`'s world. That world has OBJECT2.PAK's types, the sides and the sensor manager, plus real pilots and the game's parts table (`compbas.csv`, read from MISC.FST). The test:
  1. Reads `loadElementalGameSystem` on files with each block or entry missing.
  2. Makes elementals with `createObject` from both ElementalType packets, each with its own pilot and a control.
  3. Gives each the disc's three profiles (from MISSION.FST) and 60 profiles of the test's: random parts, amounts as a long, a byte or -1, an entry missing, a wrong FileType.
  4. Runs 1500 random calls on random fields, including `setControl` again.
  5. Compares after each step: the 0x8d8 bytes, the items, the control, the actor, the pilot, the logs, the Fatals, and the heaps every 100 rounds.
  6. Deletes every elemental.
- What it masks:
  - The fresh block, zeroed on the original as `operator new` hands it out, so fields no init writes match the port's.
  - The actor's two unwritten words.
  - The C++ parts' blocks (actor, control, orders, dynamics, the inventory's 0x20-byte items), compared field by field.
  - The pilots' blocks.
  - The slack past what was asked in the name, totals and ratings blocks.
  - After a profile that fails, the items init never reached (and the unread bytes of the one it stopped in).
- Never asked, because the original crashes: a hit with no pilot, `getThrottle` with no control, `getVitalInfo` with no interface name, a profile with no Name. Those are the bounds tests'.
