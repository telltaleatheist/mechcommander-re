# Trains

The trains some maps run: cars on a track, moving together, which can be shot, mined, derailed and sunk. The
original's `Train.cpp` (`L:\mcx\Object\`), ported in MC1-81 to `src/Object/train.cpp`. A car is an object, made as
any is by `createObject` from its type's packet in `object2.pak` (`docs/objects.md`, kind 0x14); the mission makes
the train manager, its trains and puts the cars on them. The network messages a train sends (a hit, a mine set off)
are hooks (`trainHooks`) until the multiplayer story.

## The objects

| Class | Size | Heap | What |
|---|--:|---|---|
| `TrainCar` | 0xd4 | `objectCache` | a car: class 0x1d, vtable `0x0077fc44`; its name (+0x84, a `systemHeap` copy), a `GVAppearance` (+0x88), its frame (+0x8c), speed, derailed, removed, on the map, first update, damage taken, last hit's angle, sound (+0xcc), train (+0xd0) |
| `TrainCarType` | 0x50 | the types' heap | the `[Train]` block: Name (a text id), Explosion Chance, Explosion Damage, Velocity Multiplier, Acceleration, Deceleration, TopSpeed, Damage (a car's health), TonnageClass |
| `Train` | 0x2c | `systemHeap` | its cars head first (a list of 0xc-byte places), speed, acceleration, deceleration, top speed, target speed, the track's direction (+0x1c: 45, -45, 135 or -135), the head car's position |
| `TrainManager` | 0x104 | `systemHeap` | up to 64 trains and their count (+0x100); `trainManager` (0x007e4958) |

`TrainCarType::createInstance` makes the car, then `init(type)`: the type's name copied, its health and tonnage, a
ground vehicle's appearance (`GVAppearance`), a contact. The last hit's angle (+0xc8) is left as the block held it.
Explosion Chance and Velocity Multiplier are read and never used. The sample a seen car plays (+0x48 of the type) is
set by the type's constructor to -1 and nothing changes it, so cars are silent.

Each car's part id is 0x7d000 + 100 for each train before its own + its place (`setPartId`).

## Moving

`TrainManager::UpdateTrains` updates each train in its slots. A train speeds toward its target speed by its cars'
best acceleration, slowing by their best deceleration when the target is the other way, never past the slowest car's
top speed; a train with a derailed car brakes to a stop. Then every car on the rails moves the same distance along
the head car's facing turned 45 degrees (its frame's j), times `worldUnitsPerMeter` and the frame's length. As each
moves it unlocks the three movement cells across its track and locks them again where it lands (word1 bits 15 + k of
the map's cells, `docs/pathfinding.md`): down the rows for a track at -45 or 135 degrees, else along the columns.

`AddCar` puts a car at the tail, 84 world units (`carOffset`) beyond the last along the larger of x and y of the head
car's turned facing, and recounts the train: the head car's position, the cars' best acceleration and deceleration
and least top speed, the target held within it. The tail's position answers the count, or `0xdefc0005` for an object that isn't a train car.

`RemoveCar(car, 1)` takes the car's place off; the last car gone, the train is taken out of the manager and let go.
`RemoveCar(car, 0)` splits the train at the car: the car alone on a new train, the cars after it on another with this
train's speed and target. This train keeps the cars before it, and is let go when the car was its head. Freeing a train lets go its cars' places, not the cars nor the count.

## Hits, mines and derailing

- A hit takes its damage off the car's health. At 0 the car is destroyed, derails at a random angle and splits off
  alone; its type's explosion (Explosion Damage, as both damage and radius) goes off.
- Each update a car with half its health taken in hits is destroyed and derails. Past 10 points taken it is also
  destroyed when a roll of 100 comes up over the share of its health taken: the less it has taken, the likelier.
  A car of 40 points hit for 10 is wrecked three updates in four.
- A car on a mined overlay (0x38 or 0x3a) blows up (the mines' explosion), is removed and splits off.
- A car on the other side's mines (its side's Inner Sphere or Clan layout in its movement cell) sets them off: the
  mines' explosion with its splash, a hit of `MineDamage`, the tile's mine field marked gone off.
- Derailing unlocks the car's track cells, derails a neighbor too (the one ahead when moving forward, behind when
  backing, either when the train is fast: its speed times 5 past a roll of 100), splits the train at the car and turns
  it off the track (up to 50 degrees). In water (0x2b) it sinks: the train is taken out of the manager and its places
  let go, and the car is removed. On a bridge (0x3e) it hits the bridge with a tenth of its train's tonnage.
- A car on the rails running into a mech, vehicle or elemental: its train stops if the unit is 20 tons or more; the
  unit takes a fifth of the train's tonnage and the car the unit's half. Into a building or turret: the train stops,
  the same hits. A derailed car only takes the unit's half.
- `handleStaticCollision` checks the objects of the car's terrain block (its `TBlk` list) on its vertex: turrets,
  buildings, gates (classes 0x10, 0x15, 0x16, 0x1b) by their own vertex; a bridge (0x18) by the car's own, so always.

## Drawing

A car shown and not destroyed draws its appearance; a car seen as destroyed (its contact type 2 for the home team)
draws a fire from the mission's sensor shapes by its tonnage (over 50 tons the first, over 35 the third, else the
fifth), its frame stepping each render and starting over with a fire sample. With `drawExtents` on, the car's extent
is drawn as a circle (half size at the far zoom). Before its first update only the circle is drawn. A car is revealed when the home side sees any of its vertex's four corners.

`relativePosition` (where a unit stands by the car) and `relFacingTo` measure from the car's own facing turned 45
degrees, not the map's. `relativePosition` answers -999999 on each axis off the map.

## Quirks kept

- The random wreck in `update` runs backwards (above): kept; a candidate fix is in `docs/fixes.md`.
- A seen car's sound is started on one render and stopped on the next, for as long as it is seen. No type has a
  sample, so nothing plays.
- `RemoveTrain` takes the count down whether or not it found the train. With 64 trains the slot it clears is the
  count itself, which goes to 0 and then to -1; the next train made goes in no slot. A new train with 64 already in the slots is null. Destroying the manager lets go each slot's train's places, then its block, with no destructor.
- A car that sinks lets go of its train's places, but the train stays: its other cars still name it and can't find
  themselves on it (an Assert if they derail). The train's block is never let go.
- `RemoveCar(car, 0)` answers the count of a train it may just have let go.
- When a hit destroys a car, `derail` splits it off alone and then `RemoveCar` splits it off again, onto a new train.
- A deleted car lets go of its name but not its appearance.
- A train made by a split leaves its direction (+0x1c) as the heap block held it. Here it is 0 (the port's objects
  aren't in the block): only the cells it locks differ. A candidate fix is in `docs/fixes.md`.
- A step past a tile's last cell does not carry the row or column put over into the next tile, so cell 3 marks a bit of the next row's cells (from row 3, bit 24 and on).

## Bounds (FIX (A))

Where the original reads or writes through address 0, past its memory or through a train it freed, the port stops
(`docs/fixes.md`):

- A car's track cells past the map's last row or column aren't marked (the original's were past its cells); a car
  off the map has no mines; a map position off the map has no water or bridge.
- The manager full (64) when a car splits off: the car stays on its train, and the cars after it stay too; the
  original put them on a train at address 0.
- `RemoveTrain` at a count of 64 doesn't move the count into slot 63 as a train (which `destroy` then let go); at a
  count of 0 or below it clears no word before the manager; `CreateTrain` at -1 puts the train in no slot.
- With no manager, a train's last car removed and a car sunk take nothing out of it.
- The car behind derailing first can split the train ahead of this car and let it go (this car its second); this
  car's derail then doesn't take itself off the freed train (`trainIsLive`).
- A derail with no map position makes its explosion and nothing more; a bridge tile with no terrain, object list or
  bridge object there hits nothing.
- A world with no mission (only in tests): no map, train, appearance, home team, sensor shapes, sound system,
  camera, draw list, object list or `TBlk` list is read through.
- A full heap: `AddCar` makes no place (after its Assert), a car's name isn't copied.

One FIX (bug) behind the switch: an object with no type on a car's `TBlk` list hung the original (its loop never
moved on); the rebuild steps past it.

## Tests

- `diff_trains` (`tests/differential/test_trains.py`): the original's trains in Unicorn beside the port's, on
  `diff_shots`'s world. Every car packet made twice, put on trains, then 3,000 random rounds: the cars' functions
  with random fields (update, render, hits, derails, mines, collisions, relative positions and facings), the trains'
  and the manager's (add, remove, split, update, remove trains), render passes (the draw lists compared, the extents'
  circles and the fires' shapes with them), mined, flooded and overlaid cells; the cars' bytes, the manager's slots,
  every train's fields and cars in order, the map's cells, the hooks' log and the random seed after each; the heaps
  every 200 rounds and at each mission's end (about every 40 trains).
- `trains_*` (`tests/test_trains_bounds.cpp`, plain and under the address sanitizer): each bound above.
