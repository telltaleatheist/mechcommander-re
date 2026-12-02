"""test_sprites.py on every shape table, not a sample of them (about 30 minutes): docs/sprites.md.

    .venv/bin/python tests/differential/test_sprites_all.py [count]
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_sprites  # noqa: E402

if __name__ == '__main__':
    test_sprites.main(every=1)
