"""The mech appearances run and drawn against the original (test_appearance_render.py, docs/appearance.md, "Mech
appearances"): every mech appearance id, a couple of appearances of each, stepped through the gestures and states
(goals, jumps, falls, getting up, the gun raised and lowered, paths, single steps by the keys) at every facing over
many frames, with their shadows; the object's frame, turns, status and pilot compared after each update.

    .venv/bin/python tests/differential/test_mech_render.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from test_appearance_render import run  # noqa: E402

if __name__ == '__main__':
    run(lambda ids: ids, per_type=2, count=60, heaps_every=8, seed=5201, kinds=(1,))
