# Walls, bridges and forests

The parts of the terrain that can be destroyed without a picture of their own: bridges, forests and three strengths
of wall. Each is drawn by the terrain's overlay tile at its vertex; destroying it changes that tile, and the movement
cells of its map tile open (a wall or forest) or close (a bridge). The original's `bridge.cpp` (`L:\mcx\Object\`),
ported in MC1-79 to `src/Object/bridge.cpp`. They are made by the object block manager from the map's `<map>.bdg`
records (`docs/objects.md`, "The object blocks").

A falling bridge closes its tile's long-range area for path finding by calling `GlobalMap::closeArea` (`0x006c08c0`,
`docs/pathfinding.md`) on `GlobalMoveMap` directly (MC1-101; a hook stood in for it before).

## The objects

| Class | Size | Heap | What |
|---|--:|---|---|
| `MiscTerrainObject` | 0x58 | `objectCache` | class 0x18, vtable `0x0077cdc8`: first update to run (+0x38), vertex and block (+0x3c, +0x40), its overlay changed (+0x44), damage (+0x48), kind (+0x4c), its fire (+0x50), destroyed (+0x54) |
| `MiscTerrainObjectType` | 0x60 | the types' heap | type packet kind 0xf, the `[BridgeData]` block: WallDmgLevel, MediumWallDmgLevel (half the wall's when not given), LightWallDmgLevel (half its own unset 0 when not given), BridgeDmgLevel, ForestDmgLevel, WallFireFX, BridgeFireFX, ForestFireFX, BlownEffectId, NormalEffectId, DamageEffectId, ForestEdges (a shape file, an "x" added to its name when the terrain's tiles aren't the default ones, read whole into `objectTypeCache`) |

The kind (+0x4c) is 5 a bridge, 6 a forest, 7 a wall, 8 a medium wall, 9 a light wall; each has its type's DmgLevel
(bridge, forest, wall, medium, light). Any other kind has no level and is never destroyed. `createInstance` leaves
+0x44 and +0x48 as `objectCache`'s block held them; `init` sets the damage to 0.

## Where it stands

Its first `update` places it as the camera places a point on the ground: from its vertex's corner, 60 meters along
the view (the original's x87 arithmetic kept, step by step), at the terrain's height there. Then it reads its map
tile's nine movement cells (word1's bit 14 + 2k crossed, bit 15 + 2k seen across, k from 0 to 8):

- A bridge with a cell that can't be crossed starts destroyed (status 2, its damage BridgeDmgLevel).
- A forest or wall of any strength with all nine crossable starts destroyed, its damage the forest's ForestDmgLevel
  or, for every wall, the full wall's WallDmgLevel.

Later updates do nothing. `isRevealed` is any of its vertex's four corners seen by the home side (the Clans' bits
when the home side is the Clans).

## Damage

`handleWeaponHit` adds a shot's damage while it stands (`destroyed` 0). Reaching its kind's level (not under it; a
NaN total reaches it): its type's explosion, status 2, and a light wall plays sample 0x48. A forest hit with no fire
gets one, whatever the damage: an object of ForestFireFX placed at it, a potential contact of 3, its owner the
forest, tonnage 40, updated; then any forest hit gives its fire 1 second more to burn. Then `setDamage` with the
total.

`setDamage` keeps the new damage unless it is equal or either is NaN. At its kind's level or above (a NaN damage
counts), the first time (+0x44 not set):

- Its overlay tile changes: a bridge's to 0xf, a forest's to 4 (an edge tile, 0xd0a to 0xd0d) or 8, a wall's to
  0x13 (its old overlay is read and not used); the terrain is redrawn (`Terrain::forceRedraw`). It is destroyed (+0x44, +0x54, status 2).
- Its map tile's overlay byte (word1's low 7 bits) changes: a bridge's fallen one (0x25 to 0x26, 0x27 to 0x28, 0x37
  to 0x38, 0x39 to 0x3a, others kept), a forest's 0x3f, a wall's 0x3d.
- Its tile's cells: a bridge's closed (none crossable, all seen across) and its long-range area closed; a forest's
  opened (crossable unless the tile's terrain is 0x29 or 0x2a, seen across); a wall's opened unless it has a fire
  (only a forest makes one, so a wall's always opens).

A bridge's area is the long-range map's for its tile (`GlobalMap::calcArea`, Move.h's inline: the small map's byte,
0xff none, or the big map's short, negative none). A tile of no area stops the game: Fatal "Bad Global Area to
close".

While destroyed with no fire, each `render` sets its tile's cells again the same way (a bridge's closed, a forest's
and wall's opened).

### Fire and collisions

- A fire reaching a class 0x18 object (`FireType::handleCollision`, `docs/fire.md`) lights it one time in ten:
  `lightOnFire(15)`, a hit of 1 (sent on by a network game's server, nothing on a client), then its fire, if it has
  one, 15 seconds more to burn.
- A fire whose owner is a forest, burnt out, hits the forest for its ForestDmgLevel (`docs/fire.md`), then the
  forest lets the fire go (`killFireObject`).
- A mech or vehicle (class 2 or 3) running into a light wall hits it for 250, as a shot from the mech
  (`MiscTerrainObjectType::handleCollision`; not on a network game's client, sent on by its server). Other kinds
  aren't hit.
- `clearLineOfFire` saves its tile's nine see-across bits in `cellArray` (`0x007dd024`, bridge.cpp's own) and sets
  them; `restoreLineOfFire` puts them back.

## Drawing

When its vertex is on screen and revealed:

- Its damage bar, while selected (or -1) and its status byte isn't 2: colors 0x101, 0x102 (under half left) or
  0x103 (a fifth or less), its length the share of its kind's level left (at least a pixel while any is left; a kind
  with no level draws none), 38 pixels wide and 4 high, 6 above its vertex (halved zoomed out), in a group at depth
  -50000 (`drawBars`).
- A forest's edge: its overlay tile picks an edge (0xd0a to 0xd0d edges 0 to 3, 0xd66 to 0xd6d edges 4 to 11; any
  other tile none), drawn as ForestEdges' frame twice the edge (one more zoomed out, and then 79 and 29 pixels on
  with the default tiles), hazed by its seen corners, named "terobj". `ForestEdges`' shape file is read with `x` added to its name when the terrain's tiles aren't the default ones.

`getScreenPos` is its vertex on the screen, where the floating help (`aFloatHelp::display`) puts a wall's tip.

## The port's changes

- FIX (A): no map, or a tile off it: no cells read or written; no long-range map (only in tests): no area; a tile
  off the long-range map: none. No terrain (sides of 0): not placed. No land, camera, palette, draw list or sound
  system: that step skipped. Each is where the original read, wrote or called past our data or through 0
  (`tests/test_bridges_bounds.cpp`).
- FIX (A): ForestFireFX naming a type that isn't a fire: the object made gets no owner and no time to burn (the
  original wrote a fire's fields into it). A class 0x18 collidee that isn't a wall is no light wall.
- FIX (A): ForestEdges (and the trees' and tree buildings' shadows, `readTypeShape`) registered as shape tables: the
  port's VFX reads only registered tables, so before MC1-79 the forest edges and the shadows drew nothing.

## Tests

`tests/differential/test_bridges.py` runs the walls against the original x86 on test_terrobjs.py's world: every
function with the fields drawn at random, fires reaching and burning them, render passes (the draw list compared),
a bridge falling on a tile of no area (Fatal on both sides). After each step: the walls' bytes in the original's
layout, the fires', the map's cells, each wall's overlay tile, `cellArray`, `forceRedraw` and the long-range map's
areas, doors and cost table. The long-range map is made up in `systemHeap` on both sides, its area map bytes (255
areas) for the first half of the rounds and shorts (400) for the second; a fallen bridge's area is closed by the real
`closeArea` on each, and the run fails unless an area past 255 was closed (the shorts read whole).
