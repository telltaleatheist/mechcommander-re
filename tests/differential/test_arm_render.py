"""The arm appearances (bullets', lasers', jets' and debris' looks) drawn against the original
(test_appearance_render.py, docs/appearance.md, "Arm appearances"): every arm appearance id the objects name, a few
appearances of each, some with an owner (a bullet's or a laser's, whose type number names the element), over many
frames.

    .venv/bin/python tests/differential/test_arm_render.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from test_appearance_render import run  # noqa: E402

if __name__ == '__main__':
    run(lambda ids: ids, per_type=3, count=16, heaps_every=4, seed=4806, kinds=(6,))
