"""MechCommander 2's class layouts set against the offsets MCX.EXE's code uses (docs/class-layouts.md).

    .venv/bin/python -I tools/analysis/mc2_layouts.py <MC2's Source folder> 'BaseObject>GameObject>BigGameObject>Mover>BattleMech=BattleMech' ...
    ... --detail     # every field of the exe's, with what MC2 has at the same place

Each argument is an exe class chain (base first, as class_fields.py reads it) and the MC2 class to compare it with.

- MC2's side: clang lays out MC2's headers for 32-bit MSVC (`-fdump-record-layouts`): every field's offset in the
  class, its bases' included. MC2 needs Windows headers that aren't here, so a few C declarations stand in
  (STUB, below); clang reports errors about code it can't compile, but lays out the classes. Needs clang.
- The exe's side: class_fields.py: every offset the chain's methods use, with names from the exe's own accessors
  and INI keys.
- Matched by name: an accessor name that is an MC2 field's name (`getTonnage` and MC2's `tonnage`), or an INI key
  that MC2's source reads into a field (`readIdFloat("Tonnage", tonnage)`: the key is in the exe, the field in MC2).
- For each match: the exe's offset, MC2's, and the difference. Runs of matches with one difference are stretches
  where MC2 kept MC1's order.
- Candidates: between two matches with the same difference, MC2 probably kept MC1's order, so the field MC2 has
  at that difference from one of the exe's offsets is a candidate for it. A candidate is a lead, not a match.

Prints MC2's names and offsets, never its code. Needs capstone (in .venv) and clang.
"""
import os
import re
import subprocess
import sys
import tempfile
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from class_fields import Code, class_table  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
# What MC2's headers need from Windows and the C runtime that the macOS and Linux headers don't declare.
STUB = '''typedef long time_t;
struct _stat { unsigned int st_dev; unsigned short st_ino, st_mode; short st_nlink, st_uid, st_gid;
               unsigned int st_rdev; long st_size; time_t st_atime_, st_mtime_, st_ctime_; };
extern "C" { char* strupr(char*); int stricmp(const char*, const char*); int strnicmp(const char*, const char*,
             unsigned); char* strlwr(char*); }
'''
HEADERS = ('mech.h', 'warrior.h', 'gvehicl.h', 'turret.h', 'bldng.h', 'gate.h', 'terrobj.h', 'artlry.h')


def mc2_layouts(src, classes):
    """{class: (size, [(offset, name, declaration)])}: the leaf fields of each MC2 class, bases' included."""
    with tempfile.TemporaryDirectory() as d:
        Path(d, 'stub.h').write_text(STUB)
        probe = Path(d, 'probe.cpp')
        probe.write_text(''.join(f'#include "{h}"\n' for h in HEADERS) +
                         'int sizes[] = {' + ', '.join(f'sizeof({c})' for c in classes) + '};\n')
        sdk = []
        if sys.platform == 'darwin':
            sdk = ['-idirafter', subprocess.run(['xcrun', '--show-sdk-path'], capture_output=True,
                                                text=True).stdout.strip() + '/usr/include']
        cmd = ['clang++', '-target', 'i686-pc-windows-msvc', '-fms-extensions', '-fms-compatibility',
               '-fms-compatibility-version=13', '-fsyntax-only', '-w', '-ferror-limit=0', '-nostdinc++',
               '-include', str(Path(d, 'stub.h'))] + \
              [f'-I{Path(src, p)}' for p in ('Code', 'MCLib', 'GameOS/include', 'MCLib/Stuff', '.')] + sdk + \
              ['-Xclang', '-fdump-record-layouts', str(probe)]
        out = subprocess.run(cmd, capture_output=True, text=True).stdout
    result = {}
    for block in out.split('*** Dumping AST Record Layout'):
        m = re.search(r'^\s+0 \| (?:class|struct) (\w+)$', block, re.M)
        if not m or m.group(1) not in classes or m.group(1) in result:
            continue
        rows = []
        for line in block.split('\n'):
            r = re.match(r'\s+(\d+)(?::\d+-\d+)? \|( +)(.*)$', line)
            if r:
                rows.append((int(r.group(1)), len(r.group(2)), r.group(3)))
        leaves = []
        for i, (off, depth, text) in enumerate(rows[1:], 1):
            if i + 1 < len(rows) and rows[i + 1][1] > depth:
                continue  # a base or member with fields of its own: its fields are listed
            name = '(vftable)' if 'vftable pointer' in text else text.split()[-1]
            leaves.append((off, name, text))
        size = int(re.search(r'sizeof=(\d+)', block).group(1))
        result[m.group(1)] = (size, leaves)
    return result


def mc2_ini_keys(src):
    """{INI key: {field names}} from every `readId...("Key", field)` in MC2's source."""
    keys = defaultdict(set)
    pat = re.compile(r'readId\w+\s*\(\s*"([^"]+)"\s*,\s*([^,;)]+)')
    for d, _, files in os.walk(src):
        for f in files:
            if f.lower().endswith(('.cpp', '.h')):
                text = Path(d, f).read_text(encoding='latin1')
                for key, expr in pat.findall(text):
                    ident = re.findall(r'[A-Za-z_]\w*', expr.split('[')[0])
                    if ident:
                        keys[key].add(ident[-1])
    return keys


def compare(c, chain, cls2, mc2, ini, detail):
    names = chain.split('>')
    exe = defaultdict(lambda: {'w': set(), 'names': set(), 'keys': set(), 'x87': 0})
    for cls in names:
        for off, e in class_table(c, cls)[0].items():
            exe[off]['w'] |= {w for w in e['w'] if w != 'lea'}
            exe[off]['names'] |= e['names']
            exe[off]['keys'] |= e['keys']
            exe[off]['x87'] += e['x87']
    size2, leaves = mc2
    by_name = defaultdict(list)
    at = {}
    for off, name, text in leaves:
        by_name[name.lower()].append((off, text))
        at.setdefault(off, (name, text))
    matches = []
    for off in sorted(exe):
        e = exe[off]
        found = set()
        for n in e['names']:
            for o2, text in by_name.get(n.lower(), []):
                found.add((o2, n, 'accessor'))
        for k in e['keys']:
            for field in ini.get(k, ()):
                for o2, text in by_name.get(field.lower(), []):
                    found.add((o2, field, f'INI "{k}"'))
        for o2, n, how in sorted(found):
            matches.append((off, o2, n, how))
    same = sum(1 for off, o2, _, _ in matches if off == o2)
    # Between two matches with one difference, MC2 likely kept MC1's order: the field MC2 has at the same
    # difference is a candidate name for each of the exe's offsets there.
    anchors = sorted({(off, o2) for off, o2, _, _ in matches})
    candidates = {}
    for (a1, b1), (a2, b2) in zip(anchors, anchors[1:]):
        if b1 - a1 != b2 - a2 or a2 <= a1:
            continue
        for off in exe:
            if a1 < off < a2 and off + (b1 - a1) in at:
                candidates[off] = (off + b1 - a1, at[off + b1 - a1])
    print(f'## {names[-1]} against MC2\'s {cls2}\n')
    print(f'- the exe: {" > ".join(names)}; {len(exe)} offsets used')
    print(f'- MC2: {size2} bytes, {len(leaves)} fields')
    print(f'- matched by name: {len({m[0] for m in matches})} of the exe\'s offsets; at the same offset in MC2: {same}')
    print(f'- between two matches with one difference: {len(candidates)} more offsets with a candidate MC2 field\n')
    print('| Exe offset | MC2 offset | Difference | Name | Matched by | Exe width | MC2 declaration |')
    print('|---|---|---|---|---|---|---|')
    for off, o2, n, how in matches:
        w = ', '.join(str(x) for x in sorted(exe[off]['w'])) + (' (x87)' if exe[off]['x87'] else '')
        decl = next(t for o, t in by_name[n.lower()] if o == o2)
        print(f'| {off:#06x} | {o2:#06x} | {o2 - off:+#x} | {n} | {how} | {w} | `{decl}` |')
    print()
    if candidates:
        print('Candidates, by position between two matches:\n')
        print('| Exe offset | Exe width | MC2 offset | MC2 declaration |')
        print('|---|---|---|---|')
        for off in sorted(candidates):
            o2, (name, text) = candidates[off]
            w = ', '.join(str(x) for x in sorted(exe[off]['w'])) + (' (x87)' if exe[off]['x87'] else '')
            print(f'| {off:#06x} | {w} | {o2:#06x} | `{text}` |')
        print()
    if detail:
        print('| Exe offset | Exe width | Exe names |')
        print('|---|---|---|')
        for off in sorted(exe):
            e = exe[off]
            w = ', '.join(str(x) for x in sorted(e['w'])) + (' (x87)' if e['x87'] else '')
            print(f'| {off:#06x} | {w} | {", ".join(sorted(e["names"] | e["keys"]))} |')
        print()


def main():
    args = sys.argv[1:]
    detail = '--detail' in args
    args = [a for a in args if a != '--detail']
    if len(args) < 2:
        raise SystemExit(__doc__)
    src = Path(args[0])
    pairs = [a.split('=') for a in args[1:]]
    c = Code(ROOT / 'game' / 'install' / 'MCX.EXE')
    layouts = mc2_layouts(src, [p[1] for p in pairs])
    ini = mc2_ini_keys(src)
    for chain, cls2 in pairs:
        if cls2 not in layouts:
            print(f'## {chain.split(">")[-1]}: MC2\'s {cls2} wasn\'t laid out\n')
            continue
        compare(c, chain, cls2, layouts[cls2], ini, detail)


if __name__ == '__main__':
    main()
