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
