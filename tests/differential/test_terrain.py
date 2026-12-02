"""A mission's map loaded and asked about (docs/terrain.md), against the original x86: three maps (6, 9 and 12 blocks
a side, the tile files GTiles, Tiles and tiles), many points each. test_terrain_all.py does every map.

    .venv/bin/python tests/differential/test_terrain.py

For each map, Terrain::init (the .fit, the .elv's blocks, the tile cache and its .pre, the flags of what each side
has seen, the windows and their pools) and ScenarioMap::init (the .dat), then: the terrain's fields and statics,
where each thing went in the heaps, every heap's memory byte for byte (systemHeap, terrainHeap, the tile cache's,
the flags', the blocks', the pools'), the scenario map's cells, globals and tables. Then the lookups: the height
(newTerrainElevation and the scenario map's), the slope and its normal, the ground's normal, whether a movement cell
can be crossed, and the vertex and cell of a world position, at random points on and off the map and on the
vertices' corners and edges; the tiles (get and set), blockPtr, the cells; markSeen and markRadiusSeen and RevealAll
(the flags' memory after); the block lists; the tile cache read until the heap fills and dumpLRU lets tiles go. Last,
destroy, and systemHeap as it was.

Not compared: the lookups that assert at points off the map (the port's FIX (A) reads an empty cell where the
original read past its map), and a tile one past the cache's table (FIX (A): the original writes past it).
"""
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import finish  # noqa: E402
from terrain import run_maps  # noqa: E402

MAPS = ('Achilles', 'Bakwoods', 'm0506')


def main():
    rng = random.Random(4301)
    b, done = run_maps(MAPS, rng, points=1500, tiles=600, marks=300, reads=3000)
    finish(True, f'{done} maps, {b.calls} calls into the original: the port matched the original')


if __name__ == '__main__':
    main()
