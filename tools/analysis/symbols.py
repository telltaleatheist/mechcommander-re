#!/usr/bin/env python3
"""Builds docs/symbols.csv (the map of the exe) and analysis-output/func2file.json (each function's source file)
from the exe's debug information, with the demangled names and signatures Ghidra gives them.

    python3 -I tools/analysis/symbols.py [analysis-output/functions.tsv]

functions.tsv comes from tools/ghidra/DumpAll.java. Without it, function names stay decorated.

symbols.csv columns:
  address     the virtual address
  kind        function, static-function (no public name; known from the line tables), function-found (found by
              Ghidra's analysis or from a data pointer, not in the debug information), vtable, string, data
  name        demangled for functions (Ghidra); for data, the plain name (vtables as Class::vftable)
  signature   Ghidra's prototype for functions
  bytes       the function's size in Ghidra
  source      the source file, relative to the original source root (gui/Asystem.cpp), or the library and object
  line        the source line the function starts at
  decorated   the name as the debug information holds it
"""
import csv
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import exeinfo  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]


def source_root_relative(path, canon):
    """'L:\\mcx\\gui\\Asystem.cpp', '.\\gui\\asystem.cpp' -> 'gui/Asystem.cpp', one spelling per file."""
    p = re.sub(r'^([A-Za-z]:\\mcx\\|\.\\)', '', path, flags=re.I).replace('\\', '/')
    return canon.setdefault(p.lower(), p)


def data_name(decorated):
    m = re.match(r'^\?\?_7(.+?)@@6B', decorated)
    if m:
        return 'vtable', '::'.join(reversed(m.group(1).split('@'))) + '::vftable'
    if decorated.startswith('??_C@'):
        return 'string', ''
    m = re.match(r'^\?([^?@][^@]*)((?:@[^@]+)*)@@[0-9]', decorated)   # ?name@Class@@2... / ?name@@3...
    if m:
        scope = [s for s in m.group(2).split('@') if s]
        return 'data', '::'.join(list(reversed(scope)) + [m.group(1)])
    return 'data', decorated.lstrip('_')


def main():
    ftsv = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'analysis-output' / 'functions.tsv'
    ghidra = {}
    if ftsv.exists():
        with open(ftsv) as f:
            for row in csv.DictReader(f, delimiter='\t'):
                ghidra[int(row['address'], 16)] = row
    x = exeinfo.Exe(exeinfo.DEFAULT_EXE)
    table = exeinfo.symbol_table(x)
    # Prefer the drive-letter spellings (L:\mcx\...), which keep the original folder case.
    canon = {}
    for _, _, _, f, _, _, _ in sorted(table, key=lambda r: r[3].startswith('.')):
        if f:
            source_root_relative(f, canon)

    rows, func2file, seen = [], {}, set()
    for va, kind, name, f, ln, lib, obj in table:
        src = source_root_relative(f, canon) if f else (f'{lib.split(chr(92))[-1]}:{obj.replace(chr(92), "/")}' if lib else obj.replace('\\', '/'))
        if kind in ('F', 'S'):
            g = ghidra.get(va, {})
            first = va not in seen
            seen.add(va)
            rows.append([f'0x{va:08x}', 'function' if kind == 'F' else 'static-function',
                         g.get('name', name) if first else name, g.get('signature', '') if first else '',
                         g.get('bytes', '') if first else '', src, ln, name])
            func2file.setdefault(f'0x{va:08x}', src)
        else:
            k, n = data_name(name)
            rows.append([f'0x{va:08x}', k, n, '', '', src if f else '', ln, name])
    for va, g in sorted(ghidra.items()):
        if va not in seen:
            rows.append([f'0x{va:08x}', 'function-found', g['name'], g['signature'], g['bytes'], '', '', ''])
            # A function the debug information doesn't name still sits inside some object's contribution.
            lib, obj = '', ''
            for s, e, _, l, o in x.cv_module_ranges():
                if s <= va < e:
                    lib, obj = l, o
            rows[-1][5] = (f'{lib.split(chr(92))[-1]}:{obj.replace(chr(92), "/")}' if lib else obj.replace('\\', '/'))
            func2file[f'0x{va:08x}'] = rows[-1][5] or '(unknown)'
    rows.sort(key=lambda r: (r[0], r[1] != 'function'))
    out = ROOT / 'docs' / 'symbols.csv'
    with open(out, 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(['address', 'kind', 'name', 'signature', 'bytes', 'source', 'line', 'decorated'])
        w.writerows(rows)
    fj = ROOT / 'analysis-output' / 'func2file.json'
    fj.write_text(json.dumps(dict(sorted(func2file.items())), indent=0))
    kinds = {}
    for r in rows:
        kinds[r[1]] = kinds.get(r[1], 0) + 1
    print(f'{out}: {len(rows)} rows {kinds}; {fj}: {len(func2file)} functions')


if __name__ == '__main__':
    main()
