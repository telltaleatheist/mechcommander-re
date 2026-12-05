"""Every mission's map (the 73 in TERRAIN.FST), its .gmm and a made-up map beside each, with the long-range map,
GlobalMap, against the original x86, as test_globalmap.py does for three (docs/pathfinding.md), with fewer rounds a
map; and the build (init(ScenarioMap*)) on each mission's own map as well.

    .venv/bin/python tests/differential/test_globalmap_all.py [count | first:end]

`count` takes only the first maps (a quick look); `first:end` the maps from first up to end (0 to 73), as the
ledger's four runs diff_globalmap_all_1 to _4 do: the whole sweep takes over three hours. Each map has its own random
stream from the seed, so the four ranges together do just what one run of all 73 does.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import finish  # noqa: E402
from terrain import maps  # noqa: E402
from test_globalmap import run  # noqa: E402


def main():
    names = maps()
    if len(sys.argv) > 1:
        first, _, end = sys.argv[1].rpartition(':')
        names = names[int(first or 0):int(end)]
    rounds = 100
    b, done = run(names, rounds, 7402, build_real=True)
    seen = ', '.join(f'{k} {v}' for k, v in sorted(b.seen.items()))
    finish(done == len(names), f'{done} maps ({names[0]} to {names[-1]}), their .gmm and made-up ones, {rounds} '
                               f'rounds each ({seen}), {b.calls} calls into the original: the port matched the original')


if __name__ == '__main__':
    main()
