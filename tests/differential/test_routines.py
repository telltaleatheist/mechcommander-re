"""memclear and memfill (lib\\routines.cpp) against the original x86, on both its paths (docs/heaps.md, Routines).

    .venv/bin/python tests/differential/test_routines.py

Every start from 0 to 7 bytes past an 8-byte boundary, lengths 0 to 70 and some long ones, with Processor set for
the MMX path (2) and for the plain one: the buffer and the bytes around it must be what the port writes, on both
paths. A negative length is the port's alone (the original writes on until it faults).
"""
import ctypes
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import Original, finish, load_probe  # noqa: E402

MEMCLEAR, MEMFILL = 0x0064d9e0, 0x0064da60
PROCESSOR = 0x007ab10c
MMX_FILL = b'\xff' * 8  # 0x0078e4f0, memfill's MMX path's 8 bytes
GUARD = 32


def fail(what):
    finish(False, f'FAIL: {what}')


def main():
    probe = load_probe()
    for name in ('probe_memclear', 'probe_memfill'):
        getattr(probe, name).argtypes = [ctypes.c_void_p, ctypes.c_int]
    o = Original()
    if o.read(0x0078e4f0, 8) != MMX_FILL:
        fail('the MMX fill constant is not where it was read')
    base = o.alloc(0x3000) + 0x100  # 8-byte aligned, as the port's buffer below
    pbuf = (ctypes.c_uint64 * 0x600)()
    pbase = ctypes.addressof(pbuf) + 0x100
    lengths = list(range(0, 71)) + [100, 255, 1000, 4097, 8191]
    count = 0
    for start in range(8):
        for length in lengths:
            for fn, port_fn, fill in ((MEMCLEAR, probe.probe_memclear, 0x00), (MEMFILL, probe.probe_memfill, 0xff)):
                before = bytes((i * 37 + 11) & 0xff for i in range(length + 2 * GUARD))
                ctypes.memmove(pbase + start - GUARD, before, len(before))
                port_fn(pbase + start, length)
                port = ctypes.string_at(pbase + start - GUARD, len(before))
                plain = before[:GUARD] + bytes([fill]) * length + before[GUARD + length:]
                if port != plain:
                    fail(f'port {"memclear" if fill == 0 else "memfill"}({start}, {length}) is not {fill:#x} bytes')
                for processor in (2, 1):
                    o.u32(PROCESSOR, processor)
                    o.write(base + start - GUARD, before)
                    o.call(fn, stack_args=(base + start, length))
                    got = o.read(base + start - GUARD, len(before))
                    want = port
                    if got != want:
                        what = f'{"memclear" if fill == 0 else "memfill"} at +{start}, {length} bytes, Processor ' \
                               f'{processor}'
                        fail(f'{what}: the original wrote {got[GUARD:GUARD + 24].hex()}, expected '
                             f'{want[GUARD:GUARD + 24].hex()}')
                    count += 1
    for port_fn in (probe.probe_memclear, probe.probe_memfill):
        ctypes.memset(pbase, 0x5a, 64)
        port_fn(pbase + 8, -5)
        if ctypes.string_at(pbase, 64) != b'\x5a' * 64:
            fail('a negative length wrote something')
    finish(True, f'ok: {count} clears and fills on both of the original\'s paths, the same as the port\'s')


if __name__ == '__main__':
    main()
