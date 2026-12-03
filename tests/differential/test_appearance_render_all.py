"""The VFX appearances drawn against the original (test_appearance_render.py, docs/appearance.md), whole: every VFX
appearance id the objects name, with the game's shape heap for a mission (test_appearance_all.py's), and the list's
heap made larger (every type at once).

    .venv/bin/python tests/differential/test_appearance_render_all.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from test_appearance_all import LIST_HEAP, SHAPE_HEAP  # noqa: E402
from test_appearance_render import run  # noqa: E402

if __name__ == '__main__':
    run(lambda ids: ids, per_type=3, count=12, heaps_every=6, seed=4802, shape_size=SHAPE_HEAP, data_size=0x400000,
        heap_size=LIST_HEAP)
