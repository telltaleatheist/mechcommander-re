# Changes from the original

How this rebuild plays differently from the original MechCommander Gold, in plain words. The details are in
`docs/fixes.md`.

- One unit description in `desc.fit` is missing its opening quote; the original showed whatever its memory last held
  after it, the rebuild shows the rest of the line (`docs/fit.md`).
- A fatal error with a long message reported stray memory as its text; the rebuild reports the error code alone.
- Counting a memory pool's free room (the repair screen does) crashed the game when the pool was completely full;
  the rebuild counts none.
- A moving ground vehicle hung the game when an object in its part of the map had no type; the rebuild goes on to the
  next object.
- The path-finding queue hung on an entry at its lowest possible cost; the rebuild puts the entry first.
- On Windows NT and later, units in a side's colors that ran partly off the edge of the view were cut short at their
  first see-through gap; the rebuild draws them whole, as the original did on Windows 95 and 98.
- Played in a window, the opening movie's new colors came a frame early at each change; the rebuild shows every
  frame in its own colors, as the original did full screen (`docs/movies.md`).
- Every sound effect played from the middle: the game worked out which side each was on and then lost it. The
  rebuild plays each from its side (`docs/sound.md`).
- In Desperate Measures's campaign, a tune asked for while it was already playing started over with a fresh fade
  in; the rebuild keeps it playing.
- Had a palm or a tree been shown in one of its states at certain facings, the game would have kept naming a
  picture it had thrown away, and the end of the mission could then crash with "Heap check failed" (whether the game
  ever shows trees that way is still to be checked); the rebuild forgets the picture everywhere when it throws it
  away (`docs/appearance.md`).
- An artillery strike landing by a map object with no type would have hung the game (no map makes one, so it never
  did); the rebuild steps past it.
- A unit with no type would have stopped the game with "No More Collision Nodes" (or hung it); no mission makes
  one, and the rebuild steps past it. A mission whose collision grid was too big for the game's memory for it would
  have crashed on its first frame; the rebuild stops with a message instead of crashing (`docs/collision.md`).
- A list showing fewer lines than it has room for drew a line of stray memory above its first after End or Page
  Down; the rebuild draws nothing there (`docs/gui.md`).
- A help tip of 64 characters or more was cut short into the pointer to the object it follows, so it could follow
  another object or crash the game; the rebuild cuts the text short and nothing else.
- A chat message taller than the chat window would have crashed the game; the rebuild shows as much of it
  as fits.
- A modded PPC whose picture is over about 255 pixels square would have drawn past the memory set aside for it; the
  rebuild doesn't draw it (`docs/shots.md`).
- A train car on a map's last row or column, a car splitting off when a mission already ran 64 trains, a car
  derailing just after the car behind it split its train apart, and a few other train cases (a car with no place on
  the map, memory full) would have crashed the game; the rebuild carries on without the step that crashed
  (`docs/trains.md`).
- An object with no type by a train's track would have hung the game; the rebuild steps past it.
- A side that sees or senses more units than its lists hold, a unit sorting more than 200 contacts, a unit backing
  off from more than 100 of its side, a modded sensor or ECM that isn't in the component table, and a mission with
  more units than its contact or sensor tables hold would have written past the game's memory or crashed; the
  rebuild leaves out what doesn't fit (`docs/teams.md`).
- A tree or terrain object placed off the map, a fire in a mission that allows no fires at once (MaxFiresBurning 0),
  and a few other cases (an object whose picture failed to load) would have read or written past the game's memory
  and could crash it; the rebuild carries on without that step (`docs/fire.md`).
- A mission script that set or read the artillery strikes of a commander the mission doesn't have, or called in a
  strike for one, or set the sensor range of a strike that has no sensors, crashed the original; the rebuild leaves
  it be.
- The fixes that change play can be turned off to hear the game as it shipped: `bugfixes = 0` in `mcg.cfg` (the
  rebuild's settings file, in its write folder), or `--original` on the command line.
- A building whose data named a side the game doesn't have (a TeamID of 3 or more, or -5 or less) would have taken
  other game data as its side; the rebuild gives it none. A building with no sound, picture or sensor to give it
  (memory full, a picture that failed to load) carries on without it (`docs/buildings.md`).
- A damaged data archive whose packed file unpacked to more than its size wrote past the game's memory for it; the
  rebuild unpacks no further and the file reads as damaged, as it would have once unpacked.
- Trees' and tree buildings' shadows, and the edges drawn round a forest, are drawn again: the rebuild's drawing
  code didn't know about their pictures and drew nothing (`docs/bridges.md`).
- A forest whose fire effect named something that isn't a fire would have written over that object (the game's
  files never do); the rebuild leaves it alone.
- A gate with no picture (one that failed to load), or one standing off the edge of the map, would have crashed the
  game or written past the map; the rebuild leaves the picture or the map tile out and the gate carries on
  (`docs/gates.md`).
- A unit's pilot given more way points than its order holds (15), or a long route of more than 80 steps, wrote past
  the pilot's memory; the rebuild keeps the first 15 points and drops a route that long. A pilot with no side, or a
  pilot's list asked for a place it doesn't have, would have crashed the game; the rebuild carries on
  (`docs/pilots.md`).
- Looking for open ground toward a point whose height came out as "not a number" (or endless), the game could walk
  its search past the end of the map's memory until it crashed; the rebuild stops the search there. A pilot handed no unit would have
  crashed before its error report; the rebuild reports it (`docs/pilots.md`).
- A map view with no camera, or a zoom or click with no map view to act on, would have crashed (the game always has
  them); the rebuild skips the step (`docs/camera.md`).
- A unit with no pilot whose sensors spotted something would have crashed the game trying to have its pilot radio
  it in; the rebuild stays quiet. A pilot without a unit told of its unit's fate, an order given more than 15 way
  points, and an attack order sent over the network with no target would each have crashed the game or written over
  memory past the order; the rebuild steps past them (whether the game ever does any of these is still to be checked,
  `docs/pilots.md`).
- Ordering a pilot without a unit to jump, power up or down, attack, withdraw, eject or change its speed or fire
  range, asking for fire odds past the game's five, or closing a pilot's debug window that wasn't open would have
  crashed the game or read stray memory; the rebuild steps past them (none is known to happen in play,
  `docs/pilots.md`).
- An elemental hit with no pilot, asked its speed with no control or told to keep a control it never had, or one
  whose profile had no name, more than 31 anti-missile systems, more than 100 kinds of ammo or a sensor with none
  left, would have crashed the game or read stray memory; the rebuild steps past them (the game's own profiles do
  none of these, `docs/elementals.md`).
- A building destroyed when the game's memory for units was full would have crashed it while sending out its
  marines; the rebuild reports the error and sends out no more (`docs/buildings.md`).
- A mission script that asked about a side that was never made (its unit list, enemy count, status counts, who is
  targeting a unit, or a scan of what it can see), about a unit with no side, or about an object that isn't there
  would have crashed the game; no mission does, and the rebuild answers none (`docs/abl.md`).
- A mission script that asked for the alarm that woke a unit's pilot, the target of a unit with no pilot, or an alarm
  that isn't one of the pilot's would have crashed the game or read stray memory; no mission does, and the rebuild
  answers none (`docs/abl.md`).
- A ground vehicle hit at a place it has no plate for would have gone on through the memory past its armor, and a
  critical hit on one with no engine part would have written far past its parts (no mission makes either); the
  rebuild reports the first and leaves the vehicle as it was, and does nothing for the second (`docs/vehicles.md`).
- A hit on a building, bridge, gate, tree, terrain object, train car, artillery drone or ground vehicle in a network game is now sent to the other players through the game's own network code, as the original did. Until now the rebuild built the hit but never sent it; with no network game running, nothing is sent (`docs/fixes.md`).
