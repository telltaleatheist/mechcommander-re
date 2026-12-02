"""The camera's math (docs/camera.md), against the original x86: the map's projection (Terrain::projectTerrain) at
many points, setPosition at both zooms and many positions (on the map, past its edges and corners, in the margins
where the view is kept from showing past the map), scrollCamera by small and large steps, update, and after a frame
drawn vertexProject, getVertexScreenPos, inverseProject (screen to map, within 1e-4) and cameraShowsPosition, on
three maps; Camera::init's defaults and buildScaleTable once.

    .venv/bin/python tests/differential/test_camera.py
"""
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from drawing import Drawing  # noqa: E402
from original import finish  # noqa: E402
from terrain import Fail, f32  # noqa: E402

MAPS = ('Achilles', 'Bakwoods', 'm0506')


def camera(b, name, rng, points):
    h = b.half()
    for _ in range(points):
        b.project(name, f32(rng.uniform(-1.3 * h, 1.3 * h)), f32(rng.uniform(-1.3 * h, 1.3 * h)),
                  f32(rng.uniform(-100, 600)))
    b.world(revealed=1)
    for scale in (100, 1):
        b.new_camera(scale=scale)
        b.new_window(f'{name} zoom {scale}')
        for k in range(points):
            what = f'{name} zoom {scale} position {k}'
            r = rng.random()
            if r < 0.4:
                x, y = rng.uniform(-1.3 * h, 1.3 * h), rng.uniform(-1.3 * h, 1.3 * h)
            elif r < 0.8:
                # Near an edge of the diamond the view is kept in: x + y or y - x near +-(half - margin).
                edge = rng.choice((-1, 1)) * rng.uniform(h - 1400, h - 200)
                along = rng.uniform(-h, h)
                x, y = (edge + along) / 2, (along - edge) / 2 if rng.random() < 0.5 else (edge - along) / 2
            else:
                x, y = rng.choice((-1, 1)) * rng.uniform(0, h), rng.choice((-1, 1)) * rng.uniform(0, h)
            b.set_position(what, f32(x), f32(y), f32(rng.uniform(-50, 400)))
            if rng.random() < 0.3:
                b.scroll(what, rng.randrange(-60, 61), rng.randrange(-60, 61))
            if rng.random() < 0.1:
                b.scroll(what, rng.randrange(-3000, 3001), rng.randrange(-3000, 3001))
            if rng.random() < 0.15:
                b.update(what)
                if rng.random() < 0.3:
                    b.render(what, 4, 0)
                    b.screen_lookups(what, rng, 40)


def main():
    rng = random.Random(4602)
    try:
        b = Drawing(rng)
        done = 0
        for name in MAPS:
            r = b.load(name)
            if r == 0:
                camera(b, name, rng, 400)
            b.unload(name, r == 0)
            done += 1
    except Fail as e:
        finish(False, f'FAIL: {e}')
    finish(True, f'{done} maps, {b.calls} calls into the original ({b.height_aligned} heights within 1e-5, not '
                 f'bit for bit): the port matched the original')


if __name__ == '__main__':
    main()
