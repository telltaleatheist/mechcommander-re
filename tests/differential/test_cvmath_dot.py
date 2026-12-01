"""vector_3d's dot product, operator| (0x00658270, lib\\cvmath.h), against the original x86.

    .venv/bin/python tests/differential/test_cvmath_dot.py [cases]

Random vectors: ordinary values, wide exponents, values that nearly cancel, zeros of both signs, and the
single-precision extremes (no infinities or NaNs). Compared: the whole value the original leaves in ST(0), exactly,
with the port's double. Counted: the cases where the sum done in single precision (float, as the C++ reads) would
have differed, so a port that rounds too early is seen to fail.
"""
import ctypes
import math
import random
import struct
import sys
from fractions import Fraction
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import Original, finish, load_probe  # noqa: E402

DOT = 0x00658270
F3 = ctypes.c_float * 3


def f32(x):
    """x rounded to single precision, as a C cast does (past the largest float: infinity)."""
    try:
        return struct.unpack('<f', struct.pack('<f', x))[0]
    except OverflowError:
        return math.copysign(math.inf, x)


def random_float(r):
    kind = r.random()
    if kind < 0.5:
        return f32(r.uniform(-1000, 1000))
    if kind < 0.8:
        return f32(r.choice((-1, 1)) * r.random() * 2.0 ** r.randint(-60, 60))
    return f32(r.choice((0.0, -0.0, 1.0, -1.0, 3.4028234663852886e38, 1.1754943508222875e-38, 1.401298464324817e-45)))


def single_sum(a, b):
    """The same sum rounded to float at each step: what the port must not do."""
    s = f32(f32(a[2] * b[2]) + f32(a[1] * b[1]))
    return f32(s + f32(a[0] * b[0]))


def main():
    probe = load_probe()
    probe.probe_cvmath_dot.argtypes = [ctypes.POINTER(ctypes.c_float), ctypes.POINTER(ctypes.c_float)]
    probe.probe_cvmath_dot.restype = ctypes.c_double
    count = int(sys.argv[1]) if len(sys.argv) > 1 else 20000
    o = Original()
    differs_single = 0
    for seed in range(count):
        r = random.Random(seed)
        a = [random_float(r) for _ in range(3)]
        b = [random_float(r) for _ in range(3)]
        if r.random() < 0.2:  # nearly cancelling: b against a's terms
            b = [f32(-a[1]), f32(a[0]), f32(r.uniform(-1, 1))]
        pa, pb = o.floats(a), o.floats(b)
        o.call(DOT, stack_args=(pa, pb))
        orig = o.st0()
        port = probe.probe_cvmath_dot(F3(*a), F3(*b))
        if Fraction(port) != orig:
            finish(False, f'FAIL: seed {seed}, a {a}, b {b}: original {float(orig)!r}, port {port!r}')
        if f32(port) != single_sum(a, b):
            differs_single += 1
        o.heap_next -= 32  # the two vectors' memory, reused
    finish(True, f'ok: {count} cases as the original, exactly ({differs_single} where a single-precision sum would '
                 f'differ)')


if __name__ == '__main__':
    main()
