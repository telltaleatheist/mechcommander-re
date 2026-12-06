# Mechs

`BattleMech` (`src/Object/mech.h`) is the mechs' own class, class 2: 0x958 bytes, vtable `0x0077ecb0`. MC1-108 ported
what the pilots' orders reach; MC1-126 ported how a mech is made, set up from its profile and saved; MC1-127
how it moves.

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


## Movement (MC1-127)

Each frame `updateMovement` (`0x0067a190`, slot +0x234) runs a mech's legs and torso from its pilot's move orders and
writes the result into its orders (`MechControlData`: +0x08 the torso's steering, +0x09 the throttle, +0x0a the
legs' steering) and its MechActor's gesture. In order:

- **Asks first.** A disable (+0x184) or a pilot's +0x1a8 ask powers the mech down (gesture 7 or 8: at random, unless
  +0x8c8 forces 7 or +0x8cc forces 8); a shutdown (+0x17c) asks gesture 0 and plays sample 0x3c, a startup (+0x180)
  gesture 1 and sample 0x3d. Each is cleared once the actor takes the gesture or is already in it
  (`0xeade0001`, which also sets status 5 for a shutdown and 0 for a startup). The throttle goes to 100.
- Status 1, 4 or 5, captured, or +0x170 above -1: nothing more.
- **`updateJump`** (`0x00678c60`, MC1-128; until then `battleMechHooks.updateJump`, else 0), then **`pivotTo`**
  (`0x00678e70`): the move modes that turn on the spot. Mode 3 turns toward the path's point until it is within 15
  degrees; aimed at a target (and not running), it keeps turning the way it chose first (+0x7bc: 0 left, 1 right),
  the long way round if need be. Mode 4 turns its back to the point (within 165 degrees of facing it), then walks
  backward (mode 2) or goes on (goal 1). Mode 5 turns toward its target until it is inside `FireArc[0]`. A turn is
  at most the type's `maxMechPivotRate` times the frame's length; the legs' steering is the share of that times 64.
  The mode's goal becomes the mode when it is 3, 4 or 5, and a paused path resumes when the pilot neither yields nor
  waits.
- **`updateMoveStateGoal`** (`0x006794f0`): with a target (or an attack point) the mech walks backward (goal 2) when
  the point it walks to and the target are more than `maxTorsoYaw` apart and the target lies within `maxTorsoYaw`
  of straight behind; forward again (goal 1) the other way round. Running, a client's run, a lost leg or no target:
  goal 1. Each change once (`+0x1dc0`).
- **`updateMovePath`** (`0x006796f0`): an escort in a group move that neither runs nor hustles waits for its group's
  point while it is nearer its goal (a running sprite sets a five-second wait; otherwise the path pauses until the
  wait is up, the wait then 999999), and lets go of the wait when it is not. A step within `MoveMarginOfError` (its
  second value for the last step) is reached; the path's end clears the first path (a route of kind 2 not yet at its
  last step is not done). A step whose direction is past 7 is a jump (gesture 6). Mode 1, goal 1 walks: limping
  (gesture 5) on one leg, running (3) or walking (2), turning when the point is more than 5 degrees off, at most
  `maxMechYawRate` a frame; a walk not cut short eases its throttle toward the pilot's sprite percent (`+0xda1`) by
  10 a frame (`docs/discoveries.md`). Mode 2, goal 2 walks backward (gesture 4); cut short, the throttle drops 10 from
  the ordered one. Any other mode and goal pauses the path and asks for the pivot that fits (new mode 1, 3 or 4).
- **`setNextMovePath`** (`0x00679e10`): when a path is done, a pilot with +0xd74 on a move order just clears it;
  otherwise its move orders are cleared and the mech stands (gesture 1).
- **`setControlSettings`** (`0x00679f90`): a finished jump resumes the path; a jump (gesture 6, a network client's
  jump cell more than 8 away, or a jump order) sets the actor's jump to `jumpGoal` (+0x8b8). The gesture is asked of
  the actor; taken, a jump sets `jumping` (+0x8b4) and anything but a walk sets the throttle to 100; refused while the
  actor walks (state 2), the throttle is kept between 0x23 and 100.
- **`updateTorso`** (`0x00679e60`) turns the torso toward its target (or attack point) less the legs' turn, wrapped to
  ±180 and left alone within 2 degrees, at most `maxTorsoYawRate` a frame.

The speeds: **`getSpeedState`** (`0x006794d0`) and **`getBodyState`** (`0x0067e360`, slot +0x270, ported here for the
throttle) read the actor's gesture through `mechSpeedStateArray` (`0x0078d760`) and `MechStateByGesture`
(`0x00790bc0`); **`calcMaxSpeed`** (`0x00682770`) is the run's, walk's or limp's start velocity by the legs' status;
**`calcSlowSpeed`** and **`calcModerateSpeed`** a quarter and 0.4 of the top speed (0.2 and 0.3 limping);
**`calcSpriteSpeed`** (`0x00682820`) picks the sprite (stand, walk, run) and its percent for a speed.

MechActor::setGestureGoal reads the facing's torso turn from the real BattleMech (+0x8e0) now that there is one; the
other classes still go through `ObjectStandIn`.

Checked against the original in `tests/differential/test_mechmove.py` (`diff_mechmove`, about 75 s) on
`test_mechs.py`'s world: real mechs from OBJECT2.PAK with the disc's profiles and their MechActors, an AI control,
a place on the map's object map, a group and two paths each. 10000 rounds each draw one mech's state (heading,
status, the asks, legs, jumping, the jump goal, torso, turn side, hustle time, the network chunks, its orders, its
actor's gesture fields, its pilot's move mode, goal, waits, target, tactical order and paths, the group's point, the
frame's length, the clock, the margins, `FireArc`, a network game now and then, the seed) and call one of the
thirteen functions on both sides; the answer, the out words, the mech, its actor, its pilot, its orders, its paths,
the logs and the seed are compared. It fails unless each of 92 branches of the original is reached. The guards are
in `tests/test_mechmove_bounds.cpp`.
