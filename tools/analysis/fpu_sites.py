"""Every place MCX.EXE could change the x87's control word, and which of them are real code.

    .venv/bin/python -I tools/analysis/fpu_sites.py [game/install/MCX.EXE]

Evidence for docs/testing.md, The FPU. Each named function (the exe's public symbols, exeinfo.py) is decoded from
its own start to the next name, and every fldcw, fninit, finit, frstor and fldenv in it is listed, with the calls to
the runtime's __controlfp, __control87, __fpreset and __setdefaultprecision. A hit is marked "jump table" when the
aligned dwords around it are addresses inside .text: a switch's table of targets that the decoder read as
instructions, not code that runs. Needs capstone (in .venv).
"""
import bisect
import struct
import sys
from pathlib import Path

from capstone import CS_ARCH_X86, CS_MODE_32, Cs

sys.path.insert(0, str(Path(__file__).resolve().parent))
from exeinfo import Exe  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
FPU = ('fldcw', 'fninit', 'finit', 'frstor', 'fldenv')
RUNTIME = ('__controlfp', '__control87', '__fpreset', '__setdefaultprecision')


def main():
    path = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'game' / 'install' / 'MCX.EXE'
    x = Exe(str(path))
    _, va, vsize, raw, rsize = next(s for s in x.sections if s[0] == '.text')
    tva, tend = x.imagebase + va, x.imagebase + va + vsize
    code = x.b[raw:raw + rsize]
    names = {a: n for a, s, n in x.cv_publics() if s == '.text'}
    by_name = {n: a for a, n in names.items()}
    runtime = {by_name[n]: n for n in RUNTIME if n in by_name}
    starts = sorted(names)
    md = Cs(CS_ARCH_X86, CS_MODE_32)

    def jump_table(addr):
        a0 = (addr - 8) & ~3
        words = [struct.unpack_from('<I', code, a0 - tva + 4 * k)[0] for k in range(6)]
        return sum(tva <= w < tend for w in words) >= 3

    for i, start in enumerate(starts):
        end = starts[i + 1] if i + 1 < len(starts) else tva + len(code)
        for ins in md.disasm(code[start - tva:end - tva], start):
            hit = None
            if ins.mnemonic in FPU:
                hit = f'{ins.mnemonic} {ins.op_str}'
            elif ins.mnemonic in ('call', 'jmp') and ins.op_str.startswith('0x') and int(ins.op_str, 16) in runtime:
                hit = f'{ins.mnemonic} {runtime[int(ins.op_str, 16)]}'
            if hit:
                where = 'runtime' if names[start].startswith(('__', '_fdiv', '_pow')) else 'game'
                kind = 'jump table' if jump_table(ins.address) else 'code'
                print(f'{ins.address:#010x}\t{where}\t{kind}\t{names[start]}\t{hit}')


if __name__ == '__main__':
    main()
