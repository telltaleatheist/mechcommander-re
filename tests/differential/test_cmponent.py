"""The parts table (docs/objects.md, "The parts table"), against the original x86: Cmponent.cpp's MasterComponent and
its free functions.

    .venv/bin/python tests/differential/test_cmponent.py [rounds]

First initMasterComponentListEXCEL on the game's own table (data\\objects\\compbas.csv, read from MISC.FST through
the FastFiles on both sides), with the game's count and others (a short read, a file that isn't there) and random range and sensor factors; after each the answer, the globals and the list (floats within a
tolerance), and systemHeap byte for byte. Then multiplyMasterWeaponRanges with random factors, isOffensiveWeapon and
isDefensiveWeapon of every part, operator new and delete, destroy. Then random lines through initEXCEL on a part
filled with random bytes (each column a word the table uses, a number or another word; some columns empty, which
strtok skips; names too long for their field), then multiplyWeaponRanges: compared, the answer, the part's 0x84
bytes and the line (strtok's cuts).
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import FAST_FILES, FF_INIT, MAX_FAST_FILES, archives, s32  # noqa: E402
from original import finish  # noqa: E402
from terrain import Fail, Terrains  # noqa: E402

NEW, DELETE, DESTROY, INIT_EXCEL = 0x00655d80, 0x00655da0, 0x00655dc0, 0x00655dd0
OFFENSIVE, DEFENSIVE, MULTIPLY, INIT_LIST, MULTIPLY_ALL = 0x00656760, 0x00656780, 0x006567a0, 0x00656810, 0x00656a80
FORM_NAMES = 0x0078eb64
ARM_ID, LEG_ID, CLAN_AMS, IS_AMS = 0x0078ebb8, 0x0078ebbc, 0x0078ebc0, 0x0078ebc4
NUM_COMPONENTS, COMPONENT_LIST = 0x007dd050, 0x007dd054
SIZE = 0x84
FLOATS = (0x3c, 0x50, 0x54, 0x58, 0x5c, 0x68, 0x6c, 0x70, 0x74)  # where a part may hold a float
TABLE = 'data\\objects\\compbas.csv'

I32, U32, U8, F, P, S = ctypes.c_int32, ctypes.c_uint32, ctypes.c_uint8, ctypes.c_float, ctypes.c_void_p, \
    ctypes.c_char_p
SIGNATURES = {
    'probe_mc_init_list': ([S, I32, F, F], I32), 'probe_mc_globals': ([ctypes.POINTER(I32)], None),
    'probe_mc_set_ids': ([I32, I32], None), 'probe_mc_list': ([], P), 'probe_mc_set_list': ([P, I32], None),
    'probe_mc_init_excel': ([P, P, U8, F, F], I32), 'probe_mc_multiply': ([P, F], None),
    'probe_mc_multiply_all': ([F], None), 'probe_mc_offensive': ([P], I32), 'probe_mc_defensive': ([P], I32),
    'probe_mc_destroy': ([U32], None), 'probe_mc_new': ([], U32), 'probe_mc_delete': ([U32], None),
    'probe_ot_fastfile_slot': ([], None),
}
FORMS = ('Simple', 'Cockpit', 'Sensors', 'Actuator', 'Engine', 'HeatSink', 'Weapon', 'EnergyWeapon',
         'BallisticWeapon', 'MissileWeapon', 'Ammo', 'JumpJet', 'Case', 'LifeSupport', 'Gyroscope', 'PowerAmplifier',
         'ECM', 'Probe', 'Jammer', 'Bulk')
WORDS = ('Yes', 'No', 'Both', 'Clan', 'IS', 'SRM', 'LRM', 'ST', '1', 'na', 'undefined', 'yes', 'is', 'Engine')


def bits(f):
    return struct.unpack('<I', struct.pack('<f', f))[0]


def as_float(b, at):
    return struct.unpack_from('<f', b, at)[0]


class Parts(Terrains):
    def __init__(self):
        super().__init__()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o, p = self.o, self.probe
        # MISC.FST registered after the FastFiles before it (terrain.py's TERRAIN.FST), in a slot added on both sides:
        # the table is there.
        n = o.r32(MAX_FAST_FILES)
        slots = o.alloc(4 * (n + 1))
        for k in range(n):
            o.u32(slots + 4 * k, o.r32(o.r32(FAST_FILES) + 4 * k))
        o.u32(slots + 4 * n, 0)
        o.u32(FAST_FILES, slots)
        o.u32(MAX_FAST_FILES, n + 1)
        p.probe_ot_fastfile_slot()
        fst = str(archives()['MISC.FST'])
        a, c = self.call(FF_INIT, args=(self.cstr(fst),)), p.probe_fastfile_init(fst.encode())
        if a != c:
            raise SystemExit(f'FAIL: FastFileInit MISC.FST: original {a}, port {c}')
        self.compare_system_heap('MISC.FST registered')

    def globals(self):
        r32 = self.o.r32
        a = [s32(r32(NUM_COMPONENTS)), r32(COMPONENT_LIST)] + [s32(r32(g)) for g in (ARM_ID, LEG_ID, CLAN_AMS, IS_AMS)]
        out = (I32 * 6)()
        self.probe.probe_mc_globals(out)
        c = list(out)
        c[1] &= 0xffffffff
        return a, c

    def compare_part(self, what, a, c):
        """Two parts' bytes: equal, or a float within a tolerance (the CRT's atof may differ in the last bit)."""
        if a == c:
            return
        for k in range(SIZE):
            if a[k] == c[k]:
                continue
            at = k & ~3
            if at in FLOATS:
                x, y = as_float(a, at), as_float(c, at)
                if x == y or abs(x - y) <= 1e-6 * max(abs(x), abs(y)):
                    continue
            raise Fail(f'{what}: +{k:#x} differs: original {a[at:at + 8].hex()}, port {c[at:at + 8].hex()}')

    def compare_list(self, what):
        a, c = self.globals()
        self.check(f'{what}: count, list, arm, leg, Clan AMS, IS AMS', a, c)
        count, at = a[0], a[1]
        mask = []
        if at and count > 0:
            port = ctypes.string_at(self.probe.probe_mc_list(), count * SIZE)
            orig = self.o.read(at, count * SIZE)
            for i in range(count):
                self.compare_part(f'{what}: part {i}', orig[i * SIZE:(i + 1) * SIZE], port[i * SIZE:(i + 1) * SIZE])
            mask = [(at, count * SIZE)]
        self.compare_user_heap(f'{what}: systemHeap', self.sys_orig, self.sys_port)
        self.heap_memory(f'{what}: systemHeap', self.sys_orig, self.sys_port, mask + self.free_blocks(self.sys_orig))
        return count, at

    def load_list(self, rng, name, count):
        rf, sf = rng.choice((1.0, rng.uniform(0.1, 4.0))), rng.choice((1.0, rng.uniform(0.1, 4.0)))
        what = f'initMasterComponentListEXCEL({name!r}, {count}, {rf}, {sf})'
        a = self.call(INIT_LIST, args=(self.cstr(name), count, bits(rf), bits(sf)))
        c = self.probe.probe_mc_init_list(name.encode('latin-1'), count, rf, sf)
        self.check(f'{what}: answer', a, c)
        self.compare_list(what)
        return a

    def list_checks(self, rng):
        o, p = self.o, self.probe
        for _ in range(3):
            f = rng.choice((1.0, 0.5, rng.uniform(0.05, 6.0), rng.uniform(-3, 3)))
            self.call(MULTIPLY_ALL, args=(bits(f),))
            p.probe_mc_multiply_all(f)
            self.compare_list(f'multiplyMasterWeaponRanges({f})')
        count, at = self.compare_list('the list')
        base = p.probe_mc_list()
        for i in range(count):
            for fn, pfn, name in ((OFFENSIVE, p.probe_mc_offensive, 'isOffensiveWeapon'),
                                  (DEFENSIVE, p.probe_mc_defensive, 'isDefensiveWeapon')):
                self.check(f'part {i}: {name}', self.call(fn, ecx=at + i * SIZE), pfn(base + i * SIZE))

    def new_delete(self, rng):
        a = self.call(NEW, args=(SIZE,)) & 0xffffffff
        c = self.probe.probe_mc_new()
        self.check('operator new: the block', a, c)
        self.call(DESTROY, ecx=a)
        self.probe.probe_mc_destroy(c)
        self.compare_list('after operator new')
        self.call(DELETE, args=(a,))
        self.probe.probe_mc_delete(c)
        self.compare_list('after operator delete')

    # Random lines.
    def number(self, rng, real=False):
        k = rng.randrange(8)
        if k == 0:
            return str(rng.randint(-2**31, 2**31 - 1))
        if k == 1:
            return str(rng.randint(-300, 300))
        if k == 2:
            return f'{rng.uniform(-1000, 1000):.{rng.randrange(7)}f}'
        if k == 3:
            return rng.choice(('.5', '2.', '1e3', '-0', '3.25e-2', '12abc', ' 7', '+4', '1e'))
        if k == 4 and real:
            return f'{rng.uniform(-1e6, 1e6):.9g}'
        return str(rng.randint(0, 40))

    def column(self, rng, real=False):
        k = rng.randrange(10)
        if k < 6:
            return self.number(rng, real)
        if k < 9:
            return rng.choice(WORDS)
        return ''.join(rng.choice('abcXYZ -/') for _ in range(rng.randint(1, 8))).strip() or 'x'

    def name(self, rng):
        n = rng.choice((rng.randint(1, 40), 29, 30, 31, 14, 15, 16))
        return ''.join(rng.choice('ABCDEFGHIJ klmnopq-/()0123') for _ in range(n)).strip() or 'N'

    def line(self, rng):
        cols = [self.number(rng)]
        cols.append('undefined' if rng.random() < 0.05 else self.name(rng))
        cols.append(self.name(rng))
        cols.append(rng.choice(FORMS) if rng.random() < 0.92 else rng.choice(('undefined', 'Lasers', 'ecm', 'na')))
        cols += [self.number(rng), self.number(rng), self.number(rng, True), self.number(rng)]
        cols += [rng.choice(('No', 'Yes', 'No', self.number(rng))) for _ in range(8)]
        cols += [rng.choice(('Yes', 'No', 'na')), rng.choice(('Yes', 'No'))]
        cols.append(rng.choice(('Both', 'Clan', 'IS', 'None', '0', 'clan')))
        cols.append(rng.choice(('Yes', 'No')))
        cols += [self.number(rng), self.number(rng), self.number(rng, True)]
        # The form's own: up to 13 (a weapon's), each a number or a word, the missile type mostly one of the four.
        own = [self.column(rng, True) for _ in range(13 + rng.randrange(4))]
        if rng.random() < 0.8:
            own[4] = rng.choice(('SRM', 'LRM', 'ST', '1', '0', 'na'))
        cols += own
        # Empty columns (which strtok skips) and ones before the line's start.
        out = []
        for c in cols:
            while rng.random() < 0.06:
                out.append('')
            out.append(c)
        return ','.join(out)

    def random_parts(self, rng, rounds):
        o, p = self.o, self.probe
        orig, port = o.alloc(SIZE), (ctypes.c_uint8 * SIZE)()
        orig_line, port_line = o.alloc(1024), (ctypes.c_uint8 * 1024)()
        answers = {}
        for r in range(rounds):
            fill = bytes(rng.randrange(256) for _ in range(SIZE))
            o.write(orig, fill)
            ctypes.memmove(port, fill, SIZE)
            text = self.line(rng).encode('latin-1')
            o.write(orig_line, text + b'\0')
            ctypes.memmove(port_line, text + b'\0', len(text) + 1)
            rf = rng.choice((1.0, rng.uniform(0.05, 5.0)))
            sf = rng.choice((1.0, rng.uniform(0.05, 5.0)))
            ident = rng.randrange(256)
            what = f'round {r}: initEXCEL({text.decode("latin-1")!r}, {ident}, {rf}, {sf})'
            a = self.call(INIT_EXCEL, ecx=orig, args=(orig_line, ident, bits(rf), bits(sf)))
            c = p.probe_mc_init_excel(ctypes.addressof(port), ctypes.addressof(port_line), ident, rf, sf)
            self.check(f'{what}: answer', a, c)
            answers[a] = answers.get(a, 0) + 1
            self.compare_part(what, o.read(orig, SIZE), bytes(port))
            self.check(f'{what}: the line after', o.read(orig_line, len(text) + 1), bytes(port_line)[:len(text) + 1])
            if rng.random() < 0.5:
                f = rng.choice((1.0, rng.uniform(0.05, 6.0), rng.uniform(-40, 40)))
                self.call(MULTIPLY, ecx=orig, args=(bits(f),))
                p.probe_mc_multiply(ctypes.addressof(port), f)
                self.compare_part(f'{what}: multiplyWeaponRanges({f})', o.read(orig, SIZE), bytes(port))
            # isOffensive and isDefensive against ids that are and aren't this part's.
            ids = (rng.choice((s32(o.r32(orig)), rng.randint(-5, 300))), rng.choice((s32(o.r32(orig)), -1, 106)))
            o.u32(CLAN_AMS, ids[0] & 0xffffffff)
            o.u32(IS_AMS, ids[1] & 0xffffffff)
            p.probe_mc_set_ids(*ids)
            self.check(f'{what}: isOffensiveWeapon', self.call(OFFENSIVE, ecx=orig),
                       p.probe_mc_offensive(ctypes.addressof(port)))
            self.check(f'{what}: isDefensiveWeapon', self.call(DEFENSIVE, ecx=orig),
                       p.probe_mc_defensive(ctypes.addressof(port)))
        # Every answer seen: 0, -1 (a form not in the table) and -2 (Weapon).
        self.check('the answers seen', [0, -1, -2], sorted(answers, reverse=True))
        print(f'  {rounds} random lines: answers {answers}')


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 5000
    rng = random.Random(62)
    t = Parts()
    try:
        # The game's table as the game reads it (count 0xff), then a short read and a file that isn't there. (A
        # count past the table's end crashes the original: readLine never gives 0, and the empty line is parsed
        # through a null pointer; the port's guard, FIX (A), is in initEXCEL.)
        for name, count in ((TABLE, 0xff), (TABLE, 10), ('data\\objects\\nothere.csv', 4),
                            (TABLE, 0xff)):
            t.load_list(rng, name, count)
            t.list_checks(rng)
        t.new_delete(rng)
        t.random_parts(rng, rounds)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    finish(True, 'parts table: the list, its weapons\' ranges, new and delete, and random lines all match')


if __name__ == '__main__':
    main()
