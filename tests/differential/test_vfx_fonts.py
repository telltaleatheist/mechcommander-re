"""Every character of every bitmap font the game ships drawn by VFX_character_draw and VFX_string_draw (vfxa.asm) on
both sides, against the original x86, pixel for pixel (docs/fonts.md).

    .venv/bin/python tests/differential/test_vfx_fonts.py [draws]

The fonts: the 30 .FNT files in MISC.FST's data\\fonts\\ (read with the port's FastFile, checked against the
original by the FastFile tests). For each: VFX_font_height and VFX_character_width for each of its characters (all
256, or the first 140 in the fonts whose table is that long: past it the offsets are pixels); every character drawn
whole into a window of random bytes, plain and through a translation table with entries of 255
(left out); then `draws` (default 2,000) characters and 500 strings at random places in a small window, across and
past the edges of random panes (partly off the window, zero size, empty, and windows of no width or height), plain
and translated. Every result and the whole window are compared after each call.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import SIGNATURES as FF_SIGNATURES  # noqa: E402
from original import ROOT, finish  # noqa: E402
from vfx import I32, P, Vfx, first_difference  # noqa: E402
from winfiles import fst_entries  # noqa: E402

FONT_HEIGHT, CHARACTER_WIDTH, CHARACTER_DRAW, STRING_DRAW = 0x00771488, 0x0077149b, 0x007714bb, 0x0077164e
PAD = 0x10000  # zeros after each font on both sides
GRID = 1024    # the grid window's width
SMALL_W, SMALL_H = 48, 32

SIGNATURES = {
    'probe_vfx_font_height': ([P], I32),
    'probe_vfx_character_width': ([P, I32], I32),
    'probe_vfx_character_draw': ([I32, I32, I32, P, I32, P], I32),
    'probe_vfx_string_draw': ([I32, I32, I32, P, P, P], I32),
}


def fail(what):
    finish(False, f'FAIL: {what}')


def fonts(probe):
    """(name, bytes) for each .FNT in MISC.FST."""
    for name, (args, res) in FF_SIGNATURES.items():
        fn = getattr(probe, name)
        fn.argtypes, fn.restype = args, res
    path = next(p for p in (ROOT / 'game' / 'install').glob('*.[fF][sS][tT]') if p.name.upper() == 'MISC.FST')
    buf = ctypes.create_string_buffer(1 << 20)
    ff = probe.probe_ff_new()
    if probe.probe_ff_open(ff, str(path).encode()) != 0:
        fail('open MISC.FST')
    out = []
    for _, _, size, name in fst_entries(path):
        if name.upper().endswith('.FNT'):
            i = probe.probe_ff_openfast(ff, name.encode('latin-1'))
            n = probe.probe_ff_read(ff, i, buf, size)
            probe.probe_ff_closefast(ff, i)
            out.append((name.split('\\')[-1], buf.raw[:n]))
    probe.probe_ff_close(ff)
    return out


def main():
    draws = int(sys.argv[1]) if len(sys.argv) > 1 else 2000
    v = Vfx(room=GRID * 2048)
    o, p = v.o, v.probe
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    r = random.Random(29)
    ofont = o.alloc(0x40000 + PAD)
    oxlat = o.alloc(256)
    otext = o.alloc(64)
    found = fonts(p)
    if len(found) != 30:
        fail(f'{len(found)} fonts in MISC.FST, not 30')
    counts = dict(characters=0, strings=0, calls=0, clipped=0, pixels=0, short=0)

    def compare(what, a, c, window):
        counts['calls'] += 1
        if a != c:
            fail(f'{what}: original {a}, port {c}')
        x, y = v.buffers(window)
        if x != y:
            fail(f'{what}: {first_difference(x, y, SMALL_W if window else GRID)}')
        counts['pixels'] += len(x)

    for name, data in found:
        o.write(ofont, data + bytes(PAD))
        pfont = ctypes.create_string_buffer(data + bytes(PAD), len(data) + PAD)
        height = v.call(FONT_HEIGHT, ofont)
        if height != p.probe_vfx_font_height(pfont):
            fail(f'{name}: font_height')
        # A font of 140 offsets takes characters 140 on from its pixels: offsets anywhere, so only its own
        # characters are drawn (docs/fonts.md).
        count = min(256, struct.unpack_from('<i', data, 4)[0])
        counts['short'] += count < 256
        widths = []
        for ch in range(count):
            a, c = v.call(CHARACTER_WIDTH, ofont, ch), p.probe_vfx_character_width(pfont, ch)
            if a != c:
                fail(f'{name}: character_width({ch}): original {a}, port {c}')
            widths.append(a)
        if not 0 < height < 64 or not all(0 <= w < 64 for w in widths):
            fail(f'{name}: a height of {height} or widths {min(widths)} to {max(widths)}: not a font the grid fits')
        xlat = bytes(r.choice((255, r.randrange(256))) for _ in range(256))
        o.write(oxlat, xlat)
        pxlat = ctypes.create_string_buffer(xlat, 256)

        # Every character, whole, plain and translated, in rows on a window of random bytes.
        rows = 2 * ((256 * 66) // GRID + 1)
        v.window(0, GRID, rows * (height + 2))
        v.fill(0, bytes(r.randrange(256) for _ in range(GRID * rows * (height + 2))))
        v.pane(0, 0, 0, 0, GRID - 1, rows * (height + 2) - 1)
        x = y = 0
        for kind in (0, 1):
            for ch in range(count):
                if x + widths[ch] + 2 > GRID:
                    x, y = 0, y + height + 2
                a = v.call(CHARACTER_DRAW, v.panes[0], x + 1, y + 1, ofont, ch, oxlat if kind else 0)
                c = p.probe_vfx_character_draw(0, x + 1, y + 1, pfont, ch, pxlat if kind else None)
                if a != c:
                    fail(f'{name}: character_draw({ch}){" translated" if kind else ""}: original {a}, port {c}')
                x += widths[ch] + 2
                counts['characters'] += 1
            x, y = 0, y + height + 2
        compare(f'{name}: every character', 0, 0, 0)

        # Across the edges: random panes on a small window, characters and strings.
        def new_pane():
            k = r.randrange(10)
            if k == 0:  # a window of no width or height
                v.window(1, SMALL_W, SMALL_H, *r.choice(((-1, SMALL_H - 1), (SMALL_W - 1, -1), (-5, -5))))
            else:
                v.window(1, SMALL_W, SMALL_H)
            v.fill(1, bytes(r.randrange(256) for _ in range(SMALL_W * SMALL_H)))
            x0, y0 = r.randint(-20, SMALL_W + 5), r.randint(-20, SMALL_H + 5)
            if k == 1:  # empty: its far corner before its near one
                v.pane(1, 1, x0, y0, x0 - r.randint(1, 5), y0 + 3)
            elif k == 2:  # a single pixel
                v.pane(1, 1, x0, y0, x0, y0)
            else:
                v.pane(1, 1, x0, y0, x0 + r.randint(0, 70), y0 + r.randint(0, 50))

        new_pane()
        for i in range(draws + 500):
            if i % 25 == 0:
                new_pane()
            px, py = r.randint(-70, SMALL_W + 10), r.randint(-height - 30, SMALL_H + 10)
            translated = r.random() < 0.5
            ox, px_ = (oxlat, pxlat) if translated else (0, None)
            if i < draws:
                ch = r.randrange(count)
                a = v.call(CHARACTER_DRAW, v.panes[1], px, py, ofont, ch, ox)
                c = p.probe_vfx_character_draw(1, px, py, pfont, ch, px_)
                compare(f'{name}: character_draw({ch}) at ({px}, {py}){" translated" if translated else ""}', a, c, 1)
                counts['clipped'] += 1
            else:
                text = bytes(r.randrange(1, count) for _ in range(r.choice((0, r.randint(1, 12)))))
                # An empty string's terminator is drawn and the byte after it read (docs/fonts.md): both sides
                # have the same bytes there.
                tail = bytes(r.randrange(1, count) for _ in range(r.randint(0, 3))) + b'\0'
                o.write(otext, text + b'\0' + tail)
                ptext = ctypes.create_string_buffer(text + b'\0' + tail)
                a = v.call(STRING_DRAW, v.panes[1], px, py, ofont, otext, ox)
                c = p.probe_vfx_string_draw(1, px, py, pfont, ptext, px_)
                compare(f'{name}: string_draw({text!r}) at ({px}, {py}){" translated" if translated else ""}', a, c,
                        1)
                counts['strings'] += 1
    finish(True, f'ok: {len(found)} fonts ({counts["short"]} of 140 characters), {counts["characters"]:,} characters '
                 f'drawn whole, '
                 f'{counts["clipped"]:,} at the edges and {counts["strings"]:,} strings; {counts["calls"]:,} '
                 f'comparisons of {counts["pixels"]:,} pixels, the same as the original')


if __name__ == '__main__':
    main()
