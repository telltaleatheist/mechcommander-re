"""The pop-up appearances (gates' and turrets' looks) drawn against the original (test_appearance_render.py,
docs/appearance.md, "PU appearances"): every PU appearance id the objects name, a few appearances of each, opened,
closed and destroyed as the objects do, over many frames, with the recolor table's index nothing writes (+0x60) as the
original's heap block holds it and one of each kind of value put there.

    .venv/bin/python tests/differential/test_pu_render.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from test_appearance_render import run  # noqa: E402

if __name__ == '__main__':
    run(lambda ids: ids, per_type=3, count=16, heaps_every=4, seed=4809, kinds=(9,))
