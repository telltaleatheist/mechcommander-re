"""The appearance types against the original (appearance.py, docs/appearance.md), quick: the first three ids of
each class, every 30 degrees, a small shape heap (so the least recently used frames are let go), the heaps compared
every 4 types. test_appearance_all.py is every id.

    .venv/bin/python tests/differential/test_appearance.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from appearance import run  # noqa: E402


def pick(ids):
    out, seen = [], {}
    for i in ids:
        if seen.get(i >> 24, 0) < 3:
            seen[i >> 24] = seen.get(i >> 24, 0) + 1
            out.append(i)
    return out


if __name__ == '__main__':
    run(pick, 30, 0x180000, 0x100000, 524287, 40, 4)
