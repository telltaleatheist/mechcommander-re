"""A mission's battlefield drawn on screen as the view moves (docs/terrain.md "Drawing", docs/camera.md), against the
original x86, pixel for pixel: three maps (6, 9 and 12 blocks a side, the tile files GTiles, Tiles and tiles).
test_terrain_draw_all.py does every map.

    .venv/bin/python tests/differential/test_terrain_draw.py

For each map: the map loaded (terrain.py), a camera made and given the map's first window (Terrain::newWindow,
TerrainWindow::init and update: MapBlockManager::update and makeLists), then frames: the view put somewhere, scrolled a
little or more than a screen, zoomed in and out, its haze changed (and none, 0x7fff), what the home side sees changed
(markSeen, AlwaysRevealed off, GodMode, the Clans' side, forceAlways); each frame Camera::update and the terrain's
part of Camera::render (Terrain::render: TerrainWindow::render, each square's tile and overlay), on a 640 by 480
screen kept from frame to frame (so only the squares marked to be redrawn change). Every few frames with
drawTerrainGrid: the movement cells' and the doors' boxes, and the squares' outlines (drawLines), compared as the
draw list's lines. After each frame: the screen, the camera, the window, MapBlockManager's block, the faces count,
forceRedraw, the tile cache's counts, the block list and every heap (the window's vertices and squares, screenPosX and
screenPosY, the tile cache) byte for byte; then vertexProject, getVertexScreenPos, inverseProject (within 1e-4) and
cameraShowsPosition at random points.
"""
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from drawing import Drawing, frames  # noqa: E402
from original import finish  # noqa: E402
from terrain import Fail  # noqa: E402

MAPS = ('Achilles', 'Bakwoods', 'm0506')


def run(names, count, lookups, grid_every, seed):
    rng = random.Random(seed)
    b = Drawing(rng)
    lines = done = 0
    try:
        for name in names:
            r = b.load(name)
            if r == 0:
                lines += frames(b, name, rng, count, lookups, grid_every)
            b.unload(name, r == 0)
            done += 1
    except Fail as e:
        finish(False, f'FAIL: {e}')
    return b, done, lines


def main():
    b, done, lines = run(MAPS, count=40, lookups=60, grid_every=8, seed=4601)
    finish(True, f'{done} maps, 40 frames each ({lines} grid lines, {b.lines_within} within 1e-5; {b.height_aligned} camera heights within 1e-5), {b.calls} calls into the original: the port '
                 f'matched the original')


if __name__ == '__main__':
    main()
