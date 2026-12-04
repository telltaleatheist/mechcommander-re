"""Every mission's map (the 73 in TERRAIN.FST) and a made-up one beside each, with the short-range search's MoveMap
on them, against the original x86, as test_movemap.py does for three (docs/pathfinding.md), with fewer rounds a map.

    .venv/bin/python tests/differential/test_movemap_all.py [count]

`count` takes only the first maps (a quick look; the test is all).
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import finish  # noqa: E402
from terrain import maps  # noqa: E402
from test_movemap import run  # noqa: E402


def main():
    names = maps()
    if len(sys.argv) > 1:
        names = names[:int(sys.argv[1])]
    rounds = 300
    b, done = run(names, rounds, 7301)
    seen = ', '.join(f'{k} {v}' for k, v in sorted(b.seen.items()))
    finish(done == len(names), f'{done} maps and their made-up ones, {rounds} rounds each ({seen}), {b.calls} calls '
                               f'into the original: the port matched the original')


if __name__ == '__main__':
    main()
