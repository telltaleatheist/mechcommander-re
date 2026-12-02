# The camera

The view's camera (the original's `L:\mcx\Camera\Camera.cpp`, `src/Camera/`). It decides where the view looks from,
turns map positions into screen positions and back, and scrolls. MC1-46 ported its core. These parts are still
hooks, for MC1-44 and step 5:

- following a unit;
- its `render` (the objects and the interface drawn over the terrain);
- the camera list.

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
  Unset, each hook does nothing.
- `buildScaleTable` (`0x006adef0`) makes seven tables of 256 bytes, `j / (scaleEntry[i] + 1)`. Its loop runs to the
  end of `scaleEntry` by address, as written. Nothing ported reads them yet (a sprite's scaled draw, MC1-44).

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

The debug start's map view uses the camera too (`mcg --show-map m0101`, docs/shell.md).
