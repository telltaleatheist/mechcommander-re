# The camera

The view's camera (the original's `L:\mcx\Camera\Camera.cpp`, `src/Camera/`). It decides where the view looks from,
turns map positions into screen positions and back, and scrolls. MC1-46 ported its core; MC1-48 its `render` and
the camera list (`Camlist.cpp`, `src/Camera/camlist.*`); MC1-97 the windows (`src/Camera/viewwin.h`, below).
Following a unit and the game world's parts `render` draws (the craters, the objects) are still hooks for step 5.

## The fields

A camera is 0x100 bytes in the original, taken from the camera list's heap (`operator new` at `0x006adeb0`, through
`heapObjectNew`). `src/Camera/camera.h` lists every field at its offset. `TerrainWindow::render` reads these fields
directly:

- `projSin` and `projCos`;
- `halfWidth` and `halfHeight`;
- `screen100`/`screen50` and `lastScreen100`/`lastScreen50`;
- `position`;
- `cameraScale`.

The zoom is `cameraScale`. 100 is full size. 1 is zoomed out: the map is drawn at half size from the tiles' second
set (`TerrainBlock`'s `zoomOffset`, the 90 file).

The two `init`s:

- `Camera::init()` (`0x006b0840`, emitted in `Camlist.obj`) sets the constructor's defaults.
- `init(FitIniFile*, hasTarget, id)` (`0x006adf50`) reads the camera's FIT block, each value with a default:
  PixelScalar, ProjectionAngle (30), BackgroundColor, HazeLevel and HazeInc, JumpThreshold, CamSpeed, CamDistance,
  DistanceFactor, SpeedFactor, DistanceThreshold, MinScrollSpeed, ScrollyCam, the window's corners. A missing
  MinScrollSpeed sets `distanceThreshold` to 90, not `minScrollSpeed` (kept: a typo in the original).

`TerrainCamera`'s two inits are never called; they are preserved.

## The projection

`Terrain::projectTerrain` (`0x0073c0c0`) gives a map position's place on the whole map's picture, at full size and
at half:

1. The map's ground is turned 45 degrees.
2. Its rows are squashed by sin 30.
3. Each part is rounded down to a pixel (`floor`, then `_ftol` into a 16-bit value).
4. The height is taken off the row as whole meters.

`Camera::update` (`0x006aeb80`) does this for the camera each frame:

1. It keeps last frame's `screen100`/`screen50`.
2. It puts the camera where it should be (`setPosition`).
3. It updates the terrain window when the target changed or the game is paused.
4. It projects the position into `screen100`/`screen50`.

The terrain's drawing places every vertex relative to that: the first vertex is projected and placed against the
camera's projection and the view's middle; the rest are stepped from it (docs/terrain.md, "Drawing").

## Keeping to the map

`setPosition` (`0x006afd90`) keeps the camera inside the map's diamond. The diamond is the map's half side less a
margin of 1300 meters. The margin shrinks near the middle of an edge, so the view doesn't show past the map:

- For each of the edges' middles, it takes the distance from the camera. The first one under 1675 meters (1850
  zoomed out) gives `v = distance - 1300`. Otherwise `v` is 375 (550 zoomed out).
- When `v` is positive, the margin is `1300 - v * 2.4666667` (`1.3636364` zoomed out).

A position past an edge goes onto it. A position past a corner goes onto the corner. Inside, the camera's height is
the ground's (`getTerrainElevation`). The compares are the x87's, so an unordered one (a NaN) counts as "less".

`scrollCamera(dx, dy)` (`0x006afd10`) moves the view `dx` pixels right and `dy` down the screen. On the map that is
`x += dx + dy` and `y += dx - dy`. A camera that was following lets go of its target first.

## Screen to map

`inverseProject` (`0x006ae7d0`) answers the map position under a screen point:

1. It takes the window's vertex nearest the point (squared distance in whole pixels, `imul`, wrapping).
2. It takes the first square with that vertex as a corner that holds the point: the directions from the point to the
   square's corners, in order, are each within 180 degrees of the next.
3. It finds the point's distance and angle from that square's top left vertex. Zoomed out, these count double.
4. It turns them back through the 60-degree diamond the ground is drawn as.

The answer's height is that vertex's. With no such square, the answer is the nearest vertex at angle 0 and
10,000,000 pixels: far off the map. It always returns 0.

`vertexProject` (`0x006afc80`) answers where a map vertex was last drawn (`screenPosX/Y`), with its block and place
clamped to the map. It gives 0 and (10000, 10000) when the vertex wasn't drawn.

## The port

- Following a target (`update`'s mode 1, `0x006aebc0`..`0x006af339`), the view windows, `activate` showing its window
  and finding objects all go through `cameraHooks` until BaseObject, the object list and the interface are ported.
  Unset, each hook does nothing. The window hooks have their ported bodies in `useViewWindows()` (below), which the
  game installs once its interface is ported (nothing calls it yet; the tests keep their own stand-ins).
- `buildScaleTable` (`0x006adef0`) makes seven tables of 256 bytes, `j / (scaleEntry[i] + 1)`. Its loop runs to the
  end of `scaleEntry` by address, as written. Nothing ported reads them yet (a sprite's scaled draw, MC1-44).

## Drawing a frame

`Camera::render` (`0x006af420`) draws one frame of the view, called as the eye by the camera list's `renderView`:

1. `MaxObjectsDrawn` is cleared. With a view window (`+0xdc`), its pane (the window's vtable `+0x24`, a hook) becomes
   `globalPane` and its window `globalWindow`, put back at the end.
2. `prepareBackground` (empty). When the pane's size differs from the camera's `width` and `height` (an x87 compare:
   a NaN counts as equal), they are set from it, with the projection's sin and cos and the half sizes. A camera of a
   400 by 400 pane never gets them from here.
3. The zoom (`cameraScale != 1`) against `lastZoom`: a change lets go every sprite frame (`SpriteManager::dumpALL`).
4. The draw list is reset; the terrain window draws (`TerrainWindow::render(hazeLevel, 1)`), the grid
   (`drawTerrainGrid`), the craters and the objects (`CraterManager::render`, `ObjectQueue::render`: hooks). When a
   frame was let go meanwhile (`gRestartRender`), the list is reset and the craters and objects added again (the
   terrain is not). The list is sorted and drawn.
5. `drawCameraCircle` (a debug view, nothing in the game sets it) draws a dot (color 0xfe, 3 by 3) at the map position
   under the view window's object's point: `inverseProject`, then the ground's projection back from the camera's
   position with the height's difference subtracted. The point is read through the window's `+0x4dc` object, with
   no null check on the window: a camera without one faults there.
6. Paused (`gamePaused`) or asked (`gameAsked`, a network game's): the whole screen is darkened (one polygon through
   the palette's haze table -7, on the screen port's frame), then `art\pause.shp` is drawn at (half width, 60) or
   `art\asked.shp` at the middle. Each shape is read into the object cache the first time and kept (the camera
   list's `destroy` forgets them).
7. `currentScaleFactor` is 0.5 zoomed out, else 1.

## The camera list

`CameraList` (`0x006b02f0`..`0x006b13e0`, 0x28 bytes from systemHeap) is a linked list of the mission's cameras,
made by `Scenario::init` from its FIT's `CameraFileName` (`data\cameras\cameras.fit` in MISC.FST).

- `init(fitName, heapSize)` makes the cameras' heap (`+0x1c`; `Camera::operator new` reads it, kept in the port's
  `cameraHeap`), then reads `CameraInfo`'s `NumCameras` (at most 4, else `0xcabb0005`) and, for each n,
  `Camera<n>` or, when that block is missing (or no memory for it), `ObjectCamera<n>` (a camera that follows an
  object; neither: `0xcabb0003`). Each is made with the inline constructor's defaults, read by `Camera::init(fit,
  hasTarget, n + 1)` and added. One whose init fails is left made and not added.
- The inline constructor leaves some fields as its block's bytes (a fresh heap's 0xff fill): `lastScreen100` and
  `lastScreen50`, `mainWindow` and `id` (set only for a camera with a view window), `partNumber` and
  `objectClassId` (only for an object camera), `+0x6c`, `scrollFrom`. So a camera without a view window has an id
  of -1, and `findCameraFromIDNumber` never finds it by its number. The port's camera lives outside its block, so
  `init` copies those fields from the block. The list's own constructor (Scenario::init's) leaves `numCameras`
  (`+0x20`) too; only `init` reads it, after setting it.
- A camera's class is its mode (`+0x44`). Its name (`+0xc8`, 8 bytes) is never written: always empty. `find(name)`
  uppercases each camera's name in place and the first 7 letters of the one asked for.
- `activate`, `deactivate`, `changeCamera` and `update` keep the camera shown (`+0x14`), its class (`+0xc`) and the
  one before it (`+0x10`). A camera whose update answers `0xcabb0002` is deactivated, and when it was shown, the one
  before it is shown again if it activates.
- `Camera::activate` (`0x006afa70`) shows the camera's view window through its vtable with no check that it has
  one, so activating a camera whose FIT block has no `WindowLeft` would fault. No camera the game ships is like
  that (every one in `cameras.fit` has a window), so the port keeps the call behind its hook and leaves it there.
- `removeAll` lets go each camera (the inline destructor lets go its view window, a hook) and its link; `destroy`
  also lets go the heap, forgets the scale table (it was in that heap) and the two shapes, and lets go the
  interface's main window (a hook).
- `findTopCameraWindow` is never called. As written, it reads the window to compare with from address 0xdc (the top
  camera so far is always none), so it faults on the first ready, active camera; the port answers none there
  (FIX (A)).

## The windows

The window half of `Camera.cpp` (`0x006ad150`..`0x006ade90`, MC1-97): the view window a camera draws into, and the
interface's main window that holds the one or two view panes.

- `viewWindow` (vtable `0x0078054c`, 0x500 bytes) is made as an `aTitleWindow` (its constructor, its deleting
  destructor), but its `init`, `destroy`, `resize` and `handleEvent` call `aObject`'s, so it never gets a title bar
  or edges: the five bar pointers stay null. Its own fields: the drag box (`boxFrom`, `boxTo`, floats), the camera,
  `inMainHolder` (a pane of `mainHolder`) and a copy of the last event it handled. `init` sets `+0x58` to 5.
- `setWindowCamera` gives camera 1's view back color 0xef and camera 2's 0xf8; other ids keep theirs.
- `resize` snaps to 40 pixels when the window's grid is on (0 becomes 40), then hands the camera its new size
  (width, height, halves, the projection's sine and cosine) and asks the terrain to redraw. Unless
  `leaveSwoopyOff`, the camera is swoopy only when the view is at least 250 by 250. `Camera::init(CamData*)` makes
  the same choice at 150, so a view between the two sizes would turn swoopy when made and not when resized. The game
  never shows either: its only camera file (`data\cameras\CAMERAS.FIT`, one `ObjectCamera0`) sets `SwoopyCamOff`,
  so `leaveSwoopyOff` is on, and nothing calls `init(CamData*)` but its vtable slot.
- `handleEvent` keeps a copy of the event first. Close (0xd) deactivates the camera and takes the window off the
  screen. The screen's size (0x12) makes the screen's frame `globalPane`/`globalWindow`. Zoom (0x1a) toggles the
  camera between 100 and 1 (`fieldB0` set, the terrain redrawn); paused, asked, in a network game or on a
  45-degree-only machine it can only zoom out. Center (0x1c) drops the camera's target. Then a pane of `mainHolder`
  hands every event but 8 and 9 to the interface (`InterfaceObject::handleEvent`, when there is one) and stops.
  Otherwise a click (1) swaps with the active pane: the active camera takes this view's target (or, with none, its
  place), and this camera takes the active one's old target (or its old place). A click in the active pane makes the
  same calls and changes nothing. The game never swaps: its one camera's view (`MainWindow = 1`) is `mainHolder`'s
  pane, made with `inMainHolder` set, so its clicks go to the interface. Only a modded camera file with a second view
  could.
- `display` (while the mission runs, up to `scenarioEndTurn`) has `Scenario::render` draw into it, then on camera
  1's view in a network game that has a session (`MPlayer`'s `+4`) with `displayProfileData` 2 prints the session's
  statistics (`SessionManager::GetStats`, the `sessionStats` hook) at (180, 72). Then its children, the
  interface's drag box (`AG_StatusBar` style 0x109, remembered; once it goes, the last one is wiped with style
  0x10a), and its frame in color 0x10.
- `drawBox` draws four lines on its pane; a side of -1 is its edge (0, or width/height less one).
- `leave` hides the interface's tags and sets the default cursor. `ToggleZoom` zooms `mainHolder`'s active pane.
- `aMainWindow` (vtable `0x007803e4`, 0x4c8 bytes), `mainHolder`, is an `aHolderObject` made with only `aObject`'s
  constructor. `init()` sizes it to the screen and sets `clockTime` to -1; `init(x, y, w, h)` makes the clock, a
  loose `aObject` 40 wide and `lineFont`'s height at 1.5 plus 4 high (24 when there is no `whiteFont`: it tests
  one font and measures the other), back color 0x10, and puts the holder at depth -50. `handleEvent` resizes it to
  the screen on 0x12.
- `Retile` lays out the panes, then puts the clock 2 pixels in from the active pane's right edge and 2 down from the
  holder's top. `SetVertical` retiles. `SetTiled` activates the other pane's camera before showing it and deactivates
  it after hiding it. `SetActivePane` is the holder's, then asks for the active pane and drops the answer.
  `ZoomActivePane` is the view's zoom key on the active pane's camera.
- `display`, in a mission with a time limit, redraws the clock whenever `actualTime` moved: wiped, framed in 0x1f,
  the minutes and seconds left (`%02i:%02i`, `lineFont` at 1.5) in color 0x1f, or `00:00` in 0xef once the time
  is up. Minutes are cut to 16 bits, as written. The original's text buffer is 8 bytes on the stack; 10,000
  minutes or more overrun it by up to 2 bytes into a local nothing reads after, so nothing shows. The port's is 32.
- `Camera::init(CamData*, hasTarget)` (`0x006ae550`) is the saved layout's init: the camera's fields from the
  record, a new view window at its left, top, width and height (rounded through `_ftol`), the camera given to it,
  the swoopy choice above, the projection, and a terrain window. With a target, the camera follows the last unit of
  the home team's side that this machine runs (else the record's part).

The port guards what reads through null (FIX (A), `docs/fixes.md`): a click, `ToggleZoom` or `ZoomActivePane` with
no `mainHolder` or no active pane, a display with a mission on a view without a camera, `SetTiled` with a pane
without one, the main window's display with no mission, `Camera::init` with no terrain or home team, a window
destroyed with no camera list. None happens in the game: every view the game makes has a camera, and `mainHolder`
is made with the mission.

## The source comments (`src/Camera`)

### `camera.cpp`

- FIX (A): the shape drawing reads a table only inside a registered range (Vfx/canvas.h, docs/sprites.md).
- FIX (A): the original calls init on a window it failed to make; here the error init(FIT) gives then.
- FIX (A): no terrain (the original's newWindow reads through null): no terrain window.
- FIX (A): no home team or mech list (the original reads through null): nothing taken.
- FIX (A): no camera list (the original's remove reads through null).
- FIX (A): no mainHolder (the original reads through null; a view's click always has one in the game).
- FIX (A): a view with no camera (the original reads its id through null).
- FIX (A): no mainHolder (the original reads through null).
- FIX (A): no scenario (the original reads its time limit through null).
- the original's 8 bytes on the stack, overrun from 10,000 minutes on
- FIX (A): a pane with no camera (the original calls through null), here and below.
- FIX (A): a pane number past the two, or an empty pane (the original reads past the panes or through null).
- FIX (A): no window (the original draws through null).
- L:\mcx\Camera\Camera.cpp: the camera's core (where it looks, the ground's projection and its inverse, scrolling). docs/camera.md.
- as the exe's data has it until a FIT sets it
- the exe's (Camera.cpp's) constant
- The x87's fcom equal test (C3): also true when either is a NaN.
- render's paused screen: the whole screen darkened (its haze table -7, one polygon over the screen port), then the shape (art's pause.shp or asked.shp, read into the object cache the first time) drawn.
- namespace
- Seven tables of 256 bytes, each j / (entry + 1), from the camera list's heap. Its loop runs to the end of
- scaleEntry by address, as written. Read by nothing ported yet (a sprite's scaled draw, MC1-44).
- The camera's FIT block: its look, its view window (a window of its own, or the screen's pane when the FIT has
- none) and, for a camera that follows (`hasTarget`), the following's settings, each with a default. A missing
- MinScrollSpeed sets DistanceThreshold to 90, not itself (docs/camera.md).
- as written
- Empty.
- The map position under a screen point: the window's vertex nearest it, a square with that vertex as a corner
- that holds the point (its corners' directions from the point all within 180 degrees of the next), then the
- point's distance and angle from the square's top left vertex turned back through the 60-degree diamond the ground
- is drawn as. Its height is that vertex's. With no such square, the nearest vertex at angle 0 and 10,000,000
- pixels: far off the map. Always 0. docs/camera.md, "Screen to map".
- the bits of 2.0f, compared as an integer
- imul: wraps
- x87 C0: less, or unordered
- kept unrounded
- Each <= 180, unordered passing as x87's compare does.
- A frame's move: following its target (a hook until BaseObject, MC1-44), then setPosition, the terrain window
- updated when the target changed or the game is paused, and the position projected for the terrain's drawing.
- -1 for a camera not yet set (mode -1).
- A frame of the view, as the eye (the camera list's renderView): drawn in its view window's pane (a hook, the
- interface's), its sizes and the projection's sin and cos redone when the pane's size changed, every sprite frame
- let go when the zoom changed, then the terrain, the grid, the craters and the objects (hooks: step 5) added to the
- draw list, again if the sprites were let go meanwhile, sorted and drawn. Over them: the camera circle (a debug
- view), and the paused game's darkened screen and shape. docs/camera.md, "Drawing a frame".
- The window's point turned to a map position and drawn back as a dot (color 0xfe): the ground's projection from the camera's position, without its height's (only the difference's).
- Ready cameras become active (an active one stops here); its window shown (a hook: the interface's); a terrain
- window made for it the first time and updated; a following camera finds its target again.
- Follows `object` (or the fallback, or nothing); `jump` puts the camera on it at once, else update moves it there.
- The same for the object with that part number (on a mission) or id (-1: the target kept).
- Where a map vertex was last drawn (its block and place clamped to the map): 0 and (10000, 10000) when it wasn't.
- Moves the view `dx` right and `dy` down the screen: on the map, turned 45 degrees. A following camera lets go of
- its target first (changeTarget(nullptr, 0), which updates it).
- Puts the camera at `pos`, kept inside the map's diamond: the map's half side less a margin that shrinks as the
- view nears an edge's middle (where it shows past the map), more zoomed out. Inside, its height is the ground's.
- docs/camera.md, "Keeping to the map".
- x87 C0: less, or unordered
- x87 C0: less, or unordered
- The constructor's defaults.
- Camera's defaults, written out again. Never called; preserved.
- ---- Camera::init from a CamData, and the camera's windows (MC1-97): the view window, the interface's main window (mainHolder) and ToggleZoom, and the hooks they fill. docs/camera.md, "The windows".
- init(FIT)'s work from a saved layout: the look copied, a view window of its own (never a pane of mainHolder), and
- a terrain window. One that follows takes the last of the home side's mechs this machine runs as its part.
- 150 pixels here, 250 in viewWindow::resize (docs/camera.md).
- aObject's init (not aTitleWindow's: no bars), then its own fields cleared.
- Its camera taken off the camera list (the camera itself kept), then aObject's destroy.
- Closing it deactivates its camera; the zoom key toggles full size and zoomed out (zoomed out only, when paused,
- in a network game or on a 45-degree-only machine); a pane of mainHolder hands its events to the interface. A
- click in a view that isn't the active pane swaps the two cameras' targets (or places).
- On the 40-pixel grid when it snaps; its camera takes the new size (swoopy only from 250 pixels each way).
- The mission drawn into it (until scenarioEndTurn), the network statistics on the first camera's view, its
- children, the drag box (wiped once when it goes), and its frame.
- Camera 1's view gets back color 0xef, camera 2's 0xf8 (others keep theirs).
- Four lines on its pane; -1 for a side: its edge.
- The whole screen; the clock drawn on the first display.
- The holder, and its clock: 40 pixels wide, lineFont's height at 1.5 plus 4 high (24 without whiteFont), back
- color 0x10, put at the active pane's top right; the holder behind everything (depth -50).
- whiteFont tested, lineFont measured, as written.
- The screen's size changed (0x12): resized to it.
- The panes, then, in a mission with a time limit, the clock redrawn whenever actualTime moved: the minutes and
- seconds left in white, "00:00" in red once the time is up.
- The panes laid out, then the clock put 2 pixels in from the active pane's right edge, 2 down.
- Tiling shows the other pane, so its camera is activated first; untiling deactivates it after.
- The active pane's camera toggled as the view window's zoom key does.
- The holder's, then the active pane asked for and not used.
- The hooks the windows fill (useViewWindows).
- Camera::init(FIT)'s view window (0x006adf50, from its window part): a viewWindow, in a window of its own (an aEmptyTitleWindow with its zoom and close buttons and the resize corner) or, for the FIT's MainWindow, a pane of mainHolder (made the first time), added only for a ready camera.
- namespace
- activate's (0x006afa70): the window's holder put back on the screen, then the window drawn.
- render's (0x006af420): the last event's point in the object it went to.
- The camera list's (0x006b0cc0, 0x006b0a80).
- ScrollScreen's (0x00611cd0).

### `camlist.cpp`

- _strupr in place. FIX (A): at most the name's 8 bytes (the original runs to a NUL; nothing ever writes the name, so it is always the constructor's 8 zero bytes).
- FIX (A): their registrations for the shape drawing dropped with them (loadShape's, camera.cpp).
- Meant to find the ready, active camera whose window is on top (the window's vtable +0x88). As written, the window compared with is read from address 0xdc (the top camera so far, always none, its +0xdc): the original faults on the first ready, active camera. FIX (A): none is returned there instead. Otherwise the answer is reset for each camera, so it could only have been the last one's.
- L:\mcx\Camera\Camlist.cpp: the camera list. docs/camera.md, "The camera list".
- remove: not in the list
- a camera's update: it ended (update goes back)
- init: neither Camera<n> nor ObjectCamera<n>
- init: no memory for the heap
- init: NumCameras over 4
- A name against a camera's (+0xc8, 8 bytes): equal up to the first NUL, or in all 8 bytes.
- namespace
- The cameras let go, then their heap; the scale table (in that heap) and the pause and asked shapes forgotten, and the interface's main window let go (a hook: the interface's, step 5).
- the port's copy of +0x1c (Camera::operator new reads it)
- The fields the list's inline constructor doesn't write hold its block's bytes (a fresh heap's 0xff fill, or what an earlier block left) until something writes them: render, update, or Camera::init's window or object-camera keys. The port's camera lives outside its block, so they're copied from it (docs/camera.md, "The camera list").
- namespace
- The cameras' heap made, then each of the FIT's NumCameras (at most 4): Camera<n>, or ObjectCamera<n> (one that follows an object) when there is no Camera<n> (or no memory for one). Each is made with the constructor's defaults, read from its block (Camera::init, id n + 1) and added. A camera whose init fails is left made, not added.
- The inline constructor: Camera::init's defaults (the same values), and the fields it leaves as the block's.
- Always 0 (a link that couldn't be made is added as none: AddToTail ignores it).
- The camera's link let go (not the camera); nothing while destroying.
- By name: the first 7 letters given, uppercased, against each camera's name, which is uppercased in place first. The last camera looked at when none matches is not returned: none is.
- By class, and by name (as written, no case changed) when one is given.
- The next camera of the class after `camera`, wrapping around to the ones before it. A camera not in the list: every camera of the class from the head (twice over), the first found.
- Every camera let go (the inline destructor: its view window let go, a hook, the interface's) with its link.
- Every ready camera activated; the first that activates is shown.
- The camera of that name activated when it isn't active, and shown when none is; returned even when its activate failed.
- The same by class (and name when given); none when its activate fails.
- Every active camera of that name deactivated; none is shown when it was.
- The first camera of the class (and name) shown, unless that class is shown already.
- The camera shown deactivated and `camera` activated; shown when that succeeds (the old one kept to go back to).
- The frame's view: the terrain's block lists cleared, then each active camera of that view window drawn as the eye.
- Each active camera's update. One that ended (CAMERA_GONE) is deactivated; when it was shown, the one before it is shown again if it activates. The last active camera's answer.
- The camera following that object.
- The first camera not active.

### `camera.h`

- The view's camera (the original's L:\mcx\Camera\Camera.cpp and camera\camera.h): where the view looks from, how the map's ground turns into screen positions and back, and its scrolling. Its core only: following a unit, its render (the objects and the interface over the terrain, MC1-48) and the camera list (Camera/camlist.h) are in docs/camera.md.
- What init(CamData*) takes in place of a FIT block (0x40 bytes; the mission's saved window layout keeps one).
- the view's pixels
- the view window's place
- A camera (0x100 bytes in the original, from the camera list's heap). The map's ground is drawn turned 45 degrees and seen from projectionAngle up; the fields TerrainWindow::render reads directly are marked.
- the FIT's PixelScalar
- the FIT's ProjectionAngle (30)
- sin and cos of it (render's grid)
- the view's pixels
- the view's middle (render)
- the position projected at full size (render)
- and at half (zoomed out)
- the same before this frame's move (render)
- -1 made, 0 looking where it is put, 1 following its target
- the FIT's BackgroundColor
- the FIT's HazeLevel (the ground's haze, TerrainBlock::draw)
- the FIT's HazeInc (the haze each corner seen adds)
- the FIT's MainWindow
- the object it follows (a BaseObject, step 5's)
- the FIT's partNumber
- the FIT's ObjectClassId
- followed when changeTarget is given none
- the target's facing it last followed
- where a scrolly-cam move started
- the FIT's JumpThreshold (250)
- the FIT's CamSpeed (50)
- the FIT's CamDistance (50)
- the target changed: the terrain window updated on the next update
- the same, set elsewhere
- the FIT's DistanceFactor (25)
- the window of the terrain it shows
- where it looks (render)
- init's
- the FIT's Ready
- its view window (the interface's, a viewWindow)
- the FIT's CameraScale: 100 full size, 1 zoomed out (half) (render)
- the FIT's ScrollyCam
- the FIT's SpeedFactor
- the FIT's DistanceThreshold
- the FIT's MinScrollSpeed
- In the original's vtable order (0x0078069c, after the deleting destructor, which is inline in the camera list's removeAll).
- The terrain's own camera (never made: both its inits are preserved).
- The game world's parts the camera reaches (step 5 and MC1-44: BaseObject, the object list, the interface's view windows). Unset, each does nothing: no target is ever found, and a camera has no window.
- An object's position (BaseObject's vtable +0x6c).
- The object list's lookups: findObjectFromPart (part != 0) or findObjectId. nullptr for none.
- update following its target (mode 1 with one, 0x006aebc0 to 0x006af339): `pos` moved toward it. 1 when update ends there (the target is gone: changeTarget(nullptr, 0) is called), else 0.
- init's view window, from the FIT's WindowLeft/Top/Right/Bottom (a viewWindow, and its holder), the camera's id set before the window takes it. 0 or an error.
- activate's showing of the camera's window.
- MC1-48. render's pane: the camera's view window's (its vtable +0x24); unset, the pane drawn on is kept.
- render's drawing of the craters and the objects (CraterManager::render, ObjectQueue::render: step 5).
- render's camera circle: the screen point of the view window's +0x4dc object (its +0x4ec and +0x4f0 less the object's vtable +0x38 and +0x3c). 0 when the window has none (the point is then 0, 0).
- The camera list's: a camera's view window let go (its vtable +0x8, then deleted); the interface's main window (mainHolder) let go.
- The view window's (MC1-97): Scenario::render(scenario, window), the mission drawn into a view; MPlayer's session manager (its +4), null when the network game has none (unset: none); the statistics line, SessionManager::GetStats(session, text): it receives that session (never null) and a 256-byte buffer, and answers 0 when it wrote the text, else none to show; InterfaceObject::HideTags(theInterface), the units' name tags taken down when the cursor leaves a view.
- The camera list's heap (cameraList +0x1c, 0x007f0948): a copy kept by CameraList::init and destroy.

### `camlist.h`

- The camera list (the original's L:\mcx\Camera\Camlist.cpp and camera\camlist.h): the mission's cameras, read from its camera FIT, the one shown, and their activating, updating and drawing. MC1-48. docs/camera.md, "The camera list".
- A camera's link in the list (0xc bytes, vtable CameraNode's, from the C library's new).
- Only the link: the camera stays.
- The list (0x28 bytes, vtable 0x007841dc, from systemHeap), made by Scenario::init with its inline constructor. A camera's class is its mode (+0x44).
- the class of the camera shown (changeCamera's)
- the camera shown before it (update goes back to it)
- the camera shown
- let go by destroy; nothing sets it
- the cameras' heap (init's): cameraHeap
- the FIT's NumCameras, at most 4
- set by destroy: remove does nothing then

### `viewwin.h`

- The camera's windows (the original's L:\mcx\Camera\Camera.cpp, its window half): the view window each camera draws into, and the interface's main window (mainHolder), the holder of the one or two view panes with the mission clock in the corner. docs/camera.md.
- A camera's view window (vtable 0x0078054c, 0x500 bytes). Made as an aTitleWindow (its constructor and its deleting destructor's destroy), but its init, destroy, resize and handleEvent go to aObject's: no title bar or edges are ever made.
- aTitleWindow's: its destroy, then aObject's destructor.
- Not virtual.
- The interface's drag box (step 5 sets it): drawn by display while either far corner is not 0. ScrollScreen keeps boxFrom on the same place of the map while the view scrolls.
- a pane of mainHolder: its events go to the interface first
- a copy of the last event handled (init clears only its object, +0x4dc)
- The interface's main window (vtable 0x007803e4, 0x4c8 bytes), mainHolder: the screen-sized holder of the view panes, with a small clock window at the top right of the active pane counting down the mission's time limit.
- Not virtual.
- the mission clock's window
- actualTime when the clock was last drawn (init: -1)
- viewWindow::display's last drag box drawn (statics of Camera.cpp's), wiped once when the box goes.
- The camera hooks the windows fill (cameraHooks' makeWindow, showWindow, windowPane, circlePoint, destroyWindow, destroyMainHolder, and ScrollScreen's mainCamera and viewPoint), for the game to install once its interface is ported (step 5: nothing calls it yet); the tests keep their own stand-ins.

### Global descriptions (`camera.h`, `camlist.h`)

- the view's camera
- 7 tables of 256: j / (scaleEntry[i] + 1)
- the FIT's SwoopyCamOff
- a dot where the view window's object points (a debug view)
- pause.shp, loaded the first time the game is drawn paused
- asked.shp, the same for a network game's asked pause
- render's: 0.5 zoomed out, else 1
- render's: the last frame's zoom (1 full size, 0 zoomed out)
- system.cfg's cameraPath ("data\cameras\")

## Tests

- `tests/differential/test_camera.py`, on `drawing.py`, covers three maps:
  - `projectTerrain` at points on and off the map.
  - At each zoom: `setPosition` anywhere, near the diamond's edges and in its corners' margins; `scrollCamera` by
    small and large steps; `update`.
  - After a frame is drawn: `vertexProject`, `getVertexScreenPos`, `inverseProject` (within 1e-4) and
    `cameraShowsPosition` at random points.
  - Also `Camera::init`'s defaults and `buildScaleTable` (its table and heap).
  - The camera's 0x100 bytes are compared after every call.
- The camera's height is the exception. It is the ground's (`getTerrainElevation`), which matches within 1e-5 but
  not bit for bit (docs/terrain.md). It is compared within that tolerance, and then the port is given the
  original's value, so later frames start from the same place.
- `test_terrain_draw.py` drives the camera through drawn frames (docs/terrain.md, "Drawing").
- `test_camera_render.py` (MC1-48) draws frames through `Camera::render` itself on three maps: in the screen's pane
  and a view window's, at both zooms, with the camera circle, the paused and asked screens (their shapes read from
  ART.FST) and a frame drawn again. It compares the screen, the camera, the draw list and the globals above. The
  craters and objects are counted on both sides; the original's draw list is stood in for, so no grid lines.
- `test_camera_list.py` (MC1-48) makes the list from every camera FIT the missions name (all 107 missions, Desperate
  Measures' included: `cameras`, 8191 bytes; the editor's scenario: `editcam`, 16384, not on the disc) and from the
  test's own (four cameras of both kinds, with and without view windows and the main window; too many; a missing
  block; a block missing a key), then makes random calls into it, then removeAll, destroy and delete. After each:
  the answer, the list, each camera's bytes, the cameras' heap and the view and main windows made and let go
  (stood in for on both sides). A camera without a view window is never activated (above).
- `test_camera_windows.py` (MC1-97), on `test_widget_boxes.py`'s screen and heaps with six cameras (their
  activate, deactivate and changeTarget logged): random runs of a main window with two or three view panes and a
  view on the screen, then resizes, boxes, cameras set and changed, the drag box, the game's flags, the mission and
  its clock, events (clicks swapping cameras, zoom, close, the screen's size, center), displays, leave, tiling,
  panes, zoom, the active pane, `ToggleZoom` and `Camera::init` from random layouts, then every window destroyed.
  After each call: every object's fields, each view's last event, the cameras, the globals, the log, the pixels;
  the heaps every 10 calls. The statistics line runs with and without a network session. Not run: the guarded
  cases above; `Camera::init`'s whole terrain-window branch (the terrain has no windows on either side, so
  `newWindow` answers none: modes 0 and 1, the `partNumber`/`objectClassId` copy, the home side's units and
  `settled` are untested; a working terrain window needs a loaded map, `drawing.py`'s); and the hooks
  `useViewWindows` fills (`Camera::init(FIT)`'s view windows). The insides of `Scenario::render`,
  `SessionManager::GetStats` and `InterfaceObject::HideTags` are stood in for and logged.

The debug start's map view uses the camera too (`mcg --show-map m0101`, docs/shell.md).
