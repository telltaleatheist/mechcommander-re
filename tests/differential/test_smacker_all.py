"""test_smacker.py over every movie on the disc (102, 16,455 frames): docs/movies.md, "Tests"."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from test_smacker import main  # noqa: E402

if __name__ == '__main__':
    main(every=True)
