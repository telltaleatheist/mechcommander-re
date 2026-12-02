"""The runtime's acos with the game's own _matherr (src/crt/acos.h), against the original x86.

    .venv/bin/python tests/differential/test_crt_acos.py

The original's _acos (0x007611e0) takes its argument on the x87 and returns there; out of range, its domain error
goes through the C runtime to the game's _matherr (0x0075a9a0), which the emulator runs as it is. Inputs: -1, 0, 1
and their neighbours a few units in the last place either way, values a hair past -1 and 1 as a dot product of two
unit vectors gives, the infinities, NaN, and random values in and past -1..1. Results compared to the bit.
"""
import ctypes
import math
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import Original, finish, load_probe  # noqa: E402

ACOS = 0x007611e0


def nudged(x, ulps):
    u = struct.unpack('<q', struct.pack('<d', x))[0]
    if x == 0.0:
        return struct.unpack('<d', struct.pack('<q', abs(ulps)))[0] * (1 if ulps > 0 else -1)
    return struct.unpack('<d', struct.pack('<q', u + ulps))[0]


def key(v):
    """A result as its bits, every NaN one key (the x87's and the platform's NaNs differ in sign and payload)."""
    return 'nan' if math.isnan(v) else struct.pack('<d', v).hex()


def main():
    probe = load_probe()
    probe.probe_crt_acos.argtypes, probe.probe_crt_acos.restype = [ctypes.c_double], ctypes.c_double
    o = Original()
    slot = o.alloc(8)
    # fld qword [slot]; call _acos; ret
    stub = o.code(b'\xdd\x05' + struct.pack('<I', slot) + b'\xe8' + struct.pack('<i', ACOS - (o.code_next + 11)) +
                  b'\xc3')
    rng = random.Random(7)
    inputs = [-1.0, 0.0, 1.0, -0.0, 0.5, -0.5, float('inf'), float('-inf'), float('nan'), 2.0, -2.0, 1e300, -1e300]
    for x in (-1.0, 1.0, 0.0, 0.5, -0.5):
        inputs += [nudged(x, k) for k in (-3, -2, -1, 1, 2, 3, 1000, -1000)]
    inputs += [-1.000000007918306, 1.000000007918306, -1.0000000001, 0.9999999999]
    inputs += [rng.uniform(-1, 1) for _ in range(5000)] + [rng.uniform(-1.001, 1.001) for _ in range(2000)]
    inputs += [math.cos(rng.uniform(0, math.pi)) for _ in range(2000)]
    bad = []
    for x in inputs:
        o.write(slot, struct.pack('<d', x))
        o.call(stub)
        orig = o.st0()
        orig = float(orig) if not isinstance(orig, float) else orig
        port = probe.probe_crt_acos(x)
        if key(port) != key(orig):
            bad.append((x, port, orig))
    finish(not bad, f'{len(inputs)} values: ' + ('the port matched the original' if not bad else
                                                 f'{len(bad)} differ, first acos({bad[0][0]!r}): port '
                                                 f'{bad[0][1]!r} original {bad[0][2]!r}'))


if __name__ == '__main__':
    main()
