#!/usr/bin/env python3
"""The module map: every object file of the game, from the exe's debug information, grouped by its source folder,
with its source file, functions, code size, address range and main classes. Fills the tables in
docs/module-map.md (between `<!-- modmap: <group> -->` and `<!-- /modmap -->`, so the prose around them stays) and
writes analysis-output/modules.tsv.

    python3 -I tools/analysis/modmap.py [--mc2 <MechCommander 2 Source folder>]

Needs docs/symbols.csv (tools/analysis/symbols.py) for function names and sizes. With --mc2, marks the objects
whose source file has the same name in MechCommander 2's shared source (a name match only; the comparison is MC1-10).
"""
import argparse
import bisect
import collections
import csv
import os
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import exeinfo  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
DOC = ROOT / 'docs' / 'module-map.md'


def rel(path):
    return re.sub(r'^([A-Za-z]:\\mcx\\|\.\\)', '', path, flags=re.I)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--mc2', type=Path)
    a = ap.parse_args()
    x = exeinfo.Exe(exeinfo.DEFAULT_EXE)
    text_lo = x.imagebase + x.sections[0][1]
    text_hi = text_lo + x.sections[0][2]
    mods = x.cv_modules()
    files = collections.defaultdict(list)
    for m, name, _, _ in x.cv_lines():
        files[m].append(rel(name))
    ranges = [r for r in x.cv_module_ranges() if text_lo <= r[0] < text_hi]
    starts = [r[0] for r in ranges]

    def owner(va):
        i = bisect.bisect_right(starts, va) - 1
        return ranges[i][2] if i >= 0 and va < ranges[i][1] else None

    funcs = collections.defaultdict(dict)
    with open(ROOT / 'docs' / 'symbols.csv') as f:
        for r in csv.DictReader(f):
            if 'function' in r['kind']:
                va = int(r['address'], 16)
                m = owner(va)
                if m is not None and va not in funcs[m]:
                    funcs[m][va] = (r['name'], int(r['bytes'] or 0))
    mc2 = collections.defaultdict(list)
    if a.mc2:
        for root, _, fs in os.walk(a.mc2):
            for n in fs:
                mc2[n.lower()].append(Path(os.path.relpath(os.path.join(root, n), a.mc2)).as_posix())

    # One spelling per folder (the sources spell Object and object, Lib and lib, ...): the .cpp files' most common one.
    spell = collections.Counter()
    for m, lib, obj in mods:
        if not lib:
            for s in files[m]:
                if '\\' in s and s.lower().endswith(('.cpp', '.c', '.asm')):
                    spell[s.rsplit('\\', 1)[0]] += 1
    canon = {}
    for k, _ in spell.most_common():
        canon.setdefault(k.lower(), k)

    groups = collections.defaultdict(list)
    tsv = []
    for m, lib, obj in mods:
        if lib:
            continue
        srcs = files[m]
        code = [s for s in srcs if s.lower().endswith(('.cpp', '.c', '.asm'))]
        main_src = code[0] if code else ''
        folder = canon.get(main_src.rsplit('\\', 1)[0].lower(), '').replace('\\', '/') if '\\' in main_src else ('(root)' if main_src else '(data only)')
        fs = funcs[m]
        cls = collections.Counter(n.split('::')[0] for n, _ in fs.values() if '::' in n)
        size = sum(b for _, b in fs.values())
        lo, hi = (min(fs), max(fs)) if fs else (0, 0)
        objname = obj.split('\\')[-1]
        base = (main_src.split('\\')[-1] if main_src else objname).rsplit('.', 1)[0].lower()
        twin = sorted(mc2.get(base + '.cpp', []) + mc2.get(base + '.c', []), key=lambda p: ('/Stuff/' in p, p))
        headers = len(srcs) - len(code)
        row = dict(obj=objname, src=main_src.replace('\\', '/'), n=len(fs), kb=size / 1024, lo=lo, hi=hi,
                   cls=[c for c, _ in cls.most_common(4)], mc2=twin[0] if twin else '', headers=headers)
        groups[folder].append(row)
        tsv.append(row)

    def table(rows):
        out = ['| Object | Source | Functions | KB | Addresses | Main classes | MC2 |', '|---|---|--:|--:|---|---|---|']
        for r in sorted(rows, key=lambda r: r['lo'] or 1 << 32):
            addr = f'`{r["lo"]:08x}`–`{r["hi"]:08x}`' if r['n'] else ''
            src = r['src'] + (f' +{r["headers"]}h' if r['headers'] else '')
            out.append(f'| {r["obj"]} | {src} | {r["n"]} | {r["kb"]:.1f} | {addr} | {", ".join(r["cls"])} | '
                       f'{r["mc2"]} |')
        n, kb = sum(r['n'] for r in rows), sum(r['kb'] for r in rows)
        out.append(f'| **{len(rows)} objects** | | **{n}** | **{kb:.0f}** | | | |')
        return '\n'.join(out)

    tables = {g: table(rows) for g, rows in groups.items()}
    libs = collections.defaultdict(lambda: [0, 0, 1 << 32, 0])
    for s, e, m, lib, obj in x.cv_module_ranges():
        if lib and text_lo <= s < text_hi:
            t = libs[lib.split('\\')[-1]]
            t[0] += e - s
            t[2], t[3] = min(t[2], s), max(t[3], e)
    nobj = collections.Counter(lib.split('\\')[-1] for _, lib, _ in mods if lib)
    lt = ['| Library | Objects | Code KB | Addresses |', '|---|--:|--:|---|']
    for k, (b, _, lo, hi) in sorted(libs.items(), key=lambda kv: -kv[1][0]):
        lt.append(f'| {k} | {nobj[k]} | {b / 1024:.1f} | `{lo:08x}`–`{hi:08x}` |')
    tables['libraries'] = '\n'.join(lt)

    doc = DOC.read_text()
    used = set()

    def fill(mt):
        g = mt.group(1)
        used.add(g)
        if g not in tables:
            raise SystemExit(f'docs/module-map.md names a group the exe has not: {g}')
        return f'<!-- modmap: {g} -->\n{tables[g]}\n<!-- /modmap -->'
    doc = re.sub(r'<!-- modmap: (.+?) -->.*?<!-- /modmap -->', fill, doc, flags=re.S)
    missing = set(tables) - used
    if missing:
        raise SystemExit(f'groups with no place in docs/module-map.md: {sorted(missing)}')
    DOC.write_text(doc)
    out = ROOT / 'analysis-output' / 'modules.tsv'
    with open(out, 'w') as f:
        f.write('object\tsource\tfunctions\tbytes_kb\tlo\thi\tclasses\tmc2_same_name\n')
        for r in tsv:
            f.write(f'{r["obj"]}\t{r["src"]}\t{r["n"]}\t{r["kb"]:.1f}\t{r["lo"]:#x}\t{r["hi"]:#x}\t{",".join(r["cls"])}\t{r["mc2"]}\n')
    print(f'{DOC}: {len(tsv)} objects in {len(groups)} groups; {out}')


if __name__ == '__main__':
    main()
