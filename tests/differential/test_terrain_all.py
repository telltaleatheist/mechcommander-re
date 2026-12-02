"""Every mission's map (the 73 in TERRAIN.FST) loaded and asked about, against the original x86, as
test_terrain.py does for three (docs/terrain.md), with fewer points a map.

    .venv/bin/python tests/differential/test_terrain_all.py [count]

`count` takes only the first maps (a quick look; the test is all).
"""
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import finish  # noqa: E402
from terrain import maps, run_maps  # noqa: E402


def main():
    names = maps()
    if len(sys.argv) > 1:
        names = names[:int(sys.argv[1])]
    rng = random.Random(4302)
    b, done = run_maps(names, rng, points=300, tiles=150, marks=60, reads=600)
    finish(done == len(names), f'{done} maps, {b.calls} calls into the original: the port matched the original')


if __name__ == '__main__':
    main()
