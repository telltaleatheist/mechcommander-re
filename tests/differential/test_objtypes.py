"""The object types against the original (objtypes.py, docs/objects.md), quick: the first four packets of each kind
in OBJECT2.PAK, the heaps compared every eight types. test_objtypes_all.py loads every packet.

    .venv/bin/python tests/differential/test_objtypes.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from objtypes import run  # noqa: E402


def pick(ids, kinds):
    out, seen = [], {}
    for i in ids:
        if seen.get(kinds[i], 0) < 4:
            seen[kinds[i]] = seen.get(kinds[i], 0) + 1
            out.append(i)
    return out


if __name__ == '__main__':
    run(pick, 8)
