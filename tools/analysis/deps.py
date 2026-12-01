#!/usr/bin/env python3
"""The dependency layers behind docs/porting-order.md: which of the game's object files call which, from the full
disassembly, and in what order they can be ported so that each one's callees come first.

    python3 -I tools/analysis/deps.py

Needs analysis-output/mcx.asm (disasm.py) and functions.tsv (DumpAll.java). An edge A -> B means code in object A calls or jumps into object B, or
takes the address of one of B's functions (a callback). Objects that call each other in a ring are one unit (a
strongly connected component): they have to be ported together, or meet through a hook. Each unit's layer is 0 when
it calls nothing in the game, else one more than the highest layer it calls. The C runtime is left out (the port
links a modern one); the VFX library is kept, since it is ported too.

Writes analysis-output/deps.tsv (object, folder, layer, unit, calls, called by) and fills the tables in
docs/porting-order.md between `<!-- deps: <name> -->` and `<!-- /deps -->`.
"""
import bisect
import collections
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import exeinfo  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
DOC = ROOT / 'docs' / 'porting-order.md'

# The porting order, by source folder (docs/porting-order.md says why). A call from a folder to one in a later
# step is a hook: the earlier code calls it through a stand-in until the later step arrives.
STEPS = [
    ('Base library: files, archives, LZ, FIT, heaps, the compiler\'s inline headers',
     ['Lib', 'compiler headers']),
    ('Drawing primitives, fonts and palettes', ['vfx.lib', 'Vfx', 'Color', 'font.obj']),
    ('The application shell: window, screen, timers, input; sound and music',
     ['gui', 'lport.obj', 'Game OS/Sound Renderer', 'Sound']),
    ('The 2D engine: sprites, appearances, terrain, camera', ['Engine', 'sprite', 'Appear', 'Terrain', 'Camera']),
    ('The game world: objects, mechs, weapons, AI, ABL scripts, the in-mission interface, the mission',
     ['Object', 'ai', 'abl', 'iface', 'mission']),
    ('Logistics and menus: the screens between missions, start-up', ['logistics', '(root)']),
    ('Multiplayer', ['network', 'LinkUp']),
]
# Leaf functions ported ahead of their object, by step (0 = the first): they are called from every level.
EARLY = {'cLoadString': 0, 'AssertTest': 0}


def folder_of(srcs):
    code = [s for s in srcs if s.lower().endswith(('.cpp', '.c', '.asm'))]
    s = re.sub(r'^([A-Za-z]:\\mcx\\|\.\\)', '', code[0], flags=re.I) if code else ''
    return s.rsplit('\\', 1)[0].replace('\\', '/') if '\\' in s else '(root)'


def ranked(counter):
    """A Counter's items, most first, ties by name, so every run writes the same tables."""
    return sorted(counter.items(), key=lambda kv: (-kv[1], kv[0]))


def sccs(nodes, edges):
    """Tarjan's algorithm, iterative. Returns a list of components, callees before callers."""
    index, low, on, stack, out, n = {}, {}, set(), [], [], [0]
    for root in nodes:
        if root in index:
            continue
        work = [(root, iter(sorted(edges[root])))]
        index[root] = low[root] = n[0]; n[0] += 1; stack.append(root); on.add(root)
        while work:
            v, it = work[-1]
            for w in it:
                if w not in index:
                    index[w] = low[w] = n[0]; n[0] += 1; stack.append(w); on.add(w)
                    work.append((w, iter(sorted(edges[w]))))
                    break
                if w in on:
                    low[v] = min(low[v], index[w])
            else:
                work.pop()
                if work:
                    low[work[-1][0]] = min(low[work[-1][0]], low[v])
                if low[v] == index[v]:
                    comp = []
                    while True:
                        w = stack.pop(); on.discard(w); comp.append(w)
                        if w == v:
                            break
                    out.append(comp)
    return out


def main():
    x = exeinfo.Exe(exeinfo.DEFAULT_EXE)
    text_lo = x.imagebase + x.sections[0][1]
    text_hi = text_lo + x.sections[0][2]
    files = collections.defaultdict(list)
    for m, name, _, _ in x.cv_lines():
        files[m].append(name)
    ranges = sorted((s, e, obj.split('\\')[-1], lib.split('\\')[-1], m)
                    for s, e, m, lib, obj in x.cv_module_ranges() if text_lo <= s < text_hi)
    starts = [r[0] for r in ranges]

    def owner(va):
        i = bisect.bisect_right(starts, va) - 1
        return ranges[i] if i >= 0 and va < ranges[i][1] else None

    kept = {}
    for s, e, obj, lib, m in ranges:
        if lib and lib.lower() != 'vfx.lib':
            continue        # the C runtime and the import libraries' stubs
        kept[obj] = (lib or 'game', folder_of(files[m]) if not lib else lib)
    entries = set()
    with open(ROOT / 'analysis-output' / 'functions.tsv') as f:
        next(f)
        for ln in f:
            entries.add(int(ln.split('\t', 1)[0], 16))
    # Inline functions from headers are emitted in whichever object first used them; give them to their header
    # instead, as a node of its own, so that they don't tie unrelated objects together.
    # A method with no line information (a copy the compiler emitted where it was used) goes to the object that
    # holds most of its class's methods.
    header = {}
    f2f = {int(k, 16): v for k, v in json.load(open(ROOT / 'analysis-output' / 'func2file.json')).items()}
    for va, v in f2f.items():
        if v.lower().endswith(('.h', '.hpp')):
            h = re.sub(r'^([A-Za-z]:[\\/]mcx[\\/]|\.[\\/])', '', v, flags=re.I).replace('\\', '/')
            header[va] = 'h:' + h.lower()
    fstarts = sorted(entries)
    names = {}
    with open(ROOT / 'analysis-output' / 'functions.tsv') as f:
        next(f)
        for ln in f:
            c = ln.split('\t')
            names[int(c[0], 16)] = c[1]
    home = collections.defaultdict(collections.Counter)
    for va, v in f2f.items():
        o = owner(va)
        if '::' in names.get(va, '') and v.lower().endswith(('.cpp', '.c')) and o:
            home[names[va].rsplit('::', 1)[0]][o[2]] += 1
    for va, v in f2f.items():
        cls = names.get(va, '').rsplit('::', 1)[0] if '::' in names.get(va, '') else None
        if v.lower().endswith('.obj') and cls in home:
            header[va] = ranked(home[cls])[0][0]

    def node(va):
        i = bisect.bisect_right(fstarts, va) - 1
        h = header.get(fstarts[i]) if i >= 0 else None
        if h:
            return h
        o = owner(va)
        return o[2] if o and o[2] in kept else None

    canon = {}
    for _, f in kept.values():
        canon.setdefault(f.lower(), f)
    for h in {h for h in header.values() if h.startswith('h:')}:
        f = h[2:].rsplit('/', 1)[0] if '/' in h else '(root)'
        kept[h] = ('header', canon.get(f, 'compiler headers' if 'visual studio' in f else f))

    def func(va):
        i = bisect.bisect_right(fstarts, va) - 1
        return names.get(fstarts[i], hex(va)) if i >= 0 else hex(va)
    fedges = collections.defaultdict(collections.Counter)
    edges = collections.defaultdict(set)
    for line in open(ROOT / 'analysis-output' / 'mcx.asm', errors='replace'):
        m = re.match(r'\s+([0-9a-f]+):\s+\S*\s*(call|jmp|push|mov)\s+(?:dword ptr )?(.*)', line)
        if not m:
            continue
        a = node(int(m.group(1), 16))
        if not a:
            continue
        for t in re.findall(r'0x([0-9a-f]{6,8})\b', m.group(3)):
            tv = int(t, 16)
            if not text_lo <= tv < text_hi:
                continue
            o = node(tv)
            if o and o != a:
                if m.group(2) in ('push', 'mov') and tv not in entries:
                    continue        # an address taken counts only when it is a function's entry
                edges[a].add(o)
                fedges[(a, o)][func(tv)] += 1
    nodes = sorted(kept)
    for n in nodes:
        edges.setdefault(n, set())
    comps = sccs(nodes, edges)
    unit = {}
    for i, c in enumerate(comps):
        for n in c:
            unit[n] = i
    layer = {}
    for i, c in enumerate(comps):          # callees come first
        callee_units = {unit[w] for n in c for w in edges[n] if unit[w] != i}
        layer[i] = 1 + max((layer[u] for u in callee_units), default=-1)
    callers = collections.defaultdict(set)
    for a, bs in edges.items():
        for b in bs:
            callers[b].add(a)

    out = ROOT / 'analysis-output' / 'deps.tsv'
    with open(out, 'w') as f:
        f.write('object\tfolder\tlayer\tunit_size\tcalls\tcalled_by\n')
        for n in sorted(nodes, key=lambda n: (layer[unit[n]], kept[n][1], n)):
            f.write(f'{n}\t{kept[n][1]}\t{layer[unit[n]]}\t{len(comps[unit[n]])}\t'
                    f'{",".join(sorted(edges[n]))}\t{",".join(sorted(callers[n]))}\n')

    # Tables for the doc.
    tables = {}
    big = [c for c in comps if len(c) > 1]
    big.sort(key=len, reverse=True)
    t = ['| Unit | Objects | Layer | Folders |', '|---|--:|--:|---|']
    for k, c in enumerate(big):
        fol = collections.Counter(kept[n][1] for n in c)
        t.append(f'| {k + 1} | {len(c)} | {layer[unit[c[0]]]} | '
                 + ', '.join(f'{f} ({v})' for f, v in ranked(fol)) + ' |')
    tables['rings'] = '\n'.join(t)
    t = ['| Layer | Objects | Folders (objects) |', '|--:|--:|---|']
    by = collections.defaultdict(list)
    for n in nodes:
        by[layer[unit[n]]].append(n)
    for L in sorted(by):
        fol = collections.Counter(kept[n][1] for n in by[L])
        t.append(f'| {L} | {len(by[L])} | ' + ', '.join(f'{f} ({v})' for f, v in ranked(fol)) + ' |')
    tables['layers'] = '\n'.join(t)
    step_of = {f: i for i, (_, fs) in enumerate(STEPS) for f in fs}
    missing = sorted({f for _, f in kept.values()} - set(step_of))

    def step(n):                    # an object named in a step goes there, else its folder's step
        return step_of.get(n, step_of.get(kept[n][1]))

    def where(n):
        return n if n in step_of else kept[n][1]
    if missing:
        raise SystemExit(f'folders in no step: {missing}')
    t = ['| Step | What | Folders | Objects and headers | Calls back to later steps |', '|--:|---|---|--:|--:|']
    back = collections.defaultdict(collections.Counter)    # (caller step, callee folder) -> callee function: sites
    for (a, b), fc in fedges.items():
        sa, sb = step(a), step(b)
        if sb > sa:
            back[(sa, sb, where(a), where(b))].update(
                {k: v for k, v in fc.items() if EARLY.get(k, len(STEPS)) > sa})
    back = {k: v for k, v in back.items() if v}
    for i, (what, fs) in enumerate(STEPS):
        n = sum(1 for k in kept if step(k) == i)
        nb = sum(sum(c.values()) for k, c in back.items() if k[0] == i)
        t.append(f'| {i + 1} | {what} | {", ".join(fs)} | {n} | {nb} |')
    tables['steps'] = '\n'.join(t)
    t = ['| From step | Caller folder | Calls (step) | Sites | Functions called (sites) |', '|--:|---|---|--:|---|']
    for (sa, sb, fa, fb), c in sorted(back.items(), key=lambda kv: (kv[0][0], -sum(kv[1].values()))):
        top = ', '.join(f'`{k}` ({v})' for k, v in ranked(c)[:6]) + (f', and {len(c) - 6} more' if len(c) > 6 else '')
        t.append(f'| {sa + 1} | {fa} | {fb} ({sb + 1}) | {sum(c.values())} | {top} |')
    tables['hooks'] = '\n'.join(t)
    if DOC.exists():
        doc = DOC.read_text()
        used = set()

        def fill(mt):
            used.add(mt.group(1))
            if mt.group(1) not in tables:
                raise SystemExit(f'docs/porting-order.md names a table deps.py has not: {mt.group(1)}')
            return f'<!-- deps: {mt.group(1)} -->\n{tables[mt.group(1)]}\n<!-- /deps -->'
        doc = re.sub(r'<!-- deps: (.+?) -->.*?<!-- /deps -->', fill, doc, flags=re.S)
        DOC.write_text(doc)
    sizes = collections.Counter(len(c) for c in comps)
    print(f'{out}: {len(nodes)} objects, {sum(len(v) for v in edges.values())} edges, {len(comps)} units '
          f'(largest {max(sizes)}), {max(layer.values()) + 1} layers')


if __name__ == '__main__':
    main()
