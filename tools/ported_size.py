"""How much of the original's code was ported between two commits, in KB: the byte sizes (docs/symbols.csv, at
<head>) of every function whose address line ("MCX.EXE 2.99.7.2601 @ 0x...") is in src/ at <head> and not at
<base>, summed, divided by 1024, to one decimal. Dispatch's measured size for a story (unit "KB ported").

    python3 tools/ported_size.py origin/main dev1/mc1-53
"""
import csv
import io
import re
import subprocess
import sys

LINE = re.compile(r'MCX\.EXE 2\.99\.7\.2601 @ (0x[0-9a-fA-F]{8})')


def git(*args):
    return subprocess.run(['git', *args], capture_output=True, text=True, check=False).stdout


def addresses(rev):
    """Every address named by an address line under src/ at rev."""
    out = git('grep', '-h', '-o', '-E', r'MCX\.EXE 2\.99\.7\.2601 @ 0x[0-9a-fA-F]{8}', rev, '--', 'src/')
    return {int(m.group(1), 16) for m in LINE.finditer(out)}


def sizes(rev):
    """Each address's byte size from docs/symbols.csv at rev."""
    out = {}
    for row in csv.DictReader(io.StringIO(git('show', f'{rev}:docs/symbols.csv'))):
        try:
            out[int(row['address'], 16)] = int(row['bytes'] or 0)
        except ValueError:
            continue
    return out


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    base, head = sys.argv[1:]
    for rev in (base, head):
        if subprocess.run(['git', 'rev-parse', '--verify', '-q', rev], capture_output=True).returncode != 0:
            raise SystemExit(f'ported_size.py: no such commit: {rev}')
    table = sizes(head)
    new = addresses(head) - addresses(base)
    print(f'{sum(table.get(a, 0) for a in new) / 1024:.1f}')


if __name__ == '__main__':
    main()
