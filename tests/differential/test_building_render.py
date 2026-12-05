"""The building appearances drawn against the original (test_appearance_render.py, docs/appearance.md, "Building
appearances"): every building appearance id, a few appearances of each, damaged and drawn over many frames, with the
tile (+0x88, which here only setDamageLvl writes; a building's render sets it, test_buildings.py) as the original's heap block holds it and some put in both.

    .venv/bin/python tests/differential/test_building_render.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from test_appearance_render import run  # noqa: E402

if __name__ == '__main__':
    run(lambda ids: ids, per_type=3, count=16, heaps_every=4, seed=4807, kinds=(7,))
