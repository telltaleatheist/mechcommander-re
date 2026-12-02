"""test_terrain_draw.py on every map in TERRAIN.FST, fewer frames each (docs/terrain.md "Drawing").

    .venv/bin/python tests/differential/test_terrain_draw_all.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import finish  # noqa: E402
from terrain import maps  # noqa: E402
from test_terrain_draw import run  # noqa: E402


def main():
    names = maps()
    b, done, lines = run(names, count=12, lookups=20, grid_every=6, seed=4602)
    finish(True, f'{done} maps, 12 frames each ({lines} grid lines, {b.lines_within} within 1e-5; {b.height_aligned} camera heights within 1e-5), {b.calls} calls into the original: the port '
                 f'matched the original')


if __name__ == '__main__':
    main()
