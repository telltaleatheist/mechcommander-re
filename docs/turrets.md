# Turrets

A turret stands on a terrain vertex, is drawn by a ground vehicle's or a pop-up's appearance (`docs/appearance.md`),
and turns toward a target it holds, firing when its weapon is ready. The original's `turret.cpp` (`L:\mcx\Object\`,
`TurretType` ported earlier, `docs/objects.md`). MC1-184 ported the turret's setting up, being seen, drawn, burned and
hit (part 1); aiming and firing are part 2 (MC1-185).

## The object

`Turret` (`src/Object/turret.h`): 0x168 bytes, vtable `0x0077ffe8`, class 0x1e, a `BigGameObject`. `createInstance`
(`0x0069d960`) sets the first update to run (+0x84), no appearance (+0x88), place 0 (+0x94, +0x98), no fire (+0xcc),
damage state (+0xd4, +0xd0), name (+0xf4), what it has seen for each side (+0xf8, +0xfc), its target (+0x104), its
smoke and time (+0x114, +0x10c), facing (+0xd8), awake and bar flags (+0xe0, +0xe4 both 1), roster index -1 (+0x11c)
and fire chunks 0 (+0x124, +0x120). The rest (+0x8c, +0x90, +0xa4 to +0xc4, +0xf0, +0x110, +0x128 to +0x167) is
whatever `objectCache`'s block held.

`init(type)` (`0x006a1300`) makes the appearance by the type's appearance id: `0x05xxxxxx` a `GVAppearance` (bar
flag +0xe4 = 1, ground flag +0xe8 = 1), `0x09xxxxxx` a `PUAppearance` (both 0), anything else fails with
`0xfffd000a`; no list of appearance types answers `0xdcdc0007`. It gives the turret the Clans' side (-1), makes the
type's AttackRadius its extent when given, sets potential contact 2, copies tonnage and the explosion's damage and
radius from the type, and copies its name from the text table.

## Update, seen, drawn

`update` (`0x0069e080`): the first one places it (`placeOnVertex`, `mapVertex` with its own Assert text,
the appearance's first frame and bounds), a destroyed turret clears its extent flag and goes no further. Then:

1. As a server (or in no network game) a target out of reach (the turret's extent radius squared against the
   distance squared, an unordered compare lets go), disabled or destroyed is let go.
2. `awake` is `getAwake()`. On the turn after the first, awake and not yet seen for its side, it marks what it sees
   (`Terrain::markSeen`, 360 degrees, the scenario's sight range) and notes it done (+0xf8 Inner Sphere, +0xfc Clans).
3. Awake with a target: the facing takes the whole turn toward it when that is more than 2 degrees off (the clamp the
   original wrote picks the same value), and a pop-up's combat mode opens; without one it closes. Not awake: a
   pop-up closes. The bar flag (+0xe4) follows the appearance's state.
4. A destroyed-less turret with a target, a ready weapon (`isWeaponReady`, part 2), awake and the server fires
   (`fireWeapon`, part 2). Weapon fire chunks pending (+0x124 > 0) go through the virtual at +0x1d0.

Part 2's three functions are `turretHooks` (`isWeaponReady`, `fireWeapon`, `updateWeaponFireChunks`); unset, the
turret answers not ready and sends no chunks.

`render` (`0x006a0cd0`): nothing before the first update; the appearance told whether it is visible and updated; a
blip for a contact seen as type 2 (shape by tonnage: over 50, over 35, else; named `tblip1` to `tblip3`; the frame
steps by one each draw, unlike a building's timed step). If seen this turn, its haze by corners seen
(`seenCorners`, from the vertex's own row and column) is put in the appearance (+0x84 of a ground vehicle's, +0x64 of a
pop-up's) and it is drawn when a ground vehicle's appearance sees a corner, a pop-up's sees all four, or the type is
number 0x2f2 and sees one; its fire is drawn after. With `drawExtents`, the extent's circle.

`isVisible` (`0x0069e010`), `isRevealed` (`0x006a0b10`), `enemyRevealed` (`0x006a0bf0`, the other side's maps)
and `getPositionFromHS` (`0x0069edc0`, the fire offset turned by the facing plus 45 degrees) are as the buildings'.

## Burning and hits

`lightOnFire` (`0x006a0a20`): no blown effect (-1) makes a 1-damage hit on itself (in a network game only the server);
otherwise it makes its fire (potential contact 3, tonnage 40, its owner) and adds the time to burn.

`handleWeaponHit` (`0x006a15c0`): sends the hit chunk when asked, adds the shot's damage, and at the type's DmgLevel
the turret is destroyed: its appearance goes to the destroyed state (a ground vehicle's state 2, a pop-up's
`setDestroyed`), its smoke is put on it and ended when its time (-30) is out, the extent flag clears, status 2, and
(if not already on fire) the blown effect is made (a fire becomes its own, anything else goes on `objectList`'s first
list) and the explosion. The damage is not clamped to DmgLevel, and an already destroyed turret takes the hit again.

## The network roster

A new turret in a network game is put on `MultiPlayer`'s roster (`addToTurretRoster`, `0x00605aa0`): 64 at most (a 65th
is a Fatal), its index in +0x11c. `objectBlockHooks.addToTurretRoster` stands in only for a test's stand-ins.

## Where the appearances read it

Appearances read their object as an `ObjectStandIn` (`docs/appearance.md`). A real `Turret` is found by class and
`dynamic_cast` (`turretDrawOffset`, `turretFacingOf`, `turretFieldE4`, `popUpDrawOffsetOf`, `damageLevelOf`,
`src/Appear/appear.cpp`); a stand-in still works.

## Tested

`tests/differential/test_turrets.py` (`diff_turrets`): every turret packet made twice; random rounds of update (a target
drawn in and out of reach, the weapon's answer drawn), render passes, visibility, hits, fire, the type's fields; each
compared with the original, the weapon hooks' log in order. Not asked there: the markSeen branch (needs a terrain
object; both sides start seen), a turret with smoke, `awake == 0`. `tests/test_turrets_bounds.cpp`: off the map, no
appearance, no list of appearance types, no target, a full roster.
