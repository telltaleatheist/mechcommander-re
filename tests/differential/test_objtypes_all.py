"""The object types against the original (objtypes.py, docs/objects.md), whole: every packet of OBJECT2.PAK loaded
(kind 13 apart: the original crashes on it), the heaps compared every 50 types.

    .venv/bin/python tests/differential/test_objtypes_all.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from objtypes import run  # noqa: E402

if __name__ == '__main__':
    run(lambda ids, kinds: ids, 50)
