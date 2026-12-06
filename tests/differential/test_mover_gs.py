"""loadMoverGameSystem (0x00683e00, docs/mover-settings.md, MC1-114) against the original x86: gamesys.fit read
into Mover.obj's, Warrior.obj's, Contact.obj's, Move.obj's and mission.obj's globals.

    .venv/bin/python tests/differential/test_mover_gs.py [rounds]

Before any load every global holds the exe's value on both sides. Then the disc's gamesys.fit (read through the
fast file as the game reads it); a copy of it with each key line taken out in turn and each block name changed in
turn; then each key's numbers drawn anew (three times over); then `rounds` copies with a few keys taken out, some numbers drawn anew (the AutomaticSuccess flag, the
long-range flags, the arrays' lengths cut short). After each load: the answer, every global's bytes (what is
written stays after a failed read, on both sides), and the Assert and Fatal reports (kind, code, text).
"""
import ctypes
import random
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import (FAST_FILES, FF_INIT, MAX_FAST_FILES, NUM_FAST_FILES, archives, scratch)  # noqa: E402
from original import HEAP, finish  # noqa: E402
from packfiles import FIT_CLOSE, FIT_CTOR, FIT_OPEN, Fits  # noqa: E402

LOAD, ASSERT, FATAL = 0x00683e00, 0x00644250, 0x00644180
READ = 1
NAME = 'data\\missions\\gamesys.fit'
KEY = re.compile(rb'^(ul|us|uc|st|f|l|b|s|c)(\[[^\]]*\])?\s+([^=]+?)\s*=')


class Fail(Exception):
    pass


class MoverGs(Fits):
    def __init__(self):
        super().__init__()
        o, p = self.o, self.probe
        p.probe_mgs_count.restype = ctypes.c_int32
        p.probe_mgs_dump.argtypes, p.probe_mgs_dump.restype = [ctypes.c_char_p], ctypes.c_uint32
        p.probe_mgs_load.argtypes, p.probe_mgs_load.restype = [ctypes.c_void_p], ctypes.c_int32
        p.probe_ar_fatal_report.argtypes = [ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32]
        p.probe_ar_fatals.argtypes = [ctypes.c_char_p]
        n = p.probe_mgs_count()
        addresses, sizes = (ctypes.c_uint32 * n)(), (ctypes.c_uint32 * n)()
        p.probe_mgs_table(addresses, sizes)
        self.table = list(zip(addresses, sizes))
        self.reports = []
        o.stub_function(FATAL, lambda o: self.record('F', o.arg(0), o.arg(1), o.arg(2)))
        o.stub_function(ASSERT, lambda o: 0 if o.arg(0) else self.record('A', o.arg(1), o.arg(2), o.arg(3)))
        p.probe_ar_fatal_hooks()
        self.loads = 0
        self.answers = {}

    def record(self, kind, code, m1, m2):
        text = lambda a: self.text(a) if a else None  # noqa: E731
        self.reports.append((kind, code & 0xffffffff, text(m1), text(m2)))
        return 0

    def original_globals(self):
        return [bytes(self.o.read(a, s)) for a, s in self.table]

    def port_globals(self):
        buf = ctypes.create_string_buffer(sum(s for _, s in self.table))
        self.probe.probe_mgs_dump(buf)
        out, k = [], 0
        for _, s in self.table:
            out.append(buf.raw[k:k + s])
            k += s
        return out

    def compare_globals(self, what):
        for (a, s), x, y in zip(self.table, self.original_globals(), self.port_globals()):
            if x != y:
                at = next(i for i in range(s) if x[i] != y[i])
                raise Fail(f'{what}: the global at {a:#x}, byte {at}: original {x[at:at + 8].hex()}, port '
                           f'{y[at:at + 8].hex()}')

    def load(self, name, content, what):
        (Path.cwd() / name).write_bytes(content)
        o, p = self.o, self.probe
        f = o.alloc(0x60)
        self.call(FIT_CTOR, ecx=f)
        pf = p.probe_fit_new()
        a = self.call(FIT_OPEN, ecx=f, args=(self.cstr(name), READ, 50))
        c = p.probe_fit_open(pf, name.encode('latin-1'), READ)
        if a != c or a != 0:
            raise Fail(f'{what}: open: original {a}, port {c}')
        self.reports = []
        p.probe_ar_fatals(ctypes.create_string_buffer(512))
        a = self.call(LOAD, args=(f, 0))
        c = p.probe_mgs_load(pf)
        if a != c:
            raise Fail(f'{what}: the answer: original {a}, port {c}')
        k, port = 0, []
        buf = ctypes.create_string_buffer(512)
        while p.probe_ar_fatal_report(k, buf, 512) >= 0:
            port.append(buf.value.decode('latin-1'))
            k += 1
        if len(port) != len(self.reports):
            raise Fail(f'{what}: reports: original {self.reports}, port {port}')
        for (kind, code, m1, m2), report in zip(self.reports, port):
            line = f'{code:08X} - {m1}' + (m2 or '')
            if line not in report:
                raise Fail(f'{what}: report: original {kind} {line!r}, port {report!r}')
        for r in self.reports:
            key = (r[0], r[2])
            self.answers[key] = self.answers.get(key, 0) + 1
        self.compare_globals(what)
        self.call(FIT_CLOSE, ecx=f)
        p.probe_fit_close(pf)
        p.probe_fit_delete(pf)
        (Path.cwd() / name).unlink()
        self.loads += 1
        self.answers[f'answer {a & 0xffffffff:#x}'] = self.answers.get(f'answer {a & 0xffffffff:#x}', 0) + 1
        return a


def redraw(lines, i, bounds, rng):
    """A copy of the file with every number of key line i (and the lines of its list after it) drawn anew."""
    out = list(lines)
    end = next((b for b in bounds if b > i), len(lines))
    for k in range(i, end):
        code, _, comment = lines[k].partition(b'//')
        head, eq, values = code.partition(b'=') if k == i else (b'', b'', code)

        def draw(m):
            v = m.group(0)
            if b'.' in v:
                return repr(round(rng.uniform(-100, 400), rng.choice((0, 1, 3)))).encode()
            return str(rng.choice((0, 1, 2, 3, -1, rng.randrange(-50, 120)))).encode()
        values = re.sub(rb'-?\d+(?:\.\d+)?', draw, values)
        out[k] = head + eq + values + (b'//' + comment if comment else b'')
    return out


def disc_text(b):
    o, p = b.o, b.probe
    found = archives()
    order = ('MISC.FST', 'MISSION.FST', 'ART.FST', 'TERRAIN.FST')
    o.uc.mem_map(HEAP + 0x1000000, 0x3000000)
    slots = o.alloc(4 * len(order))
    o.u32(FAST_FILES, slots)
    o.u32(NUM_FAST_FILES, 0)
    o.u32(MAX_FAST_FILES, len(order))
    p.probe_fastfiles_setup(len(order))
    for fst in order:
        x, y = b.call(FF_INIT, args=(b.cstr(str(found[fst])),)), p.probe_fastfile_init(str(found[fst]).encode())
        if x != y:
            raise Fail(f'FastFileInit {fst}: original {x}, port {y}')
    f = o.alloc(0x60)
    b.call(FIT_CTOR, ecx=f)
    pf = p.probe_fit_new()
    a = b.call(FIT_OPEN, ecx=f, args=(b.cstr(NAME), READ, 50))
    c = p.probe_fit_open(pf, NAME.encode(), READ)
    if a != 0 or c != 0:
        raise Fail(f'opening {NAME}: original {a}, port {c}')
    text = bytes(o.read(o.r32(f + 0x48), o.r32(f + 0x18)))
    b.call(FIT_CLOSE, ecx=f)
    p.probe_fit_close(pf)
    p.probe_fit_delete(pf)
    return text


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    rng = random.Random(114)
    scratch('test_mover_gs')
    t = MoverGs()
    try:
        text = disc_text(t)
        t.compare_globals('the globals before any load')
        before = t.original_globals()
        t.load('gs.fit', text, 'the disc\'s gamesys.fit')
        if t.original_globals() == before:
            raise Fail('the disc\'s gamesys.fit changed no global')
        lines = text.split(b'\n')
        keys = [i for i, l in enumerate(lines) if KEY.match(l.strip(b'\r'))]
        blocks = [i for i, l in enumerate(lines) if l.strip().startswith(b'[')]
        for i in keys:
            copy = lines[:i] + lines[i + 1:]
            t.load('gs.fit', b'\n'.join(copy), f'without line {i} ({lines[i].strip()[:40]!r})')
        for i in blocks:
            copy = list(lines)
            copy[i] = copy[i].replace(b'[', b'[x', 1)
            t.load('gs.fit', b'\n'.join(copy), f'block {lines[i].strip()!r} renamed')
        bounds = sorted(keys + blocks)
        for pas in range(3):
            for i in keys:
                t.load('gs.fit', b'\n'.join(redraw(lines, i, bounds, rng)), f'pass {pas}: line {i} redrawn')
        for r in range(rounds):
            copy = list(lines)
            for i in rng.sample(keys, rng.choice((0, 1, 1, 2, 3))):
                copy[i] = b''
            for i in rng.sample(keys, rng.randrange(0, 6)):
                m = re.match(rb'^(\s*\w+(?:\[\d+\])?\s+[^=]+=\s*)(.*?)(\r?)$', copy[i])
                if m and copy[i]:
                    vals = [v for v in re.split(rb'[\s,]+', m.group(2).strip()) if v]
                    new = []
                    for v in vals:
                        try:
                            if b'.' in v:
                                new.append(repr(round(rng.uniform(-100, 400), rng.choice((0, 1, 3)))).encode())
                            else:
                                new.append(str(rng.choice((0, 1, 2, 3, -1, rng.randrange(-50, 300)))).encode())
                        except ValueError:
                            new.append(v)
                    if rng.random() < 0.2 and len(new) > 1:
                        new = new[:-1]
                    copy[i] = m.group(1) + b','.join(new) + m.group(3)
            t.load('gs.fit', b'\n'.join(copy), f'round {r}')
        summary = ', '.join(f'{k}: {v}' for k, v in sorted(t.answers.items(), key=str))
        finish(True, f'PASS: loadMoverGameSystem on {t.loads} files, the globals and the reports the same ({summary})')
    except Fail as e:
        finish(False, f'FAIL: {e}')


main()
