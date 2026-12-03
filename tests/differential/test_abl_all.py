"""Every ABL script on the disc compiled on both sides: test_abl.py's test over all 108 missions (their libraries,
script and warriors' brains, as the game loads each) and the scripts no mission names. docs/abl.md.

    .venv/bin/python tests/differential/test_abl_all.py [count]

`count` takes only the first sessions.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from test_abl import run  # noqa: E402

if __name__ == '__main__':
    run(True)
