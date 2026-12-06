# Scenario

`mission\Scenario` (the original's `L:\mcx\mission\Scenario.cpp`, the global `scenario` at `0x00809404`), the
mission's own object: its ABL module, its objectives and their timers, its areas, its pilots, the turn and the clock.
`src/mission/scenario.cpp` has the sixteen functions MC1-135 ported; `Scenario::init`, `destroy` and the rest of the
file are not ported yet, so a `Scenario` is filled in by whoever makes one (the tests; `gui/debugstart.cpp`'s map
viewer). `events.scenario` is a `Scenario*`.

## The fields

The port's object is not the original's layout (its pointers are 64 bits); each field names the original's offset in
`src/mission/scenario.h`. Read by the sixteen functions: the module (+0x1b4), its parameters (+0x1b8), the network
message handler (+0x1bc), the pilots' count and array (+0x214, +0x218: indexes 1 to the count, `0x738177`), the areas'
count and array (+0x230, +0x234), the objectives' count and array (+0x240, +0x248), the music tune (+0x25c, a byte),
the time limit (+0x290), the two time warnings' flags (+0x294, +0x298), the noise and its odds (+0x29c, +0x2a0) and
the two turn counts (+0x2a4, +0x2a8). `sensorShapes` (+0x260), `alwaysRevealed` (+0x288) and `godMode` (+0x289) are
the interface's.

An objective is 0x70 bytes (`lea edx,[8*eax]; sub edx,eax; shl edx,4`, `0x737ec2`): its name (setupBonus's text, 0x50
bytes), type +0x50, timer +0x54 (seconds, a float; 0 for none), status +0x58, position +0x5c to +0x64 and resource
points +0x68. A free slot has the status `0xffffd8f1` (`0x738046`).

## Objectives

`setObjectiveStatus`, `setObjectiveType`, `setObjectivePos` and their checks index the array by a signed compare with
the count (`0x737eb6`): a negative or past-the-end index gives `0xfaaf000c` from a setter (nothing from `setObjectivePos`)
and `0x270f` from a check (`0x737f1c`, `0x737f9c`).

**Timers.** An objective's timer is the application's timer `0x49f1 + index` (`0x737dd9`), owned by the application
object itself, event type `0x1405`, scenario-timed (the last argument, 1). `setObjectiveTimer` removes the one there and
adds a new one of the milliseconds truncated by `_ftol`. `startObjectiveTimers` starts every objective whose timer is
above zero (a NaN or negative one is not started), at its seconds times 1000 as a float (`0x737d90`); `run` calls it
while the turn is 1 or less (`0x73696e`). `checkObjectiveTimer` answers the seconds left as a float: the timer's last
plus its interval (`0x737e53`), less the scenario time times 1000, truncated by `_ftol`, read back as an unsigned 32-bit
number (the high word stored 0, `0x737e7f`) and times 0.001 (`0x737e89`): a timer already past due answers a huge
number. The timer's `last` is the scenario time truncated to whole seconds, not milliseconds (`aTimerManager::AddTimer`
with the scenario-timed flag), so the answer for a timer just set is its interval less 999 times the scenario time in
seconds; kept.

**Bonus.** `setupBonus` takes the first free slot (reading up to element 9: an array of 10 is needed, `0x738056`),
asserts it is below 9, and fills it: status 1, type 3, resource points the tonnage left under the maximum
(`maxDeployTonnage - curDeployTonnage`) divided by `tonnageDivisor` (5) times `resourcesPerTonDivided` (200), and the
name from string `0x376` ("Drop Weight %d Tons Under Maximum") with the tonnage. `getResourcePoints` adds the resource
points of the first nine objectives whose status is 1, or of all nine once the mission is over (`mission->over`, +0x44,
`0x738017`), and answers 0 for a result of 3 or less (`0x737ffb`).

## The turn

`update` (`0x0072fa10`), each frame: a frame length of zero or less (or NaN) becomes 0.05 and one above
`minFrameLength` (0.25) is cut to it; the scenario time grows by the frame length; the time since `MissionStartTime`
(a `timeGetTime` stamp, set when the music starts) makes `runningTime`, which is `actualTime` in a network game,
the scenario time otherwise. With a time limit above 0, Betty's sample 8 plays and flag +0x294 is set once less
than 120 seconds are left, sample 7 and +0x298 under 30 (`0x72fb1c`, `0x72fb5a`). The turn advances and `nextStep`
and `prevStep` clear; before turn `turnsA + turnsB` the noise is on, its odds ten times the turns left; at it, the
noise is off and, on the first frame (`startMusic`), the static noise stops, the mission's music tune plays, the cursor
shows and `MissionStartTime` is stamped.

`run` (`0x007368b0`) does the update, then the cameras, the terrain (vtable +0x18), the craters, the move paths, the
trains (if any), the objects, the three teams' sensors (vtable +0x20; the allied team if there is one), the potential
contacts and, while `collisionSwitch` is set, the collisions. A network game also runs the module's script with
`CurMultiplayCode` and `CurMultiplayParam` at 0; the server takes the script's answer as the result and sends it
when it is not 0, a client takes the server's. A paused game updates the cameras only. `render` draws the cameras
into the window after turn 1. `handleMultiplayMessage` runs the module's message function with the code and the
parameter in `CurMultiplayCode` and `CurMultiplayParam`. `checkAnyoneInCombat` sets `inCombat` when a pilot with a 0 status
(+0x34) has a target that is not on its side and not side 0 and is not disabled (vtable +0xb8).

`objectInArea` is never called; preserved. Its test reads `[ebp-0x10]` as the area's size (`0x737cd9`, `0x737d0c`),
a stack slot nothing sets.

## What isn't ported

`MultiPlayer` (`MPlayer`, `0x007a9e2c`): the network game's flags and calls are `scenarioHooks` (`mpHeld`, `mpResult`,
`processReceiveList`, `updateClients`, `sendEndScenario`), with `weaponChunkHooks.isServer` for the server test.
`timeGetTime` is `scenarioHooks.timeGetTime`. The ABL objective built-ins still call their own hooks
(`ablGameHooks`).

## Tests

`tests/differential/test_scenario.py` runs the original's and the port's objective, timer, bonus, area and update
functions on the same random worlds (`tests/probe_scenario.cpp`). `tests/test_scenario_bounds.cpp` runs what the
original does through null.
