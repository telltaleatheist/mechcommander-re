"""The ground vehicles' appearances drawn against the original (test_appearance_render.py's way, docs/appearance.md,
"GV appearances"): every ground vehicle appearance id the objects name (vehicles, train cars, turrets, the camera
drone), each made for objects of the four classes that make one, stepped and drawn frame after frame.

    .venv/bin/python tests/differential/test_gv_render.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from test_appearance_render import run  # noqa: E402

if __name__ == '__main__':
    run(lambda ids: ids, per_type=3, count=12, heaps_every=4, seed=4805, kinds=(5,))
