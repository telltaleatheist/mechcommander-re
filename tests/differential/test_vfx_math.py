"""vfx.lib's fixed-point helpers (VFX_Cos_Sin, VFX_fixed_mul, VFX_point_transform) against the original x86
(docs/vfx.md, "Rotation and the math").

    .venv/bin/python tests/differential/test_vfx_math.py [random calls]

- VFX_Cos_Sin: every angle from -10 turns to +10 turns in tenths of a degree (so the whole table, every quarter and
  every wrap), then random 32-bit angles and the extremes; both results and the return.
- VFX_fixed_mul: random pairs from every class (0, 1.0, small, around 16.16 one, up to the 32-bit edges, both signs).
- VFX_point_transform: random points, origins, angles and scales (0, 1.0, negative, fractions, large), including
  offsets past 32,767 pixels, which wrap; both coordinates and the return.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import finish  # noqa: E402
from vfx import I32, P, Vfx, s32  # noqa: E402

COS_SIN, FIXED_MUL, POINT_TRANSFORM = 0x007712e3, 0x0077139b, 0x007713c1
SIGNATURES = {
    'probe_vfx_cos_sin': ([I32, ctypes.POINTER(I32)], I32),
    'probe_vfx_fixed_mul': ([I32, I32, ctypes.POINTER(I32)], I32),
    'probe_vfx_point_transform': ([P, P, P, I32, I32, I32], I32),
}


def fail(what):
    finish(False, f'FAIL: {what}')


def number(r):
    """A 32-bit value from every class."""
    k = r.randrange(8)
    if k == 0:
        return r.choice((0, 1, -1, 0x10000, -0x10000, 0x7fffffff, -0x80000000, 0x8000, -0x8000))
    if k == 1:
        return r.randint(-0x100, 0x100)
    if k == 2:
        return r.randint(-0x20000, 0x20000)
    if k == 3:
        return r.randint(-0x1000000, 0x1000000)
    return s32(r.randrange(1 << 32))


def main():
    calls = int(sys.argv[1]) if len(sys.argv) > 1 else 300_000
    v = Vfx(room=0x100)
    o, p = v.o, v.probe
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    r = random.Random(34)
    oout = o.alloc(16)
    out = (I32 * 2)()

    # VFX_Cos_Sin.
    angles = list(range(-36000, 36001)) + [number(r) for _ in range(calls // 10)]
    angles += [0x7fffffff, -0x80000000, 3600 * 596523, -3600 * 596523, 7200, -7200]
    for a in angles:
        x = v.call(COS_SIN, a, oout, oout + 4)
        oc, os_ = struct.unpack('<ii', o.read(oout, 8))
        y = p.probe_vfx_cos_sin(a, out)
        if (x, oc, os_) != (y, out[0], out[1]):
            fail(f'VFX_Cos_Sin({a}): original {x} cos {oc} sin {os_}, port {y} cos {out[0]} sin {out[1]}')

    # VFX_fixed_mul.
    for _ in range(calls):
        a, b = number(r), number(r)
        x = v.call(FIXED_MUL, a, b, oout)
        ox = struct.unpack('<i', o.read(oout, 4))[0]
        y = p.probe_vfx_fixed_mul(a, b, out)
        if (x, ox) != (y, out[0]):
            fail(f'VFX_fixed_mul({a:#x}, {b:#x}): original {x:#x} ({ox:#x}), port {y:#x} ({out[0]:#x})')

    # VFX_point_transform.
    opts = o.alloc(24)
    for k in range(calls):
        near = r.random() < 0.6
        pt = [r.randint(-2000, 2000) if near else number(r) for _ in range(4)]  # in x, y; origin x, y
        angle = r.choice((0, 900, 1800, 2700, 3600, r.randint(-3600, 7200), number(r)))
        scales = [r.choice((0x10000, 0x8000, 0x20000, 0, -0x10000, r.randint(-0x40000, 0x40000), number(r)))
                  for _ in range(2)]
        o.write(opts, struct.pack('<6i', pt[0], pt[1], 0, 0, pt[2], pt[3]))
        x = v.call(POINT_TRANSFORM, opts, opts + 8, opts + 16, angle, *scales)
        ox = struct.unpack('<ii', o.read(opts + 8, 8))
        pin = (I32 * 2)(pt[0], pt[1])
        porigin = (I32 * 2)(pt[2], pt[3])
        pout = (I32 * 2)()
        y = p.probe_vfx_point_transform(pin, pout, porigin, angle, *scales)
        if (x, *ox) != (y, pout[0], pout[1]):
            fail(f'VFX_point_transform(({pt[0]}, {pt[1]}) about ({pt[2]}, {pt[3]}), angle {angle}, scales '
                 f'{scales}): original {ox} ({x}), port {tuple(pout)} ({y})')
    finish(True, f'ok: VFX_Cos_Sin on {len(angles):,} angles (every tenth of a degree over 20 turns), '
                 f'{calls:,} VFX_fixed_mul and {calls:,} VFX_point_transform calls the same as the original')


if __name__ == '__main__':
    main()
