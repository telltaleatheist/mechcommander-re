"""The appearance types against the original (appearance.py, docs/appearance.md), whole: every appearance id the
objects name, every 10 degrees and each frame's edges, the camera none and zoomed out, the game's shape heap for a
mission (the shape heap as Scenario::init works it out with 90-pixel sprites), the heaps compared every 25 types. The
frames' pixels are the quick test's (diff_sprites_all draws every table).

    .venv/bin/python tests/differential/test_appearance_all.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from appearance import run  # noqa: E402

# Scenario::init (0x0072ff50): the manager's, legs', torsos' and arms' heap sizes summed, doubled with 90-pixel
# sprites and 60 MB or more. The data heap and the list's heap are the game's made larger: every type at once, and
# the test's two appearances on each, which it never deletes (in the game's 524287 the list's heap fills, and the
# original then crashes in getAppearance: fixes.md).
SHAPE_HEAP = (2097151 + 1572863 + 2097151 + 786431 + 786431) * 2
LIST_HEAP = 0x3fffff

if __name__ == '__main__':
    run(lambda ids: ids, 10, SHAPE_HEAP, 0x400000, LIST_HEAP, 0, 25, scales=(-1, 1))
