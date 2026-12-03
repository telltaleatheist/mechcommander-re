"""Every ABL module on the disc run on both sides: test_abl_run.py's test over all 108 missions and the scripts
no mission names, 60 ticks each. docs/abl.md.

    .venv/bin/python tests/differential/test_abl_run_all.py [ticks] [count]
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from test_abl_run import run  # noqa: E402

if __name__ == '__main__':
    run(True)
