"""MechWarrior::getAttackers (0x006a3100) and getAttackerInfo (0x006a30c0) (docs/pilots.md), against the original x86: a pilot's
list of attackers (+0x128, an id and the time it last attacked), its count (+0x2b8), scenarioTime and the seconds asked, with
the times below, at and above the cut, NaN, and the ids asked present and absent; the count and the ids written, and the
record's place.

    .venv/bin/python tests/differential/test_attackers.py
"""
import ctypes
import math
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import Original, finish, load_probe  # noqa: E402
from terrain import f32, bits  # noqa: E402

GET_ATTACKERS, GET_INFO, SCENARIO_TIME = 0x006a3100, 0x006a30c0, 0x007f09c4
PILOT_SIZE, LIST, COUNT = 0x1e5c, 0x128, 0x2b8
NAN = struct.unpack('<f', struct.pack('<I', 0x7fc00000))[0]


def main():
    rng = random.Random(225)
    o = Original()
    probe = load_probe()
    probe.probe_mw_attackers.argtypes = [ctypes.POINTER(ctypes.c_uint32), ctypes.c_int32, ctypes.c_float, ctypes.c_float,
                                         ctypes.POINTER(ctypes.c_uint32), ctypes.c_uint32, ctypes.POINTER(ctypes.c_int32)]
    probe.probe_mw_attackers.restype = ctypes.c_int32
    pilot, out_list = o.alloc(PILOT_SIZE), o.alloc(0x400)
    cases = 0
    for _ in range(3000):
        now = f32(rng.choice((0.0, 1.0, rng.uniform(0, 600), rng.uniform(-50, 50))))
        seconds = f32(rng.choice((0.0, 5.0, rng.uniform(0, 300), rng.uniform(-20, 20), NAN)))
        count = rng.choice((0, 0, 1, 3, 10, 50, rng.randrange(0, 51)))
        cut = f32(float(now) - float(seconds))
        ids, times = [], []
        for _ in range(50):
            ids.append(rng.randrange(1, 0x1000) if rng.random() < 0.9 else rng.choice((0, 0xffffffff, 0x200)))
            times.append(f32(rng.choice((cut, cut, f32(cut - 1e-3), f32(cut + 1e-3), rng.uniform(-100, 700), NAN, 0.0))))
        words = []
        for k in range(50):
            words += [ids[k], bits(times[k])]
        ask = rng.choice((ids[rng.randrange(50)], ids[0], rng.randrange(0, 0x1000), 0xdeadbeef))
        o.write(pilot, bytes(PILOT_SIZE))
        o.write(pilot + LIST, struct.pack('<100I', *words))
        o.u32(pilot + COUNT, count)
        o.u32(SCENARIO_TIME, bits(now))
        o.write(out_list, bytes(0x400))
        n = o.call(GET_ATTACKERS, ecx=pilot, stack_args=(out_list, bits(seconds)))
        got = list(struct.unpack('<50I', o.read(out_list, 200)))[:n] if 0 <= n <= 50 else None
        at = o.call(GET_INFO, ecx=pilot, stack_args=(ask,))
        index = -1 if at == 0 else (at - (pilot + LIST)) // 8
        port_out = (ctypes.c_uint32 * 64)()
        port_index = ctypes.c_int32()
        m = probe.probe_mw_attackers((ctypes.c_uint32 * 100)(*words), count, now, seconds, port_out, ask,
                                     ctypes.byref(port_index))
        # (a count past 50 isn't asked: the port's FIX (A))
        if (n, got, index) != (m, list(port_out)[:m], port_index.value):
            finish(False, f'FAIL: case {cases}: count {count} now {now} seconds {seconds} ask {ask:#x}: original '
                          f'{n} {got} at {index}, port {m} {list(port_out)[:m]} at {port_index.value}')
        cases += 1
    finish(True, f'OK: {cases} lists, getAttackers and getAttackerInfo, against the original')


if __name__ == '__main__':
    main()
