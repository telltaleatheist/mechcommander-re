"""test_shape_transform.py on every shape table, not the first 3,000 (about 30 minutes): docs/vfx.md.

    .venv/bin/python tests/differential/test_shape_transform_all.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_shape_transform  # noqa: E402

if __name__ == '__main__':
    test_shape_transform.main(limit=0)
