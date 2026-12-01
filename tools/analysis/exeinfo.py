#!/usr/bin/env python3
"""What the MechCommander Gold exe is made of: its PE header, compiler stamps, imports and the CodeView
debug information it ships with. Stdlib only. Evidence for docs/exe.md.

    python3 -I tools/analysis/exeinfo.py summary  [game/disc/MCX.EXE]
    python3 -I tools/analysis/exeinfo.py publics  [exe]   # address, section, decorated name (TSV)
    python3 -I tools/analysis/exeinfo.py modules  [exe]   # module index, library, object file (TSV)
    python3 -I tools/analysis/exeinfo.py sources  [exe]   # module index, source file (TSV)
    python3 -I tools/analysis/exeinfo.py symbols  [exe]   # every function and data address: kind, name, file, line, object (TSV)
"""
import collections
import datetime
import struct
import sys
from pathlib import Path

DEFAULT_EXE = Path(__file__).resolve().parents[2] / 'game' / 'disc' / 'MCX.EXE'

# Rich header product ids of the Visual C++ 5/6 era (from the linker's own table).
RICH_PRODUCTS = {0: 'unmarked objects (pre-VC6 import libraries)', 1: 'import entries', 6: 'cvtres 5.00',
                 10: 'C compiler 12.00 (VC6)', 11: 'C++ compiler 12.00 (VC6)', 12: 'aliasobj 6.0',
                 14: 'MASM 6.13', 19: 'linker 5.12 (import libraries)'}
# CodeView 4/5 (NB11) subsection types.
SST = {0x120: 'sstModule', 0x121: 'sstTypes', 0x122: 'sstPublic', 0x123: 'sstPublicSym', 0x124: 'sstSymbols',
       0x125: 'sstAlignSym', 0x126: 'sstSrcLnSeg', 0x127: 'sstSrcModule', 0x128: 'sstLibraries',
       0x129: 'sstGlobalSym', 0x12a: 'sstGlobalPub', 0x12b: 'sstGlobalTypes', 0x12c: 'sstMPC', 0x12d: 'sstSegMap',
       0x12e: 'sstSegName', 0x12f: 'sstPreComp', 0x133: 'sstFileIndex', 0x134: 'sstStaticSym'}
DEBUG_TYPES = {1: 'COFF', 2: 'CODEVIEW', 3: 'FPO', 4: 'MISC', 5: 'EXCEPTION', 6: 'FIXUP'}


class Exe:
    def __init__(self, path):
        self.path = Path(path)
        self.b = b = self.path.read_bytes()
        pe = struct.unpack_from('<I', b, 0x3c)[0]
        if b[pe:pe + 4] != b'PE\0\0':
            raise SystemExit(f'{path}: not a PE file')
        coff = pe + 4
        self.nsec, self.timestamp = struct.unpack_from('<HI', b, coff + 2)
        optsz = struct.unpack_from('<H', b, coff + 16)[0]
        opt = coff + 20
        self.linker = (b[opt + 2], b[opt + 3])
        self.entry, = struct.unpack_from('<I', b, opt + 16)
        self.imagebase, = struct.unpack_from('<I', b, opt + 28)
        self.checksum, = struct.unpack_from('<I', b, opt + 64)
        ndd, = struct.unpack_from('<I', b, opt + 92)
        self.dirs = [struct.unpack_from('<II', b, opt + 96 + 8 * i) for i in range(ndd)]
        self.sections = []
        for i in range(self.nsec):
            s = opt + optsz + 40 * i
            name = b[s:s + 8].rstrip(b'\0').decode('latin1')
            vsize, va, rawsize, raw = struct.unpack_from('<IIII', b, s + 8)
            self.sections.append((name, va, vsize, raw, rawsize))
        self.pe = pe

    def off(self, rva):
        for _, va, vsize, raw, rawsize in self.sections:
            if va <= rva < va + max(vsize, rawsize):
                return rva - va + raw
        raise ValueError(hex(rva))

    def cstr(self, o):
        return self.b[o:self.b.index(b'\0', o)].decode('latin1')

    def rich(self):
        b = self.b
        end = b.find(b'Rich', 0x80, self.pe)
        if end < 0:
            return []
        key = b[end + 4:end + 8]
        dec = bytes(x ^ key[i % 4] for i, x in enumerate(b[0x80:end]))
        if dec[:4] != b'DanS':
            return []
        return [((v >> 16), v & 0xffff, n) for v, n in
                (struct.unpack_from('<II', dec, o) for o in range(16, len(dec), 8))]

    def imports(self):
        out = collections.OrderedDict()
        rva = self.dirs[1][0]
        o = self.off(rva)
        while True:
            ilt, _, _, name, iat = struct.unpack_from('<IIIII', self.b, o)
            if not name:
                return out
            fns, t = [], self.off(ilt or iat)
            while True:
                v, = struct.unpack_from('<I', self.b, t)
                if not v:
                    break
                fns.append('#%d' % (v & 0xffff) if v & 0x80000000 else self.cstr(self.off(v) + 2))
                t += 4
            out[self.cstr(self.off(name))] = fns
            o += 20

    def version(self):
        """FileVersion and the string table entries, from the version resource (found by signature)."""
        o = self.off(self.dirs[2][0])
        blob = self.b[o:o + self.dirs[2][1]]
        info = {}
        i = blob.find(b'\xbd\x04\xef\xfe')
        if i >= 0:
            ms, ls = struct.unpack_from('<II', blob, i + 8)
            info['FixedFileVersion'] = '%d.%d.%d.%d' % (ms >> 16, ms & 0xffff, ls >> 16, ls & 0xffff)
        text = blob.decode('utf-16le', 'replace')
        for k in ('CompanyName', 'FileDescription', 'FileVersion', 'InternalName', 'OriginalFilename',
                  'ProductName', 'ProductVersion', 'LegalCopyright'):
            j = text.find(k + '\0')
            if j >= 0:
                info[k] = text[j + len(k) + 1:].lstrip('\0').split('\0')[0]
        return info

    def debug_entries(self):
        rva, size = self.dirs[6]
        o = self.off(rva)
        return [struct.unpack_from('<IIHHIIII', self.b, o + 28 * i) for i in range(size // 28)]

    # CodeView NB11 -----------------------------------------------------------------------------------------

    def cv(self):
        for e in self.debug_entries():
            if e[4] == 2:
                base = e[7]
                if self.b[base:base + 4] not in (b'NB09', b'NB11'):
                    raise SystemExit('CodeView block is %r, not NB09/NB11' % self.b[base:base + 4])
                d = base + struct.unpack_from('<I', self.b, base + 4)[0]
                cbh, cbe, n = struct.unpack_from('<HHI', self.b, d)
                return base, [struct.unpack_from('<HHII', self.b, d + cbh + cbe * i) for i in range(n)]
        raise SystemExit('no CodeView debug information')

    def cv_libraries(self):
        base, ents = self.cv()
        libs = []
        for t, _, o, cb in ents:
            if t == 0x128:
                p, e = base + o, base + o + cb
                while p < e:
                    libs.append(self.b[p + 1:p + 1 + self.b[p]].decode('latin1'))
                    p += 1 + self.b[p]
        return libs

    def cv_modules(self):
        base, ents = self.cv()
        libs = self.cv_libraries()
        out = []
        for t, m, o, _ in ents:
            if t == 0x120:
                p = base + o
                _, ilib, cseg = struct.unpack_from('<HHH', self.b, p)
                q = p + 8 + 12 * cseg
                out.append((m, libs[ilib] if ilib < len(libs) else '', self.b[q + 1:q + 1 + self.b[q]].decode('latin1')))
        return out

    def cv_sources(self):
        base, ents = self.cv()
        out = []
        for t, m, o, _ in ents:
            if t == 0x127:
                p = base + o
                cfile, = struct.unpack_from('<H', self.b, p)
                for fo in struct.unpack_from('<%dI' % cfile, self.b, p + 4):
                    q = p + fo
                    cs, = struct.unpack_from('<H', self.b, q)
                    nq = q + 4 + 12 * cs
                    out.append((m, self.b[nq + 1:nq + 1 + self.b[nq]].decode('latin1')))
        return out

    def va(self, seg, off):
        return self.imagebase + self.sections[seg - 1][1] + off

    def cv_lines(self):
        """Per source file: (module index, file name, [(start va, end va)], [(va, line)]), from sstSrcModule."""
        base, ents = self.cv()
        out = []
        for t, m, o, _ in ents:
            if t != 0x127:
                continue
            p = base + o
            cfile, = struct.unpack_from('<H', self.b, p)
            for fo in struct.unpack_from('<%dI' % cfile, self.b, p + 4):
                q = p + fo
                cseg, = struct.unpack_from('<H', self.b, q)
                blocks = struct.unpack_from('<%dI' % cseg, self.b, q + 4)
                ranges = [struct.unpack_from('<II', self.b, q + 4 + 4 * cseg + 8 * i) for i in range(cseg)]
                nq = q + 4 + 12 * cseg
                name = self.b[nq + 1:nq + 1 + self.b[nq]].decode('latin1')
                pairs, spans = [], []
                for k, bo in enumerate(blocks):
                    seg, cpair = struct.unpack_from('<HH', self.b, p + bo)
                    offs = struct.unpack_from('<%dI' % cpair, self.b, p + bo + 4)
                    lines = struct.unpack_from('<%dH' % cpair, self.b, p + bo + 4 + 4 * cpair)
                    pairs += [(self.va(seg, a), ln) for a, ln in zip(offs, lines)]
                    spans.append((self.va(seg, ranges[k][0]), self.va(seg, ranges[k][1])))
                out.append((m, name, spans, sorted(pairs)))
        return out

    def cv_module_ranges(self):
        """(start va, end va, module index, library, object) for every code/data contribution, from sstModule."""
        base, ents = self.cv()
        libs = self.cv_libraries()
        out = []
        for t, m, o, _ in ents:
            if t != 0x120:
                continue
            p = base + o
            _, ilib, cseg = struct.unpack_from('<HHH', self.b, p)
            q = p + 8 + 12 * cseg
            obj = self.b[q + 1:q + 1 + self.b[q]].decode('latin1')
            for i in range(cseg):
                seg, _, off, cb = struct.unpack_from('<HHII', self.b, p + 8 + 12 * i)
                if cb and 1 <= seg <= len(self.sections):
                    out.append((self.va(seg, off), self.va(seg, off) + cb, m, libs[ilib] if ilib < len(libs) else '', obj))
        return sorted(out)

    def cv_publics(self):
        """(virtual address, section name, decorated name) for every public symbol."""
        base, ents = self.cv()
        out = []
        for t, _, o, _ in ents:
            if t != 0x12a:
                continue
            p = base + o
            cbsym, = struct.unpack_from('<I', self.b, p + 4)
            q, e = p + 16, p + 16 + cbsym
            while q < e:
                reclen, rectyp = struct.unpack_from('<HH', self.b, q)
                if rectyp == 0x1009:          # S_PUB32 (32-bit type index)
                    _, off, seg = struct.unpack_from('<IIH', self.b, q + 4)
                    nq = q + 14
                elif rectyp == 0x0203:        # S_PUB32 (16-bit type index)
                    off, seg, _ = struct.unpack_from('<IHH', self.b, q + 4)
                    nq = q + 12
                else:
                    q += reclen + 2
                    continue
                name = self.b[nq + 1:nq + 1 + self.b[nq]].decode('latin1')
                if 1 <= seg <= len(self.sections):
                    sname, va = self.sections[seg - 1][:2]
                    out.append((self.imagebase + va + off, sname, name))
                q += reclen + 2
        return sorted(out)


def summary(x):
    utc = datetime.datetime.fromtimestamp(x.timestamp, datetime.timezone.utc)
    print(f'{x.path.name}: {len(x.b):,} bytes, linked {utc:%Y-%m-%d %H:%M:%S} UTC, linker {x.linker[0]}.{x.linker[1]:02d}')
    print(f'image base {x.imagebase:#010x}, entry {x.imagebase + x.entry:#010x}, PE checksum {x.checksum:#x}')
    for name, va, vsize, raw, rawsize in x.sections:
        print(f'  section {name:8} va {x.imagebase + va:#010x} vsize {vsize:#08x} file {raw:#08x}+{rawsize:#08x}')
    end = max(raw + rawsize for *_, raw, rawsize in x.sections)
    print(f'  data after the last section: {len(x.b) - end:,} bytes')
    for k, v in x.version().items():
        print(f'  version {k}: {v}')
    print('Rich header (compiler stamps):')
    for prod, build, count in x.rich():
        print(f'  {RICH_PRODUCTS.get(prod, "product %d" % prod):45} build {build:5}  x{count}')
    print('imports:')
    for dll, fns in x.imports().items():
        print(f'  {dll} ({len(fns)}): {" ".join(fns)}')
    print('debug directory:')
    for e in x.debug_entries():
        print(f'  {DEBUG_TYPES.get(e[4], e[4])}: {e[5]:,} bytes at file offset {e[7]:#x}')
        if e[4] == 4:
            print(f'    image name: {x.cstr(e[7] + 12)}')
    base, ents = x.cv()
    print(f'CodeView {x.b[base:base + 4].decode()}: {len(ents)} subsections')
    c, s = collections.Counter(), collections.Counter()
    for t, _, _, cb in ents:
        c[SST.get(t, hex(t))] += 1
        s[SST.get(t, hex(t))] += cb
    for k in c:
        print(f'  {k:15} x{c[k]:<4} {s[k]:>9,} bytes')
    mods = x.cv_modules()
    bylib = collections.Counter(lib or '(the game\'s own objects)' for _, lib, _ in mods)
    print(f'modules: {len(mods)}')
    for lib, n in bylib.most_common():
        print(f'  {n:4}  {lib}')
    srcs = x.cv_sources()
    print(f'source files with line numbers: {len(srcs)} ({len(set(s for _, s in srcs))} distinct)')
    pubs = x.cv_publics()
    print('public symbols:', len(pubs), dict(collections.Counter(s for _, s, _ in pubs)))


def symbol_table(x):
    """Every known address: functions (publics in .text, and line-table spans, which start each function of the
    game's code), data publics, with source file, first line and object file. Rows:
    (va, kind, decorated name or '', source file, line, library, object). kind: F function with a public name,
    S function known only from the line tables (static), D data."""
    import bisect
    mods = x.cv_module_ranges()
    starts = [m[0] for m in mods]

    def module(va):
        i = bisect.bisect_right(starts, va) - 1
        while i >= 0 and mods[i][0] <= va:
            if va < mods[i][1]:
                return mods[i][3], mods[i][4]
            i -= 1
        return '', ''
    lineat, spanfile = {}, {}
    for _, name, spans, pairs in x.cv_lines():
        for s, e in spans:
            spanfile.setdefault(s, name)
        for va, ln in pairs:
            lineat.setdefault(va, (name, ln))
    rows = []
    text = x.sections[0]
    seen = set()
    for va, sec, name in x.cv_publics():
        rows.append((va, 'F' if sec == text[0] else 'D', name))
        seen.add(va)
    rows += [(s, 'S', '') for s in spanfile if s not in seen]
    out = []
    for va, kind, name in sorted(rows):     # an address the linker folded several functions into has several rows
        f, ln = lineat.get(va, (spanfile.get(va, ''), ''))
        lib, obj = module(va)
        out.append((va, kind, name, f, ln, lib, obj))
    return out


def main():
    cmd = sys.argv[1] if len(sys.argv) > 1 else 'summary'
    x = Exe(sys.argv[2] if len(sys.argv) > 2 else DEFAULT_EXE)
    if cmd == 'summary':
        summary(x)
    elif cmd == 'publics':
        for va, sec, name in x.cv_publics():
            print(f'{va:08x}\t{sec}\t{name}')
    elif cmd == 'modules':
        for m, lib, name in x.cv_modules():
            print(f'{m}\t{lib}\t{name}')
    elif cmd == 'sources':
        for m, name in x.cv_sources():
            print(f'{m}\t{name}')
    elif cmd == 'symbols':
        for va, kind, name, f, ln, lib, obj in symbol_table(x):
            print(f'{va:08x}\t{kind}\t{name}\t{f}\t{ln}\t{lib}\t{obj}')
    else:
        raise SystemExit(__doc__)


if __name__ == '__main__':
    main()
