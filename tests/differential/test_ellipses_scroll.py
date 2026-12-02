"""Ellipses (VFX_ellipse_draw, VFX_ellipse_fill, AG_ellipse_draw, AG_ellipse_fill), VFX_pane_scroll and
VFX_line_to_pane against the original x86, pixel for pixel (docs/vfx.md, "Ellipses" and "Scrolling").

    .venv/bin/python tests/differential/test_ellipses_scroll.py [draws]

Each draw goes into a window of random pixels through a random pane (inside, across every edge, past the window,
inside out, of no size), and the whole window and the result are compared after it:
- ellipses: centers inside and around the pane, radii 0 (the line instead), 1, small, both signs, up to a few
  thousand, and lopsided ones; colors 0 to 279; AlphaTable and SpecialColor set the same on both sides and random,
  so the AG copies' special colors draw through the table (AG_ellipse_fill in a pane inside out faults the
  original, whose span count runs through 2^32; FIX (A): the port draws no span there);
- VFX_pane_scroll: moves of 0, small, up to the pane's size and past it, both signs, the 32-bit extremes; mode 0
  with a color, with NO_COLOR and with any number (the wipe takes its low byte), mode 1 with a buffer (compared
  too) and with none (the size);
- VFX_line_to_pane: rows inside and outside the pane, counts from -5 to past the window's width (a count of 0 or
  less that reaches the copy faults the original, which copies through 2^32 bytes; FIX (A): the port copies
  nothing, checked on its side alone).
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import finish  # noqa: E402
from unicorn import UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402
from vfx import I32, P, Vfx, first_difference  # noqa: E402

ELLIPSES = (0x0076fe90, 0x007701d1, 0x006b6580, 0x006b6970)
NAMES = ('VFX_ellipse_draw', 'VFX_ellipse_fill', 'AG_ellipse_draw', 'AG_ellipse_fill')
PANE_SCROLL, LINE_TO_PANE = 0x0076fc93, 0x00771685
ALPHA_TABLE, SPECIAL_COLOR, ALPHA_COLORS = 0x007f09d0, 0x008021d0, 0x118
SIGNATURES = {
    'probe_vfx_ellipse': ([I32] * 7, I32),
    'probe_special_color_set': ([P], None),
    'probe_alpha_table_set': ([P], None),
    'probe_vfx_pane_scroll': ([I32, I32, I32, I32, P, I32], I32),
    'probe_vfx_line_to_pane': ([I32, I32, P, I32], I32),
}


def fail(what):
    finish(False, f'FAIL: {what}')


def main():
    draws = int(sys.argv[1]) if len(sys.argv) > 1 else 20_000
    v = Vfx(room=0x80000)
    o, p = v.o, v.probe
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    r = random.Random(35)
    counts = {n: 0 for n in NAMES + ('VFX_pane_scroll', 'VFX_line_to_pane', 'copies of nothing',
                                            'spans of nothing')}
    obuf = o.alloc(0x80000)
    pbuf = ctypes.create_string_buffer(0x80000)
    osrc = o.alloc(0x1000)

    def tables():
        alpha = bytes(r.randrange(256) for _ in range(ALPHA_COLORS * 256))
        special = bytes(r.choice((0, 0, 1, 1, 2)) for _ in range(ALPHA_COLORS))
        o.write(ALPHA_TABLE, alpha)
        o.write(SPECIAL_COLOR, special)
        p.probe_alpha_table_set(alpha)
        p.probe_special_color_set(special)

    def setup():
        width, height = r.choice(((r.randint(1, 300), r.randint(1, 200)), (r.randint(1, 12), r.randint(1, 12)),
                                  (640, 200)))
        v.window(0, width, height)
        k = r.randrange(10)
        if k < 4:
            pane = (0, 0, width - 1, height - 1)
        elif k < 9:
            x0, y0 = r.randint(-40, width + 5), r.randint(-40, height + 5)
            pane = (x0, y0, x0 + r.randint(-3, width + 40), y0 + r.randint(-3, height + 40))
        else:  # of no size, or inside out
            x0, y0 = r.randint(0, width), r.randint(0, height)
            pane = (x0, y0, x0 - r.randint(1, 5), y0 + r.randint(-5, 5))
        v.pane(0, 0, *pane)
        v.fill(0, bytes(r.randrange(256) for _ in range(width * height)))
        return width, height, pane

    def check(what, width, x, y):
        a, b = v.buffers(0)
        if x != y:
            fail(f'{what}: returned {x} on the original, {y} on the port')
        if a != b:
            fail(f'{what}: {first_difference(a, b, width)}')

    tables()
    for k in range(draws):
        if k % 2000 == 1999:
            tables()
        width, height, pane = setup()
        kind = r.randrange(10)
        if kind < 6:  # an ellipse
            which = r.randrange(4)
            cx, cy = r.randint(-60, width + 60), r.randint(-60, height + 60)
            radius = lambda: r.choice((0, 1, -1, r.randint(-30, 30), r.randint(-300, 300), r.randint(1, 3000)))
            a, b = radius(), radius()
            if r.random() < 0.1:  # lopsided
                a, b = r.randint(1, 3), r.randint(500, 3000)
                if r.random() < 0.5:
                    a, b = b, a
            color = r.choice((r.randrange(256), r.randrange(ALPHA_COLORS)))
            y = p.probe_vfx_ellipse(which, 0, cx, cy, a, b, color)
            try:
                x = v.call(ELLIPSES[which], v.panes[0], cx, cy, a, b, color, count=400_000_000)
            except UcError:
                # AG_ellipse_fill clips to the pane cut to the window without checking it: inside out, a span's
                # count goes below 1 and the original's loop runs through 2^32 (FIX (A): the port draws no span).
                eip = o.uc.reg_read(UC_X86_REG_EIP)
                x1, y1 = min(pane[2], width - 1), min(pane[3], height - 1)
                if not (which == 3 and 0x006b6b5a <= eip < 0x006b6ccc and x1 < max(pane[0], 0)):
                    fail(f'{NAMES[which]} ({cx}, {cy}) radii {a}, {b} in {pane}: the original faulted at {eip:#x}')
                counts['spans of nothing'] += 1
                continue
            if which >= 2:
                x = y = 0
            elif (a == 0 or b == 0) and y not in (-1, -2, 2):
                x = y  # a straight line drawn: the original's VFX_line_draw returns what was on its stack (vfx.md)
            check(f'{NAMES[which]} ({cx}, {cy}) radii {a}, {b}, color {color} in {pane} of {width}x{height}',
                  width, x, y)
            counts[NAMES[which]] += 1
        elif kind < 8:  # a scroll
            w = pane[2] + 1 - pane[0]
            h = pane[3] + 1 - pane[1]
            move = lambda n: r.choice((0, r.randint(-3, 3), r.randint(-max(1, n), max(1, n)),
                                       r.choice((-1, 1)) * (abs(n) + r.choice((0, 0, 1, 2))),
                                       r.choice((0x7fffffff, -0x80000000))))
            dx, dy = move(w), move(h)
            mode = r.choice((0, 0, 1, 1, 2))
            color = r.choice((r.randrange(256), -1, r.randrange(1 << 32) - (1 << 31)))
            use_buffer = mode == 1 and r.random() < 0.9 and 0 < w * h <= 0x80000 and w > 0 and h > 0
            # The buffer: the same on both sides throughout (a pane past the window keeps what's in it there).
            junk = r.randbytes(min(0x80000, max(0x100, w * h if w > 0 and h > 0 else 0)))
            o.write(obuf, junk)
            ctypes.memmove(pbuf, junk, len(junk))
            parm = (obuf if use_buffer else 0) if mode == 1 else color
            x = v.call(PANE_SCROLL, v.panes[0], dx, dy, mode, parm)
            y = p.probe_vfx_pane_scroll(0, dx, dy, mode, pbuf if use_buffer else None, color)
            what = f'VFX_pane_scroll({dx}, {dy}, mode {mode}, {"a buffer" if use_buffer else parm}) in {pane} of {width}x{height}'
            check(what, width, x, y)
            if use_buffer and o.read(obuf, w * h) != pbuf.raw[:w * h]:
                fail(f'{what}: the buffer differs')
            counts['VFX_pane_scroll'] += 1
        else:  # a row
            row = r.randint(-5, height + 5)
            count = r.choice((r.randint(-5, 5), r.randint(0, width + 50)))
            src = bytes(r.randrange(256) for _ in range(0x1000))
            o.write(osrc, src)
            before = v.buffers(0)[1]
            psrc = ctypes.create_string_buffer(src, len(src))
            y = p.probe_vfx_line_to_pane(0, row, ctypes.byref(psrc, 0x800), count)
            try:
                x = v.call(LINE_TO_PANE, v.panes[0], row, osrc + 0x800, count)
            except UcError:
                # A count of 0 or less that reaches the copy: the original copies through 2^32 bytes (FIX (A):
                # the port copies nothing).
                eip = o.uc.reg_read(UC_X86_REG_EIP)
                if not (count <= 0 and 0x00771779 <= eip < 0x00771782):
                    fail(f'VFX_line_to_pane(row {row}, {count}): the original faulted at {eip:#x}')
                if y != 0 or v.buffers(0)[1] != before:
                    fail(f'VFX_line_to_pane(row {row}, {count}): the port copied something')
                counts['copies of nothing'] += 1
                continue
            if x >= 0:  # the original returns the row's address; the port 0 (nothing reads it)
                x = 0
            check(f'VFX_line_to_pane(row {row}, {count}) in {pane} of {width}x{height}', width, x, y)
            counts['VFX_line_to_pane'] += 1
    done = ', '.join(f'{n} {c:,}' for n, c in counts.items())
    finish(True, f'ok: {draws:,} draws the same as the original ({done})')


if __name__ == '__main__':
    main()
