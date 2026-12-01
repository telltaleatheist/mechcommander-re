#!/usr/bin/env python3
"""The exe's full disassembly, with the debug information's names: a header line at every named address and the
name beside every address an instruction mentions. Uses Apple's objdump (Xcode) or llvm-objdump.

    python3 -I tools/analysis/disasm.py [exe] [out]     # default: game/disc/MCX.EXE -> analysis-output/mcx.asm
"""
import bisect
import re
import shutil
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import exeinfo  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]


def main():
    exe = Path(sys.argv[1]) if len(sys.argv) > 1 else exeinfo.DEFAULT_EXE
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / 'analysis-output' / 'mcx.asm'
    objdump = shutil.which('llvm-objdump') or shutil.which('objdump')
    if not objdump:
        raise SystemExit('needs objdump (Xcode) or llvm-objdump')
    x = exeinfo.Exe(exe)
    names = {}
    for va, kind, name, f, ln, lib, obj in exeinfo.symbol_table(x):
        if name:
            names.setdefault(va, name)
        elif kind == 'S':
            names.setdefault(va, f'static@{f.split(chr(92))[-1]}:{ln}')
    keys = sorted(names)
    lo, hi = x.imagebase + x.sections[0][1], x.imagebase + max(s[1] + s[2] for s in x.sections)

    def near(v):
        i = bisect.bisect_right(keys, v) - 1
        if i < 0:
            return None
        k = keys[i]
        return names[k] if k == v else f'{names[k]}+{v - k:#x}'

    def label(m):
        v = int(m.group(0), 16)
        n = near(v) if lo <= v < hi else None
        return f'{m.group(0)} <{n}>' if n else m.group(0)

    asm = subprocess.run([objdump, '-d', '--x86-asm-syntax=intel', '--no-show-raw-insn', str(exe)],
                         capture_output=True, text=True, check=True).stdout
    out.parent.mkdir(parents=True, exist_ok=True)
    n = 0
    with open(out, 'w') as f:
        for line in asm.splitlines():
            m = re.match(r'\s+([0-9a-f]+):', line)
            if m:
                a = int(m.group(1), 16)
                if a in names:
                    f.write(f'\n{a:08x} <{names[a]}>:\n')
                line = re.sub(r'0x[0-9a-f]{6,8}\b', label, re.sub(r' <\.text\+0x[0-9a-f]+>', '', line))
                n += 1
            f.write(line + '\n')
    print(f'{out}: {n} instructions')


if __name__ == '__main__':
    main()
