"""How close MCX.EXE's code is to MechCommander 2's released source, file by file (docs/mc2.md).

    python3 -I tools/analysis/mc2_match.py <MC2's Source folder> [exe] [--detail FILE.cpp]

For each source file the exe's debug information names that has a file of the same name in MC2's source:

- the exe's named functions in it, placed by the line-number tables (the address of a function's first line is in
  its own file's table, so a header's inline function emitted in another object still lands in the header);
- how many of them MC2 defines under the same qualified name, in that file or elsewhere;
- how many functions MC2's file has that the exe's doesn't;
- for the ones with the same name, whether the code is built the same way: of the named functions the exe's code calls (direct calls,
  from the disassembly), how many MC2's body of the same function also calls; a function counts as "same calls"
  when it has at least one and 80% or more of them are there;
- how many of the MC2 file's string literals (8 characters or more) are in the exe.

Prints a Markdown table, one row a file. --detail names one file and lists its functions both ways. Static
(file-local) functions have no public name in the exe and aren't counted. MC2's code isn't printed or copied: only
names, counts and its own paths. Needs capstone (in .venv).
"""
import os
import re
import struct
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from exeinfo import Exe  # noqa: E402

from capstone import CS_ARCH_X86, CS_MODE_32, Cs  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
CODE_EXT = ('.cpp', '.c', '.h', '.hpp')
KEYWORDS = {'if', 'while', 'for', 'switch', 'return', 'sizeof', 'catch', 'else', 'do', 'defined'}
OPERATORS = {'0': None, '1': None, '2': 'operator new', '3': 'operator delete', '4': 'operator=', '5': 'operator>>',
             '6': 'operator<<', '7': 'operator!', '8': 'operator==', '9': 'operator!=', 'A': 'operator[]',
             'C': 'operator->', 'D': 'operator*', 'E': 'operator++', 'F': 'operator--', 'G': 'operator-',
             'H': 'operator+', 'I': 'operator&', 'J': 'operator->*', 'K': 'operator/', 'L': 'operator%',
             'M': 'operator<', 'N': 'operator<=', 'O': 'operator>', 'P': 'operator>=', 'Q': 'operator,',
             'R': 'operator()', 'S': 'operator~', 'T': 'operator^', 'U': 'operator|', 'V': 'operator&&',
             'W': 'operator||', 'X': 'operator*=', 'Y': 'operator+=', 'Z': 'operator-='}


def qualified(mangled):
    """Class::method (or a plain function's name) from an MSVC decorated name; None for what the compiler made."""
    if not mangled.startswith('?'):
        n = mangled.lstrip('_@')
        return n.split('@')[0] if n else None
    if mangled.startswith('??'):
        code = mangled[2]
        if code == '_':
            return None  # vector/deleting destructors, vtables and other compiler-made things
        scopes = mangled[3:].split('@@')[0].split('@')
        cls = '::'.join(reversed(scopes))
        if code == '0':
            return f'{cls}::{scopes[0]}'
        if code == '1':
            return f'{cls}::~{scopes[0]}'
        op = OPERATORS.get(code)
        if not op:
            return None
        return f'{cls}::{op}' if scopes[0] else op
    parts = mangled[1:].split('@@')[0].split('@')
    if any(not p or p.startswith('?') for p in parts):
        return None  # templates and nested special names: left out
    return '::'.join(reversed(parts))


RUNTIME_HELPERS = {'ftol', 'chkstk', 'alloca_probe', 'EH_prolog', 'purecall', 'CIpow', 'CIsqrt', 'CIatan2', 'CIcos',
                   'CIsin', 'CIacos', 'CIfmod', 'CIexp', 'CIlog'}


def implicit(q):
    """A call the compiler writes for the source (float to int, a constructor or destructor, an operator), which
    MC2's source doesn't spell as a call."""
    parts = q.split('::')
    last = parts[-1]
    return (last in RUNTIME_HELPERS or last.startswith('operator') or
            (len(parts) > 1 and last.lstrip('~') == parts[-2]))


def exe_functions(x):
    """{source file path as the exe names it: [(address, qualified name)]} for the exe's named .text functions."""
    base, ents = x.cv()
    b = x.b
    text = next(s for s in x.sections if s[0] == '.text')
    tva = x.imagebase + text[1]
    first = {}   # address -> file whose line table has it
    spans = []   # (start, end, file): the files' address ranges, for what no table names exactly
    for t, _, o, _ in ents:
        if t != 0x127:
            continue
        p = base + o
        cfile, = struct.unpack_from('<H', b, p)
        for fo in struct.unpack_from('<%dI' % cfile, b, p + 4):
            q = p + fo
            cs, = struct.unpack_from('<H', b, q)
            lines = struct.unpack_from('<%dI' % cs, b, q + 4)
            ranges = struct.unpack_from('<%dI' % (2 * cs), b, q + 4 + 4 * cs)
            nq = q + 4 + 12 * cs
            name = b[nq + 1:nq + 1 + b[nq]].decode('latin1')
            for k in range(cs):
                spans.append((tva + ranges[2 * k], tva + ranges[2 * k + 1], name))
            for lo in lines:
                seg, npair = struct.unpack_from('<HH', b, p + lo)
                for off in struct.unpack_from('<%dI' % npair, b, p + lo + 4):
                    first.setdefault(tva + off, name)
    publics = [(a, m) for a, sec, m in x.cv_publics() if sec == '.text']
    named = {a: qualified(m) for a, m in publics}
    starts = sorted(named)
    code = b[text[3]:text[3] + text[4]]
    md = Cs(CS_ARCH_X86, CS_MODE_32)
    calls = {}
    for i, a in enumerate(starts):
        end = starts[i + 1] if i + 1 < len(starts) else tva + len(code)
        found = set()
        for ins in md.disasm(code[a - tva:min(end, a + 0x4000) - tva], a):
            if ins.mnemonic == 'call' and ins.op_str.startswith('0x'):
                n = named.get(int(ins.op_str, 16))
                if n and not implicit(n):
                    found.add(n.split('::')[-1])
        calls[a] = found
    out = defaultdict(list)
    for addr, mangled in publics:
        q = named[addr]
        if not q:
            continue
        f = first.get(addr)
        if f is None:
            inside = [s for s in spans if s[0] <= addr <= s[1]]
            if not inside:
                continue  # library code without line numbers
            f = min(inside, key=lambda s: s[1] - s[0])[2]
        out[f].append((addr, q, calls[addr]))
    return out


def strip_code(text):
    """Comments and string literals out (the literals kept apart); line breaks kept."""
    strings = []

    def keep(m):
        s = m.group(0)
        if s.startswith('"'):
            strings.append(s[1:-1])
            return '""'
        if s.startswith("'"):
            return "''"
        return re.sub(r'[^\n]', ' ', s)
    code = re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', keep, text, flags=re.S)
    return code, strings


DEF = re.compile(r'^[ \t]*(?:[\w\*&<>,:~]+[ \t\*&]+)*?((?:\w+::)*~?\w+|(?:\w+::)*operator\s*[^\s(]+)\s*\(([^;{}]*?)\)'
                 r'\s*(?:const\s*)?(?::[^;{}]*)?\{', re.M)


CLASS = re.compile(r'\b(?:class|struct)\s+(\w+)\s*(?::[^;{}()]*)?\{')


def class_spans(code):
    """(start, end, name) for each class or struct body, nested ones included."""
    spans = []
    for m in CLASS.finditer(code):
        depth, i = 1, m.end()
        while depth and i < len(code):
            depth += {'{': 1, '}': -1}.get(code[i], 0)
            i += 1
        spans.append((m.end(), i, m.group(1)))
    return spans


def mc2_definitions(path):
    """(the qualified names of the functions a file defines, its string literals). A function defined inside a
    class body gets the class's name in front, as the exe's names have it."""
    text = Path(path).read_text(encoding='latin1').replace('\r\n', '\n').replace('\r', '\n')
    code, strings = strip_code(text)
    spans = class_spans(code)
    names = {}
    for m in DEF.finditer(code):
        n = re.sub(r'\s+', '', m.group(1))
        if n.split('::')[-1] in KEYWORDS:
            continue
        outer = [s for s in spans if s[0] <= m.start() < s[1]]
        if outer and '::' not in n:
            n = '::'.join(s[2] for s in sorted(outer)) + '::' + n
        depth, i = 1, m.end()
        while depth and i < len(code):
            depth += {'{': 1, '}': -1}.get(code[i], 0)
            i += 1
        body = code[m.end():i]
        names.setdefault(n, set()).update(c for c in re.findall(r'(~?\w+)\s*\(', body) if c not in KEYWORDS)
    return names, strings


def main():
    args = sys.argv[1:]
    detail = None
    if '--detail' in args:
        i = args.index('--detail')
        detail = args[i + 1].lower()
        del args[i:i + 2]
    if not args:
        raise SystemExit(__doc__)
    mc2 = Path(args[0])
    exe = Path(args[1]) if len(args) > 1 else ROOT / 'game' / 'install' / 'MCX.EXE'
    x = Exe(str(exe))
    exe_bytes = x.b
    by_file = exe_functions(x)
    mc2_files = defaultdict(list)
    for d, _, fs in os.walk(mc2):
        for f in fs:
            if f.lower().endswith(CODE_EXT):
                mc2_files[f.lower()].append(Path(d, f))
    mc2_defs = {}
    everywhere = set()
    for paths in mc2_files.values():
        for p in paths:
            mc2_defs[p] = mc2_definitions(p)
            everywhere |= set(mc2_defs[p][0])
    names_by_file = defaultdict(list)
    for path in set(by_file) | {n for _, n in x.cv_sources()}:
        names_by_file[path.replace('\\', '/').rsplit('/', 1)[-1].lower()].append(path)

    rows = []
    for short in sorted(names_by_file):
        if short not in mc2_files:
            continue
        my_calls = defaultdict(set)
        for p in names_by_file[short]:
            for _, q, c in by_file.get(p, []):
                my_calls[q] |= c
        mine = sorted(my_calls)
        theirs = defaultdict(set)
        strings = []
        for p in mc2_files[short]:
            for n, c in mc2_defs[p][0].items():
                theirs[n] |= c
            strings += mc2_defs[p][1]
        same = [q for q in mine if q in theirs]
        elsewhere = [q for q in mine if q not in theirs and q in everywhere]
        missing = [q for q in mine if q not in theirs and q not in everywhere]
        new = sorted(set(theirs) - set(mine))
        with_calls = [q for q in same if my_calls[q]]
        same_calls = [q for q in with_calls if len(my_calls[q] & theirs[q]) >= 0.8 * len(my_calls[q])]
        lits = sorted({s for s in strings if len(s) >= 8 and '\\' not in s})
        found = [s for s in lits if s.encode('latin1', 'replace') in exe_bytes]
        mc2_rel = ', '.join(str(p.relative_to(mc2)) for p in mc2_files[short])
        rows.append((short, mc2_rel, len(mine), len(same), len(elsewhere), len(new), len(found), len(lits),
                     len(same_calls), len(with_calls)))
        if detail == short:
            print(f'# {short} ({mc2_rel})')
            differ = [f'{q} (calls {sorted(my_calls[q] - theirs[q])} MC2\'s doesn\'t)' for q in with_calls
                      if q not in same_calls]
            for label, items in (('in both, same file', same), ('in both, but calling differently', differ),
                                 ('MC2 has it elsewhere', elsewhere),
                                 ('only in MC1', missing), ('only in MC2', new)):
                print(f'\n## {label} ({len(items)})\n' + '\n'.join(f'- {q}' for q in items))
            print(f'\n## MC2 strings found in the exe: {len(found)} of {len(lits)}')
            return
    print('| File | MC2 | MC1 functions | Same name, same file | Same calls | Elsewhere in MC2 | Only in MC2 | '
          'MC2 strings in the exe |')
    print('|---|---|---|---|---|---|---|---|')
    for short, rel, n, same, elsewhere, new, found, lits, sc, wc in rows:
        print(f'| `{short}` | `{rel}` | {n} | {same} | {sc} of {wc} | {elsewhere} | {new} | {found} of {lits} |')
    tot = [sum(r[i] for r in rows) for i in range(2, 10)]
    print(f'| **{len(rows)} files** | | {tot[0]} | {tot[1]} | {tot[6]} of {tot[7]} | {tot[2]} | {tot[3]} | '
          f'{tot[4]} of {tot[5]} |')


if __name__ == '__main__':
    main()
