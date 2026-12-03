"""The elemental appearances (armored infantry) drawn against the original (test_appearance_render.py,
docs/appearance.md, "Elemental appearances"): every elemental appearance id, a few appearances of each, walked,
jumped and slowed as the objects do, over many frames, with the gesture asked for (+0x5c) as the original's heap
block holds it until the part's gesture is set.

    .venv/bin/python tests/differential/test_elemental_render.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from test_appearance_render import run  # noqa: E402

if __name__ == '__main__':
    run(lambda ids: ids, per_type=3, count=16, heaps_every=4, seed=4808, kinds=(8,))
