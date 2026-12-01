"""The x87 precision the game runs at, measured on the exe's own runtime code (docs/testing.md, The FPU).

    .venv/bin/python tests/differential/test_fpu_default.py

From the power-on control word (0x037f: 64-bit precision), the runtime's __setdefaultprecision (0x00763da1, called
at startup by __fpmath) and __fpreset (0x0076a3f8: fninit, then __setdefaultprecision) each leave 0x027f: 53-bit
precision, round to nearest, every exception masked. The default in original.py (MCG_X87 unset) must be that word.

Compared: the control word's defined fields (0x0f3f: exception masks, precision, rounding). The runtime's
_control87 loads 0x023f, without the reserved bit 6; a real x87 reads that bit back as 1 (0x027f), and Unicorn
keeps what was loaded.
"""
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import CW, Original, finish  # noqa: E402

SETDEFAULTPRECISION = 0x00763da1
FPRESET = 0x0076a3f8


def main():
    os.environ.pop('MCG_X87', None)
    o = Original()
    got = {'harness default': o.fpcw}
    for name, addr in (('__setdefaultprecision', SETDEFAULTPRECISION), ('__fpreset', FPRESET)):
        o.fpu_control(CW['64'])  # power-on
        o.call(addr)
        got[name] = o.fpcw
    ok = all(v & 0x0f3f == 0x027f & 0x0f3f for v in got.values())
    finish(ok, ('ok: ' if ok else 'FAIL: ') + ', '.join(f'{k} {v:#06x}' for k, v in got.items()) +
           ' (0x027f: 53-bit, round to nearest)')


if __name__ == '__main__':
    main()
