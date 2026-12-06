# Teams, contacts and sensors

What each side of a battle knows about the others: which units it sees, which only its sensors find, and how jamming
and ECM weaken those sensors. Also the commanders, who hold a side's groups and artillery strikes. The original's
`Team.cpp`, `Contact.cpp` and `comndr.cpp` (`L:\mcx\Object\`), ported in MC1-84 to `src/Object/team.cpp`,
`contact.cpp` and `comndr.cpp`. `group.cpp` (`MoverGroup`) has only its memory so far: its calls are hooks.

The movers, their pilots and the scenario aren't ported yet. Where the original reads their fields or calls their own
functions, the port calls a hook (`teamHooks`, `contactHooks`, `groupHooks`, `commanderHooks`). Unset, each hook
answers as a world with no movers would (a group holds no one and answers 0; a mover's sensor fields, 0xff, are none). Since MC1-85 the rest of the game uses the real ones: artillery's sensors
and strikes, ABL's strike built-ins and `setsensorrange`, the shell's Ctrl+Alt+D and K, and every read of a team's id
or alignment. ABL's team and sensor built-ins call the real ones (MC1-89: `docs/abl.md`, "The teams and sensors"),
tested against the original with real teams and stand-in movers (`tests/differential/test_abl_game.py`).

## The objects

| Class | Size | Heap | What |
|---|--:|---|---|
| `Team` | 0x818 | `Scenario::init` (plain `new`) | a side: its id (0 the Inner Sphere's, 1 the Clans', 2 the allies'), alignment (1 or -1), roster (its movers' part ids, `systemHeap`), the sight list and the sensor list (500 contacts each, by index), the enemy count, its sensors' table (`systemHeap`), and the ECM and jammer lists |
| `_PotentialContact` | 0x60 | `objectCache` (the manager's array) | an object any side might see: its index, its owner (the object's block, at the unaligned +2), the side's list it is on, its level, then per team its contact type (0 none, 1 seen, 2 on sensors), how many of the team's sensors see it, a tag and its place in the team's list; its place in each of the 65 sensors' lists; previous and next (the record is packed, and its owner, previous and next are 32-bit addresses, the owner's block in `objectCache` and the records' own, so the heap matches the original's byte for byte) |
| `PotentialContactManager` | 0x1c | `objectCache` | the array (`MaxPotentialContacts` in the mission's FIT file), its free list (each record linked by its index, owner, previous and next, the rest left as the heap had it) and count, and three lists of live contacts by side, newest first, the port's object beside its block; `potentialContactManager` (0x007dd0b0); `recordAt` answers null outside the array |
| `SensorSystem` | 0x1ec | `objectCache` | a sensor: its id (its slot in the manager), owner, team and team slot, place in the team's table, range, three ranges by the pilot's skill, the range it eases from and the turn it gets there, each team's jamming of it and its multiplier, scan times, and up to 200 contacts it sees |
| `SensorSystemManager` | 0xc | `objectCache` | 65 sensors (`MAX_SENSORS`, a contact's `sensorIndex`), made at the start, linked into the free list with each one's id its slot (the ids don't count on across missions, as `numSensors` does), handed out and taken back, the port's object beside its block; `sensorSystemManager` (0x007dd0b4) |
| `_SystemTracker` | 0x14 | `systemHeap` | one jammer or ECM a team has: the unit carrying it, its component, its figure, previous and next |
| `Commander` | 0x9c | `systemHeap` | a commander: id, team, 32 groups, and the artillery strikes left (small, large, sensor) and camera drones; `CommanderTable` (6, 0x007dd090), `HomeCommander` (0x007dd0a8) |
| `MoverGroup` | 0x44 | `systemHeap` | a group: id, up to 12 movers, its point (the one the others follow), whether it disbands with no point |

A contact's owner and its list links are 32-bit addresses in the heap, so the heap matches the original's byte for
byte. The port keeps the pointer to each owner in a table beside the array (`owners`). The other objects keep their
own fields as the original lays them out, beside their heap blocks (`docs/heaps.md`).

## Contacts

Every unit and building that can be seen asks the manager for a contact (`setPotentialContact`, with a side and a
level). Level 2 means never seen. Level 3 means it is never in sight, only on sensors.

Each frame the manager updates every contact for the two teams that aren't its owner's: a Clan unit for the Inner
Sphere and the allies, an Inner Sphere unit for the Clans and the allies, any other for the Inner Sphere and the
Clans. A team sees a contact when its tile, or one of the three tiles below and to its right, is in the team's sight
(the Inner Sphere's and the allies' visible bits, or the Clans'). Out of sight, it is on the team's sensors when any of
the team's sensors counts it. A contact that goes from seen to sensors is tagged. Each change moves the contact
between the team's sight and sensor lists; a removed entry is replaced by the list's last.

`getContacts` lists a team's contacts by part id: the sight list, or the sensor list with flag 0x10. Flag 1 keeps
only enemies, flag 8 leaves out units fighting hand to hand. It can sort them by combat value (sort 1) or by distance
from the unit asking (sort 2, nearest first). `isContact` asks the same of one object.

## Sensors

A unit's sensor is handed out by the manager when the unit is made. `setRange` gives it three ranges: the full range,
and two shorter ones by its pilot's sensor skill (skill up to 45: 80% and 50%; 59: 85% and 55%; 69: 90% and 60%; 80:
95% and 65%). The unit's range band (its vtable +0x1d4) picks one. When the band changes, the sensor eases to the new
range over six turns.

Sensors scan every 4 seconds, the first ones staggered (the nth made at 0.25 + 0.1 n seconds). A scan walks the
contact lists by side (a Clan unit's sensor sides 0 and 2, any other all three), skipping its own team's units: a
contact on sensors is added to the sensor's list (and counted for its team), one no longer on sensors is removed. New
contacts make the pilot radio in (message 0x14); an Inner Sphere unit's sensor doesn't count those on side 0 for
that. Between scans, each frame the team updates up
to three sensors' lists in turn (its roster's size if smaller), dropping contacts that are disabled or out of range.

A target is on a sensor when the sensor is working (the unit awake, there and not destroyed, its sensor component
fitted and not broken) and the target is within the skill range (`getSkilledRange`'s answer as the x87 left it, not rounded to a float, which `onSensors` compares) times the sensor's multiplier. A destroyed target is
seen only when the unit carries a working ECM whose range figure is at least 1. Then the status check is skipped. Within that ECM's range (times the sensor range) the target is seen even shut down.

The multiplier is the jamming the enemy sides put on it. A jammer or ECM is put in its list before the first one no stronger than it, else at the end. Each side's figure is the smaller of its jamming (its first
jammer's figure, else 1) and its ECM (the first working ECM of type 0x26 or 0x2a within its range of the sensor's
unit, else 1). An Inner Sphere or allied sensor takes the Clans' figure. A Clan sensor takes the smaller of the Inner
Sphere's and the allies'.

## Teams

- `buildRoster` lists the scenario's parts that are movers on the team. `contactsPerFrame` is the roster's size, at
  most 3.
- `statusCount` counts the roster by state: by status (0 to 5), pilot ejected (6), asleep (7), gone (8).
- `isTargeting` asks whether any of the team's pilots last targeted a unit. `disableTargets` shuts down each pilot's
  last target (reason 0x42). `destroyTargets` hits it 100 times. The home team's are two cheat keys (`handleEvent`,
  with `cheatsOn`).
- `calcEscapeVector` points a unit away from the team's movers within a range: the sum of the vectors from each to the
  unit, scaled, then made unit length.

## Commanders

A commander makes its 32 groups at init. Only the first four groups have the interface's group buttons. `setGroup` disbands a group, takes each mover from its old group and adds it,
then sets the point. When the home commander's strikes change, the tactical map is told to redraw.

## Quirks kept

- `addLOSContact` checks the sensor list's count, not the sight list's. A team with fewer than 500 sensor contacts
  takes sight contacts past its 500. The 501st is written over the sight list's count, which becomes that contact's
  index plus one, and the list carries on from there (within the team's bytes; past them, FIX (A) below).
- `calcEscapeVector` finds its farthest and nearest movers by comparing each distance with the index found so far,
  not with that mover's distance. Distances are nearly always larger than the indices, so the "farthest" it scales
  by is the last mover in range, and the nearest stays the first (unused).
- A team's jamming figure is its first jammer's range (the component's +0x54, not its effect). Any range over 1
  leaves sensors unchanged, so in practice only ECM weakens sensors.
- `SensorSystemManager::destroy` clears each slot before testing it, so it destroys and lets go of no sensor. Their
  blocks stay in `objectCache`, `SensorSystem::numSensors` keeps counting across missions, and the sensors' sort list
  (made with the first sensor, never used) stays.
- `removeSensor` with a sensor not in the table (its place -1, as after `setTeam(0)` twice) still moves the team's last
  sensor into that place, so the last sensor's place becomes -1 and it drops out of the team's updates.
- `PotentialContactManager::destroy` leaves the lists' heads as they were.
- Each tracker is let go with its objects not cleared, as the original's.

## Bounds (FIX (A))

Where the original reads or writes through address 0 or past its memory, the port stops (`docs/fixes.md`):

- `removeSensor` with a place outside the table: the original wrote before it (at -1, the heap block's header) or past
  it. With no last sensor (a count out of step), it wrote at address 0x10.
- `addSensor` to a full team: the original's Fatal, then a write past the table. A team made with no heap has no
  table and takes no sensor.
- `statusCount` with a roster id no unit has: the original's Assert, then a call through 0. A status past 5: the
  Fatal, then a count past the table.
- The sight and sensor lists past their bytes: the original wrote on into the team's other fields and past the team.
  A team id outside 0 to 2 touches no contact's per-team bytes.
- A sensor's id past 65 or team slot outside 0 to 2, a place past its 200, or no manager: no contact is changed;
  `clearSensorContacts` stops when a remove changes nothing (the original looped for ever).
- A range band past 2 reads the full range (the original read the sensor's other fields as a range). An ECM
  component past the table counts as none.
- `getContacts` past 200 contacts: the original's sort values ran on past their array, and its sorted list was read
  past its 200. Here those past 200 keep their place. `calcEscapeVector` past 100 movers: only the first 100.
- No heap or no room: no manager, sensor, tracker, commander or group is made, and the Fatals are reported. The
  original wrote through address 0 or handed out address 0.
- A contact side outside 0 to 2 heads no list. A team past 2 counts nothing. A free record's owner (0) is no object.
- A commander's group past the 32, a group not made, or a group's count past its 12: nothing is called through 0 or
  read past the group.
- A world with no mission (tests): no map, home team or component table is read through.

## Tests

- `diff_teams` (`tests/differential/test_teams.py`): the original's teams, contacts, sensors and commanders in
  Unicorn beside the port's, on Achilles's map. Each of 1,000 worlds has three teams, 6 to 28 units with random
  fields, pilots, rosters, ECM and jammers, and the real managers. Then 60 random steps: contacts made, moved and let
  go, statuses updated, every team and sensor function, the world changed. After each, the teams', sensors' and
  contacts' bytes, the hooks' log and the statics are compared; the heaps every few steps. Then the commanders.
- `diff_gameobj`, `diff_artlry` and `diff_trains` now run on the real contact manager
  (`tests/differential/contacts.py`).
- `tests/differential/sides.py` makes and compares the real teams, sensor manager, sensors and commanders on both
  sides; `diff_teams` and `diff_artlry` share it. `diff_artlry` compares the teams, the six commanders (their strikes
  taken) and every live strike's sensor after each call; `diff_abl_game` the strikes on real commanders and each
  sensor's ranges after `setsensorrange`; `diff_input` the cheat keys on the real `disableHomeTeamTargets` and
  `killHomeTeamTargets`.
- `teams_artillery_commanders_and_sensors_with_none` and `abl_strikes_and_sensor_range_with_none` (plain and under
  the address sanitizer): MC1-85's bounds.
- `teams_*` (`tests/test_teams_bounds.cpp`, plain and under the address sanitizer): each bound above.
