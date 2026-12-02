"""The palette editor's functions (Color\\Color.cpp: never called, preserved) on both sides, against the original x86:
each of the game's two palette FITs loaded, then random adds and removes of fade tables and extra palettes, and the
four saves. Each side saves into a folder of its own (palettePath "o\\" and "p\\", in a scratch folder), with and
without an old file there to back up; the results and every file written must match. After an add or a remove, the
entries the original defines must match; the ones it leaves as the heap gave them (docs/vfx.md) are then set to
the same bytes on both sides. A remove of an entry that isn't there must change nothing in the port (FIX (A)).

    .venv/bin/python tests/differential/test_palette_editor.py [steps]
"""
import ctypes
import os
import random
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import scratch  # noqa: E402
from original import finish  # noqa: E402
from test_color import PALETTE_PATH, Test  # noqa: E402

OPS = {19: 0x006b34a0, 20: 0x006b3730, 21: 0x006b39d0, 22: 0x006b3cf0, 23: 0x006b3be0, 24: 0x006b3c50,
       25: 0x006b3d90, 26: 0x006b3e00}
NAMES = {19: 'savePalette', 20: 'saveBWPalette', 21: 'saveExtractPalette', 22: 'saveFadePalettes',
         23: 'addFadePalette', 24: 'removeFadePalette', 25: 'addExtractPalette', 26: 'removeExtractPalette'}
FADE, EXTRACT = 5, 3  # the buffers' numbers (Test.buffers, probe_palette_buffer)
SIZE = {FADE: 0x100, EXTRACT: 0x304}


def tree(d):
    return {f.name: f.read_bytes() for f in sorted(d.iterdir())}


def main():
    steps = int(sys.argv[1]) if len(sys.argv) > 1 else 400
    t = Test()
    o, p = t.o, t.p
    rng = random.Random(32)
    counts = {}
    files = 0
    for name in ('palette', 'palettex'):
        t.set_path('data\\palette\\')
        t.new()
        if t.init(name) != 0:
            finish(False, f'FAIL: init({name!r}) failed on both sides')
        t.check(f'{name}: loaded', which=range(8), ranges=True)
        work = scratch(f'palette-editor-{name}')
        (work / 'o').mkdir()
        (work / 'p').mkdir()
        o.write(PALETTE_PATH, b'o\\\0')
        p.probe_palette_set_path(b'p\\')
        for step in range(steps):
            op = rng.choice((19, 20, 21, 22, 23, 23, 24, 24, 24, 25, 25, 26, 26, 26))
            buf = FADE if op in (23, 24) else EXTRACT
            n = t.fields()[0][36 if buf == FADE else 33]
            which = 0
            if op in (24, 26):
                if n < 2:
                    continue
                which = rng.randrange(n)
            if op in (19, 20, 21, 22) and rng.random() < 0.5:
                # An old file to back up (the same bytes on both sides), or none.
                for side in 'op':
                    for f in (work / side).iterdir():
                        f.unlink()
            what = f'{name} step {step}: {NAMES[op]}({which}) with {n}'
            before = o.read(t.buffers()[buf][0], n * SIZE[buf]) if n else b''
            r = t.b.call(OPS[op], ecx=t.pal, args=(which,) if op in (24, 26) else ())
            r = r if op <= 22 else 0
            c = p.probe_palette_op(t.ppal, op, which, 0, 0.0, 0, b'\0', None)
            counts[NAMES[op]] = counts.get(NAMES[op], 0) + 1
            if r != c:
                finish(False, f'FAIL: {what}: original {r}, port {c}')
            if op <= 22:
                a, b = tree(work / 'o'), tree(work / 'p')
                if a != b:
                    diff = sorted(k for k in set(a) | set(b) if a.get(k) != b.get(k))
                    finish(False, f'FAIL: {what}: files differ: {diff} (original {sorted(a)}, port {sorted(b)})')
                files += len(a)
            else:
                m = n + 1 if op in (23, 25) else n - 1
                defined = n if op in (23, 25) else max(which, n - 1 - which)
                addr = t.buffers()[buf][0]
                x = o.read(addr, defined * SIZE[buf])
                y = ctypes.string_at(p.probe_palette_buffer(t.ppal, buf), defined * SIZE[buf])
                if x != y or x != before[:len(x)]:
                    finish(False, f'FAIL: {what}: the {defined} entries kept differ')
                tail = bytes(rng.randrange(256) for _ in range((m - defined) * SIZE[buf]))
                o.write(addr + len(x), tail)
                ctypes.memmove(p.probe_palette_buffer(t.ppal, buf) + len(x), tail, len(tail))
            t.check(what, which=(0, 1, 3, 5))
        # Removes of entries that aren't there: the port changes nothing (the original copies past its blocks).
        for op in (24, 26):
            buf = FADE if op == 24 else EXTRACT
            n = t.fields()[1][36 if buf == FADE else 33]
            data = ctypes.string_at(p.probe_palette_buffer(t.ppal, buf), n * SIZE[buf])
            for which in (-1, n, n + 5, -2 ** 31):
                p.probe_palette_op(t.ppal, op, which, 0, 0.0, 0, b'\0', None)
                after = t.fields()[1][36 if buf == FADE else 33]
                if after != n or ctypes.string_at(p.probe_palette_buffer(t.ppal, buf), n * SIZE[buf]) != data:
                    finish(False, f'FAIL: {name}: {NAMES[op]}({which}) with {n} changed the port')
        os.chdir(work.parent)
        shutil.rmtree(work, ignore_errors=True)
    done = ', '.join(f'{k} {v}' for k, v in sorted(counts.items()))
    finish(True, f'ok: the palette editor the same as the original on both palettes ({done}); {files} files '
                 f'written the same; removes outside the tables leave the port unchanged')


if __name__ == '__main__':
    main()
