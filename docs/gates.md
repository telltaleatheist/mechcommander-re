# Gates

A gate stands on a terrain vertex and is drawn by a pop-up appearance (`docs/appearance.md`, "PU appearances"). It
opens for its side's units near it, shuts on everyone else, and as it goes it changes its map tile: the overlay that
path finding reads (`docs/pathfinding.md`) and the tile's nine movement cells. A unit standing in it when it is shut
is blown up, and the gate with it. The original's `gate.cpp` (`L:\mcx\Object\`, gate.obj, 29 functions), ported in
MC1-92 to `src/Object/gate.cpp`. Gates are made by the object block manager from the map's block records
(`docs/objects.md`, "The object blocks"); one saved as destroyed is made destroyed quietly (`destroyGate(1)`).

**A unit's jumping** is its own virtual `isJumping` (the movers' vtable +0x344: `Mover::isJumping` `0x0065baa0`,
`BattleMech`'s `0x0067e5f0`, `Elemental`'s `0x0065caf0`), called on the collider as a `Mover` (MC1-96). The mech
and elemental ports' overrides take over by themselves when they land. Until then every unit answers Mover's 0.
Only movers carry classes 2 to 4 in play; an object that isn't one is taken as not jumping (FIX (A), `docs/fixes.md`).

## The objects

| Class | Size | Heap | What |
|---|--:|---|---|
| `Gate` | 0x100 | `objectCache` | class 0x1f, vtable `0x0077dfcc`, a `BigGameObject`: first update to run (+0x84), its `PUAppearance` (+0x88), pixel offset (+0x8c, +0x90), vertex and block (+0x94, +0x98), the map vertex and its world place (+0xb4 to +0xc4), on fire and its fire (+0xc8, +0xcc), destroyed (+0xd4), locked open and shut (+0xd8, +0xdc, a script's `lockgateopen`/`lockgateclosed`), wanted open this frame (+0xe0), open, opening, shut, closing (+0xe4 to +0xf0), its name's text (+0xf8, `systemHeap`), the unit in it this frame (+0xfc) |
| `GateType` | 0x64 | the types' heap | type packet kind 0x16, the `[GateData]` block: DmgLevel (needed), BlownEffectId, NormalEffectId, DamageEffectId, BasePixelOffsetX/Y, ExplosionRadius, ExplosionDamage, OpenRadius (needed), LittleExtent (20 when not given), BuildingName (text 165 when not given), BlocksLineOfFire |

`createInstance` leaves +0x8c, +0x90 and +0xa4 to +0xc4 as `objectCache`'s block held them. `init` makes its
appearance (the type's appearance must be a pop-up's, id `0x09xxxxxx`, or it fails with `0xfffd000a`, its block
left), gives it no side (-1), makes OpenRadius the type's extent when given, and copies its name from the text table.
NormalEffectId and DamageEffectId are read and never used.

## Opening and shutting

Each `update` (after the first, which places it as a tree building's, with that file's Assert text) runs `openGate`
while it stands, then forgets the unit seen in it:

- **What it wants:** open while one of its side's units is near (always when locked open, or when its side is 0:
  such a gate stands open, shut only when locked shut or forced);
  shut otherwise, and always when locked shut or when every gate is forced shut (`GameEvents::forceGatesClosed`,
  `0x007ab1e8`, the Ctrl+Alt+G cheat).
- **Its appearance** steps through shut (0), opening (1), open (2), closing (3) (`setCombatMode`), and the gate's four
  flags follow its answer. Starting to open from shut plays sample 0x2a; starting to shut from open plays 0x2d.
- **Shut** (the appearance at state 0, every frame it stays there): the unit seen in it is blown up
  (`blowAnyOffendingObject`), unless it is a network game's client. The unit must be nearer than LittleExtent plus
  its own type's extent; it takes ten shots of 250, each at a hit location of its own, and the gate takes a shot of
  its DmgLevel + 5, which destroys it.
- **Its tile**, for the two kinds of gate type (A: 0x284, 0x287, 0x2b2, 0x2b3, 0x403, 0x405; B: 0x285, 0x286,
  0x2b4, 0x2b5, 0x404, 0x406; any other type's tile is left alone): open, all nine cells crossable and seen across (bit 14 + 2k crossed, bit 15 + 2k seen across, k from 0 to 8);
  not open, crossable unless locked shut, seen across unless its type BlocksLineOfFire. The overlay (word1's low 7
  bits) by state and side:

| | A, side 1 | A, side 0 | A, other | B, side 1 | B, side 0 | B, other |
|---|--:|--:|--:|--:|--:|--:|
| open | 0x49 | 0x49 | 0x45 | 0x47 | 0x47 | 0x43 |
| not open | 0x4a | 0x46 | 0x46 | 0x48 | 0x44 | 0x44 |
| destroyed | 0x49 | 0x45 | 0x45 | 0x47 | 0x43 | 0x43 |

The type's `handleCollision` is how a gate learns of its units. A mech, vehicle or elemental (class 2 to 4) running
into it (the collision system calls it for anything within the gate's extent, OpenRadius):

- standing (not disabled or destroyed), on the gate's side or the gate on side 0, and nearer than OpenRadius (a NaN
  distance counts as near): the gate wants to open this frame;
- standing, not jumping, and within 10,954 units (squared, 1.2e8): it is the unit the gate blows up if shut.

## Damage and fire

`handleWeaponHit` adds a shot's damage, destroyed or not. At or past DmgLevel, `destroyGate(0)` runs again on every
hit: its appearance's destroyed state, open and locked open, no extent, status 2, its tile open with the destroyed
overlay; then, unless it is burning, its BlownEffectId made (`makeBuildingFire`: kept as its fire when it is one,
which sets it burning) or, with none, 2 seconds more for its fire, and its type's explosion. So a gate whose
BlownEffectId isn't a fire explodes again with every hit.

`lightOnFire` (a fire reaching it): with no BlownEffectId, a hit of 1 (sent on by a network game's server, nothing on
a client). With one, its fire made when it has none, then given the time more to burn. A BlownEffectId that isn't a
fire (a light, say) is made and handed to `destroyObject`, whose `kill` doesn't answer `0xbeaddead`: the object and
its appearance stay in their heaps, on no list (as the original).

## Drawing

`render` (after its first update): its appearance played on, on screen when its vertex projects (`isVisible`). Seen
this turn, its haze from its vertex's seen corners is put in the appearance's +0x64, which the pop-up's draw never
reads (`docs/appearance.md`, "A pop-up's tint"), and it is drawn while any corner is seen; then the extent's circle
when `drawExtents` is on. The original also reads the side's Seen bit flags in `render` and lets the answers go. `isRevealed` is any of its four corners seen by the home side (the Clans' bits when the home side is the Clans). The appearance draws it at
its pixel offset (the type's BasePixelOffset when either is given, else its block list's) and its damage bar from the
type's DmgLevel (`popUpDrawOffsetOf`, `damageLevelOf` in `appear.cpp`).

## The port's changes

- FIX (A): no map, or a vertex off it: no cells read or written (the original read and wrote past the map's cells).
  No appearance (its init failed): update, render, openGate (no state change) and destroyGate skip it; no sound
  system or camera: that step skipped. Each is where the original called or wrote through 0.
- FIX (A): a collidee that isn't a gate given to the gate type's `handleCollision` isn't written (the original wrote a
  gate's +0xe0 and +0xfc into it).
- The scripts' and object lists' fields (`buildingField`): a Gate's by its offset in the original's object.

## Tests

- `tests/differential/test_gates.py` (`diff_gates`, about 1.5 minutes): every gate packet (12) made twice, then 3000
  rounds against the original x86 on test_terrobjs.py's world: every function with the fields, the type's fields,
  the map tile and `forceGatesClosed` drawn at random; units (lights standing in as mechs, vehicles and elementals,
  never jumping: the port asks only a mover) running into the gates; render passes. After each step: every gate's bytes in the original's
  layout, its appearance's, the fires', the map's cells, the draw list, what was listed; the heaps every 200 rounds.
- `tests/test_gates_bounds.cpp` (`gates_off_the_map`, `gates_no_appearance`, `gates_no_sound`,
  `gates_collidee_not_a_gate`, `gates_unit_jumping`): the FIX (A) cases, under the address sanitizer too, and a
  jumping mover (a `Mover` whose `isJumping` override answers 1) opening the gate without being its offender: the
  virtual call checked (breaks: jumping read as 0, and `Mover::isJumping` called by name, both fail).
