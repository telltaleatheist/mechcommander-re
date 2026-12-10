"""The mission's result writers (logistics\\misslog.cpp, docs/logistics.md, MC1-229) against the original x86:
MissionLogisticsBridge::missionResultsMechProfileWriter (0x00711cd0), ...VehicleProfileWriter (0x00712380),
...WarriorProfileWriter (0x007127b0), ...StartingFitWriter (0x007111e0) and destroyAllFITFiles (0x00711140).

    .venv/bin/python tests/differential/test_misslog.py [rounds]

Each side gets the same objects made from the same numbers (the original's in its own layout in the emulator, with
tiny routines in a vtable for getObjectType, getTonnage, getAlignment and getSalvage; the port's through
tests/probe_misslog.cpp), writes into a folder of its own, and the files must be the same bytes with the same results.
Mechs and vehicles with random armor, structure, critical spaces and inventories (floats from below zero to past 255,
the byte the files hold wraps as _ftol's does), pilots with every order code and state, a mech that has no pilot, and
the starting FIT on random worlds: the scenario's pilots (a mech of the home side or not, this machine's or not, not
yet won or not), the Inner Sphere's list, the tactical map's salvage (mechs, other objects and component lists), both
planets and every scenarioResult from 0 to 5: the packet file it makes (every packet) and the files it leaves, the
mechs it marks as won. A folder that is not there (the first file fails to create) and destroyAllFITFiles on a
folder of files (.fit, .FIT, other names, a folder named .fit).
"""
import ctypes
import os
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import s32, scratch  # noqa: E402
from original import finish  # noqa: E402
from packfiles import Fits  # noqa: E402
from terrain import f32  # noqa: E402

CFLTCVT_INIT = 0x0075f92b
START, MECH, VEHICLE, WARRIOR = 0x007111e0, 0x00711cd0, 0x00712380, 0x007127b0
DESTROY_ALL = 0x00711140
FINDFIRST, FINDNEXT, FINDCLOSE, PRINTF = 0x00761d90, 0x00761e5a, 0x00761f1f, 0x00760d41
SAVE_TEMP, SAVE_PATH = 0x0079451c, 0x007aa828
SCENARIO, HOME_TEAM, IS_MECH_LIST, TAC_MAP, CUR_PLANET, SCENARIO_RESULT, MISSION = (
    0x00809404, 0x007e4944, 0x007e3720, 0x00809ef4, 0x00807fe8, 0x00809408, 0x008087a8)
COMPONENT_IDS = []  # componentId (0x0079f9d4), read from the original
D, P, I32, U32 = ctypes.c_double, ctypes.c_void_p, ctypes.c_int32, ctypes.c_uint32
PD = ctypes.POINTER(D)
CHARS = ctypes.POINTER(ctypes.c_char_p)
SIGNATURES = {
    'probe_ml_mech': ([PD, CHARS], P), 'probe_ml_vehicle': ([PD, CHARS], P), 'probe_ml_warrior': ([PD, CHARS, P], P),
    'probe_ml_paths': ([ctypes.c_char_p, ctypes.c_char_p], None),
    'probe_ml_world': ([I32, ctypes.POINTER(P), ctypes.POINTER(I32), I32, I32, I32, ctypes.POINTER(P), I32,
                        ctypes.POINTER(P), I32, I32], None),
    'probe_ml_write': ([I32, ctypes.c_char_p, P, I32], I32), 'probe_ml_notmine': ([P], I32), 'probe_ml_destroy_all': ([ctypes.c_char_p], None),
}


class Case:
    def __init__(self):
        self.b = Fits()
        b = self.b
        self.o, self.p = b.o, b.probe
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.p, name)
            fn.argtypes, fn.restype = args, res
        b.call(CFLTCVT_INIT)
        self.folder = scratch('test_misslog')
        for side in ('orig', 'port'):
            (self.folder / side / 'temp').mkdir(parents=True)
            (self.folder / side / 'save').mkdir(parents=True)
        o = self.o
        o.write(SAVE_TEMP, b'orig/temp/\0')
        o.write(SAVE_PATH, b'orig/save/\0')
        self.p.probe_ml_paths(b'port/temp/', b'port/save/')
        self.printed = 0

        def printf(o_):
            self.printed += 1
            return 0
        o.stub_function(PRINTF, printf)
        # The vtable's four slots: getObjectType (+0x10, the type at +0x14), getTonnage (+0x14c, the float at +0x38),
        # getAlignment (+0x174, +0x34), getSalvage (+0x188, +0x6c).
        self.vtable = o.alloc(0x400)
        o.write(self.vtable, bytes(0x400))
        for slot, code in ((0x10, b'\x8b\x41\x14\xc3'), (0x14c, b'\xd9\x41\x38\xc3'), (0x174, b'\x8b\x41\x34\xc3'),
                           (0x188, b'\x8b\x41\x6c\xc3')):
            o.u32(self.vtable + slot, o.code(code))
        self.keep = []  # (the port's strings must outlive the calls)
        self.finds = {}
        self.stub_find()

    def stub_find(self):
        """_findfirst, _findnext and _findclose over the current folder, as Windows lists it (names matched without
        regard to case); a _finddata_t's name at +0x14."""
        o = self.o

        def findfirst(o_):
            pattern = self.text(o_.arg(0)).replace('\\', '/')
            folder, _, mask = pattern.rpartition('/')
            names = []
            if mask == '*.fit':
                try:
                    names = sorted(n for n in os.listdir(folder or '.') if n.lower().endswith('.fit'))
                except OSError:
                    names = []
            if not names:
                return 0xffffffff
            handle = len(self.finds) + 1
            self.finds[handle] = names
            self.fill(o_.arg(1), self.finds[handle].pop(0))
            return handle

        def findnext(o_):
            names = self.finds.get(o_.arg(0), [])
            if not names:
                return 0xffffffff
            self.fill(o_.arg(1), names.pop(0))
            return 0

        o.stub_function(FINDFIRST, findfirst)
        o.stub_function(FINDNEXT, findnext)
        o.stub_function(FINDCLOSE, lambda o_: 0)

    def fill(self, at, name):
        self.o.write(at, bytes(0x118))
        self.o.write(at + 0x14, name.encode('latin-1') + b'\0')

    def text(self, addr):
        return self.b.text(addr)

    def cstr(self, s):
        return self.b.cstr(s)

    def alloc(self, data):
        a = self.o.alloc(max(len(data), 4))
        self.o.write(a, bytes(data))
        return a


# ---------------------------------------------------------------- the objects
def rand_float(rng, lo=-40.0, hi=300.0):
    return f32(rng.choice((0.0, 0.5, 1.0, 255.0, 255.9, 256.0, 256.7, -0.5, -1.5, rng.uniform(lo, hi),
                           rng.uniform(0, 100))))


def rand_text(rng, n=12):
    return ''.join(rng.choice('abcdefghijklmnopqrstuvwxyz _-0123456789') for _ in range(rng.randrange(0, n)))


def new_mover(rng, alignment, vehicle=False):
    d = {
        'objectClass': 2 if not vehicle else 6,
        'status': rng.choice((0, 1, 2, 3, 5, 200, 255, 300)), 'type': rng.randrange(0, 400),
        'alignment': alignment, 'local': rng.choice((0, 1, 5, -1, 3)), 'notMine': rng.choice((0, 0, 1)),
        'tonnage': f32(rng.choice((20.0, 35.5, 50.0, 100.0, rng.uniform(5, 100)))),
        'engineTonnage': f32(rng.uniform(1, 30)), 'rating': rng.choice((0, 100, 255, rng.randrange(0, 4000000000))),
        'speed': rand_float(rng, 0, 300), 'armorType': rng.randrange(0, 256), 'armorTonnage': f32(rng.uniform(0, 20)),
        'numOther': rng.randrange(0, 5), 'numWeapons': rng.randrange(0, 5), 'numAmmos': rng.randrange(0, 4),
        'desc': rng.randrange(-5, 99999), 'nameIdx': rng.randrange(-5, 99999),
        'ifaceName': rand_text(rng), 'icon': rand_text(rng, 0x1d),
        'salvage': [(rng.randrange(0, 60), rng.randrange(0, 256)) for _ in range(rng.choice((0, 0, 1, 3, 6)))],
    }
    n = d['numOther'] + d['numWeapons'] + d['numAmmos']
    d['items'] = [(rng.randrange(0, 256), rng.choice((0, 1, 2, 255)), rng.choice((0, 1, 20, 32767, -1, -32768, 100)))
                  for _ in range(n)]
    return d


def new_mech(rng, alignment):
    d = new_mover(rng, alignment)
    d['objectClass'] = rng.choice((2, 2, 2, 8))
    d['pilotId'] = rng.choice((-1, -1, 0, 3, 17, -8, 100000))
    d['variant'] = rng.randrange(-5, 99)
    d['ifaceString'] = rand_text(rng, 20)
    d['plates'] = [(rand_float(rng, -5, 300), rng.randrange(0, 256)) for _ in range(11)]
    d['body'] = [(rng.randrange(0, 256), rand_float(rng, -5, 300), rng.randrange(0, 256)) for _ in range(8)]
    d['spaces'] = [[(rng.choice((0xff, 0xff, rng.randrange(0, 40))), rng.choice((0, 0, 0, 1, 2, 257, -1)))
                    for _ in range(12)] for _ in range(8)]
    return d


def new_vehicle(rng, alignment):
    d = new_mover(rng, alignment, True)
    d['crew'] = rand_text(rng, 20)
    d['structure'] = [rand_float(rng, -5, 300) for _ in range(5)]
    d['plates'] = [(rand_float(rng, -5, 300), rng.randrange(0, 256)) for _ in range(5)]
    return d


def common_words(d):
    return [d['objectClass'], d['status'], d['type'], d['alignment'], d['local'], d['notMine'], d['tonnage'],
            d['engineTonnage'], d['rating'], d['speed'], d['armorType'], d['armorTonnage'], d['numOther'],
            d['numWeapons'], d['numAmmos']]


def salvage_words(d):
    out = [len(d['salvage'])]
    for a, c in d['salvage']:
        out += [a, c]
    return out


def mech_words(d, n_spaces):
    v = common_words(d) + [d['pilotId'], d['desc'], d['nameIdx'], d['variant']]
    for cur, mx in d['plates']:
        v += [cur, mx]
    for c, cur, hot in d['body']:
        v += [c, cur, hot]
    items = []
    for it in d['items']:
        items += list(it)
    v += items + [0] * (180 - len(items))
    for k in range(8):
        for item, f04 in d['spaces'][k]:
            v += [item, f04]
    v += salvage_words(d)
    return v


def vehicle_words(d):
    v = common_words(d) + [d['desc'], d['nameIdx']] + d['structure']
    for cur, mx in d['plates']:
        v += [cur, mx]
    items = []
    for it in d['items']:
        items += list(it)
    v += items + [0] * (80 - len(items))
    v += salvage_words(d)
    return v


def dbl(v):
    return (D * len(v))(*[float(x) for x in v])


def strs(*s):
    arr = (ctypes.c_char_p * len(s))(*[x.encode('latin-1') for x in s])
    return arr


def orig_item(c, o, kind, d, n_spaces):
    """The original's block for a mover (mech 0x958 bytes, vehicle 0x948), its parts allocated beside it."""
    size = 0x960
    a = o.alloc(size)
    o.write(a, bytes(size))
    o.u32(a, c.vtable)
    o.u32(a + 4, d['objectClass'])
    o.u32(a + 0x14, c.alloc(struct.pack('<2I', 0, d['type'] & 0xffffffff)))
    o.u32(a + 0x30, d['status'] & 0xffffffff)
    o.u32(a + 0x34, d['alignment'] & 0xffffffff)
    o.write(a + 0x38, struct.pack('<f', d['tonnage']))
    if d['salvage']:
        nodes = 0
        for sid, cnt in reversed(d['salvage']):
            nodes = c.alloc(struct.pack('<BBHI', sid, cnt, 0, nodes))
        o.u32(a + 0x6c, nodes)
    o.u32(a + 0xc4, c.alloc(d['ifaceName'].encode('latin-1') + b'\0'))
    o.write(a + 0xc8, d['icon'].encode('latin-1')[:0x23] + b'\0')
    o.write(a + 0x104, bytes([d['armorType']]) + bytes(3) + struct.pack('<f', d['armorTonnage']))
    o.write(a + 0x118, bytes([d['numOther'], d['numWeapons'], d['numAmmos']]))
    o.write(a + 0x168, struct.pack('<fI', d['engineTonnage'], d['rating'] & 0xffffffff))
    o.write(a + 0x178, struct.pack('<f', d['speed']))
    o.u32(a + 0x1d8, d['local'] & 0xffffffff)
    inv = bytearray()
    for mid, faces, amount in d['items']:
        item = bytearray(0x1c)
        item[0] = mid
        item[8] = faces
        struct.pack_into('<h', item, 0xc, amount)
        inv += item
    o.u32(a + 0x114, c.alloc(bytes(inv) if inv else bytes(0x1c)))
    if kind == 'mech':
        o.u32(a + 0x938, c.alloc(d['ifaceString'].encode('latin-1') + b'\0'))
        o.u32(a + 0x93c, d['pilotId'] & 0xffffffff)
        o.u32(a + 0x944, d['notMine'])
        o.write(a + 0x94c, struct.pack('<3i', d['desc'], d['nameIdx'], d['variant']))
        body = bytearray()
        for k, (case, cur, hot) in enumerate(d['body']):
            spaces = b''.join(struct.pack('<BBHi', item, 0, 0, f04) for item, f04 in d['spaces'][k])
            loc = bytearray(0x14)
            loc[0] = case
            struct.pack_into('<If', loc, 8, c.alloc(spaces), cur)
            loc[0x10] = hot
            body += loc
        o.u32(a + 0xf8, c.alloc(bytes(body)))
        o.u32(a + 0x10c, c.alloc(b''.join(struct.pack('<fBBBB', cur, mx, 0, 0, 0) for cur, mx in d['plates'])))
    else:
        o.u32(a + 0x928, c.alloc(d['crew'].encode('latin-1') + b'\0'))
        o.u32(a + 0x92c, d['notMine'])
        o.write(a + 0x93c, struct.pack('<2i', d['desc'], d['nameIdx']))
        body = bytearray()
        for cur in d['structure']:
            loc = bytearray(0x14)
            struct.pack_into('<f', loc, 0xc, cur)
            body += loc
        o.u32(a + 0xf8, c.alloc(bytes(body)))
        o.u32(a + 0x10c, c.alloc(b''.join(struct.pack('<fBBBB', cur, mx, 0, 0, 0) for cur, mx in d['plates'])))
    return a


def port_item(c, kind, d, n_spaces):
    if kind == 'mech':
        return c.p.probe_ml_mech(dbl(mech_words(d, n_spaces)), strs(d['ifaceName'], d['ifaceString'], d['icon']))
    return c.p.probe_ml_vehicle(dbl(vehicle_words(d)), strs(d['ifaceName'], d['crew'], d['icon']))


def new_pilot(rng, alignment):
    return {
        'paint': rng.randrange(-3, 99), 'state': rng.choice((0, 1, 2, 3, 4, 5, 6, 7)), 'notMine': rng.choice((0, 0, 1)),
        'desc': rng.randrange(-5, 99999), 'nameIdx': rng.randrange(-5, 99999),
        'prof': rng.randrange(-128, 128), 'decorum': rng.randrange(-128, 128), 'courage': rng.randrange(-128, 128),
        'aggr': rng.randrange(-128, 128), 'levels': [rand_float(rng, -5, 300) for _ in range(4)],
        'orig': [rng.randrange(-128, 128) for _ in range(4)], 'latest': [rng.randrange(-128, 128) for _ in range(4)],
        'points': [f32(rng.uniform(-10, 300)) for _ in range(4)], 'wounds': rand_float(rng, -5, 300),
        'alignment': alignment, 'order': rng.choice((0, 0, 4, 0x10, 0x11, 0x13)),
        'texts': [rand_text(rng, 20) for _ in range(6)],
    }


def pilot_words(d):
    return ([d['paint'], d['state'], d['notMine'], d['desc'], d['nameIdx'], d['prof'], d['decorum'], d['courage'],
             d['aggr']] + d['levels'] + d['orig'] + d['latest'] + d['points'] + [d['wounds'], d['alignment'],
                                                                                    d['order']])


def orig_pilot(c, d, vehicle):
    o = c.o
    a = o.alloc(0x1e5c)
    o.write(a, bytes(0x1e5c))
    for k, off in enumerate((0, 4, 8, 0xc, 0x10, 0x14)):
        o.u32(a + off, c.alloc(d['texts'][k].encode('latin-1') + b'\0'))
    o.u32(a + 0x1c, d['paint'] & 0xffffffff)
    o.write(a + 0x25, struct.pack('<b', d['prof']))
    o.write(a + 0x27, struct.pack('<b', d['decorum']))
    o.write(a + 0x29, struct.pack('<bb', d['aggr'], d['courage']))
    o.write(a + 0x2c, struct.pack('<f', d['wounds']))
    o.u32(a + 0x34, d['state'])
    o.u32(a + 0x5c, d['notMine'])
    o.u32(a + 0x64, vehicle)
    o.write(a + 0x68, struct.pack('<b', d['alignment']))
    o.write(a + 0xf4, struct.pack('<4f', *d['levels']))
    o.write(a + 0x104, struct.pack('<4f', *d['points']))
    o.write(a + 0x114, struct.pack('<4b', *d['orig']))
    o.write(a + 0x118, struct.pack('<4b', *d['latest']))
    o.write(a + 0x11c, struct.pack('<2i', d['desc'], d['nameIdx']))
    o.u32(a + 0x94c + 0x18, d['order'])
    return a


def port_pilot(c, d, vehicle):
    return c.p.probe_ml_warrior(dbl(pilot_words(d)), strs(*d['texts']), vehicle)


# ---------------------------------------------------------------- compare
def both(what, a, c):
    if a != c:
        finish(False, f'FAIL: {what}: original {a!r}, port {c!r}')


def files_of(folder):
    return {p.name: p.read_bytes() for p in sorted(Path(folder).iterdir()) if p.is_file()}


def compare_folder(what, c, sub):
    a, b = files_of(c.folder / 'orig' / sub), files_of(c.folder / 'port' / sub)
    if a.keys() != b.keys():
        finish(False, f'FAIL: {what}: the files left in {sub}: original {sorted(a)}, port {sorted(b)}')
    for name in a:
        if a[name] != b[name]:
            at = next((i for i in range(min(len(a[name]), len(b[name]))) if a[name][i] != b[name][i]),
                      min(len(a[name]), len(b[name])))
            finish(False, f'FAIL: {what}: {name} differs from byte {at}: original {a[name][max(0, at - 30):at + 40]!r}, '
                          f'port {b[name][max(0, at - 30):at + 40]!r}')
    return len(a)


def clear(c):
    for side in ('orig', 'port'):
        for sub in ('temp', 'save'):
            for p in (c.folder / side / sub).iterdir():
                p.rmdir() if p.is_dir() else p.unlink()


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 150
    rng = random.Random(229)
    c = Case()
    o, p, b = c.o, c.p, c.b
    counts = {}

    def count(k, n=1):
        counts[k] = counts.get(k, 0) + n

    n_spaces = [s32(o.r32(0x00790bdc + 4 * k)) for k in range(8)]
    if max(n_spaces) > 12:
        finish(False, f'FAIL: the critical spaces of a location: {n_spaces}')
    COMPONENT_IDS.extend(o.read(0x0079f9d4, 50))
    # The profile writers, one object at a time.
    for r in range(rounds):
        name = f'prof{r}'
        d = new_mech(rng, rng.choice((1, -1)))
        a, q = orig_item(c, o, 'mech', d, n_spaces), port_item(c, 'mech', d, n_spaces)
        salvaged = rng.choice((0, 1))
        c.printed = 0
        ra = b.call(MECH, ecx=0, args=(c.cstr(name), a, salvaged))
        rp = p.probe_ml_write(1, name.encode(), q, salvaged)
        both(f'mech {r}: result', ra, rp)
        count('mech profiles')
        count('critical spaces with a second number', c.printed)
        d = new_vehicle(rng, rng.choice((1, -1)))
        a, q = orig_item(c, o, 'vehicle', d, n_spaces), port_item(c, 'vehicle', d, n_spaces)
        both(f'vehicle {r}: result', b.call(VEHICLE, ecx=0, args=(c.cstr(name + 'v'), a)),
             p.probe_ml_write(2, (name + 'v').encode(), q, 0))
        count('vehicle profiles')
        d = new_pilot(rng, rng.choice((1, -1)))
        a, q = orig_pilot(c, d, 0), port_pilot(c, d, None)
        both(f'pilot {r}: result', b.call(WARRIOR, ecx=0, args=(c.cstr(name + 'w'), a)),
             p.probe_ml_write(3, (name + 'w').encode(), q, 0))
        count('pilot profiles')
        count('files compared', compare_folder(f'round {r}', c, 'temp'))
        clear(c)

    # A profile written where the folder is not there: the same result, nothing made.
    for kind, addr in ((0, START), (1, MECH), (3, WARRIOR)):
        if kind == 0:
            ra = b.call(addr, ecx=0, args=(c.cstr('nowhere/x'),))
            rp = p.probe_ml_write(0, b'nowhere/x', None, 0)
            both('a missing folder, the starting FIT', ra, rp)
            count('writers that failed to create')
            continue
        if kind == 1:
            d = new_mech(rng, 1)
            a, q = orig_item(c, o, 'mech', d, n_spaces), port_item(c, 'mech', d, n_spaces)
        else:
            d = new_pilot(rng, 1)
            a, q = orig_pilot(c, d, 0), port_pilot(c, d, None)
        ra = b.call(addr, ecx=0, args=(c.cstr('nowhere/x'), a) + ((0,) if kind == 1 else ()))
        rp = p.probe_ml_write(kind, b'nowhere/x', q, 0)
        both(f'a missing folder, kind {kind}', ra, rp)
        count('writers that failed to create')

    # The starting FIT on random worlds.
    for r in range(rounds):
        alignment = rng.choice((1, -1))
        n = rng.randrange(0, 7)
        mechs = [new_mech(rng, alignment if rng.random() < 0.7 else -alignment) for _ in range(rng.randrange(0, 6))]
        salvage = []
        for _ in range(rng.randrange(0, 5)):
            kind = rng.choice(('mech', 'mech', 'vehicle', None))
            if kind == 'mech':
                salvage.append(('mech', new_mech(rng, rng.choice((1, -1)))))
            elif kind == 'vehicle':
                salvage.append(('vehicle', new_vehicle(rng, rng.choice((1, -1)))))
            else:
                salvage.append((None, None))
        # (the salvage list's components: ids from the table, so the counts add up)
        for _, sd in salvage:
            if sd is not None:
                sd['salvage'] = [(rng.choice(COMPONENT_IDS + [13, 100, 144, 144]), rng.randrange(0, 5))
                                 for _ in range(rng.choice((0, 1, 3, 6)))]
        pilots = []
        for _ in range(n):
            # a pilot's mech: the list's, or one of its own, or none of the home side's
            vehicle = rng.choice(mechs) if mechs and rng.random() < 0.7 else new_mech(rng, rng.choice((1, -1)))
            pilots.append((new_pilot(rng, alignment if rng.random() < 0.8 else -alignment), vehicle))
        result = rng.choice((0, 1, 3, 4, 5, 9))
        planet = rng.choice((0, 1, 2, 7))
        objectives = [(rng.choice((0, 1, 1, 2)), rng.choice((0, 100, 250, 5000))) for _ in range(9)]
        over = rng.choice((0, 0, 1))
        name = f'start{r}'
        # The two sides' objects.
        oa = {}
        pa = {}

        mech_objects = []

        def made(d, kind):
            if id(d) not in oa:
                oa[id(d)] = orig_item(c, o, kind, d, n_spaces)
                pa[id(d)] = port_item(c, kind, d, n_spaces)
                if kind == 'mech':
                    mech_objects.append((oa[id(d)], pa[id(d)]))
            return oa[id(d)], pa[id(d)]

        o_pilots, p_pilots = [], []
        for pd, vd in pilots:
            va, vp = made(vd, 'mech')
            o_pilots.append(orig_pilot(c, pd, va))
            p_pilots.append(port_pilot(c, pd, vp))
        o_list, p_list = [made(d, 'mech') for d in mechs], None
        o_salvage = []
        p_salvage = []
        for kind, d in salvage:
            if d is None:
                # (a salvage object that is not a mech: a vehicle with no salvage list of its own)
                d = new_vehicle(rng, 1)
                d['salvage'] = [(rng.choice(COMPONENT_IDS), rng.randrange(0, 5)) for _ in range(rng.choice((0, 2)))]
                kind = 'vehicle'
            xa, xp = made(d, kind)
            o_salvage.append(xa)
            p_salvage.append(xp)
        # Link the original's mech list through +0x10, and build its world.
        for k, (xa, _) in enumerate(o_list):
            o.u32(xa + 0x10, o_list[k + 1][0] if k + 1 < len(o_list) else 0)
        node = o.alloc(0x18)
        o.write(node, bytes(0x18))
        o.u32(node + 0xc, o_list[0][0] if o_list else 0)
        o.u32(IS_MECH_LIST, node)
        team = o.alloc(0x20)
        o.write(team, bytes(0x20))
        o.u32(team + 8, alignment & 0xffffffff)
        o.u32(HOME_TEAM, team)
        table = o.alloc(4 * (n + 2))
        o.write(table, bytes(4 * (n + 2)))
        for k, a in enumerate(o_pilots):
            o.u32(table + 4 * (k + 1), a)
        objs = bytearray(9 * 0x70)
        for k, (status, res) in enumerate(objectives):
            struct.pack_into('<I', objs, 0x70 * k + 0x58, status)
            struct.pack_into('<i', objs, 0x70 * k + 0x68, res)
        scenario = o.alloc(0x300)
        o.write(scenario, bytes(0x300))
        o.u32(scenario + 0x214, n)
        o.u32(scenario + 0x218, table)
        o.u32(scenario + 0x248, c.alloc(bytes(objs)))
        o.write(scenario + 0x160, b'mlscript\0')
        o.u32(SCENARIO, scenario)
        mission = o.alloc(0x100)
        o.write(mission, bytes(0x100))
        o.u32(mission + 0x44, over)
        o.u32(MISSION, mission)
        tmap = o.alloc(0x900)
        o.write(tmap, bytes(0x900))
        o.u32(tmap + 0x5a8, len(o_salvage))
        for k, xa in enumerate(o_salvage):
            o.u32(tmap + 0x5ac + 4 * k, xa)
        o.u32(TAC_MAP, tmap)
        o.u32(CUR_PLANET, planet)
        o.u32(SCENARIO_RESULT, result)
        flat = [x for ob in objectives for x in ob]
        p.probe_ml_world(n, (P * max(n, 1))(*p_pilots), (I32 * 18)(*flat), over, alignment, len(o_list),
                         (P * max(len(o_list), 1))(*[x[1] for x in o_list]), len(p_salvage),
                         (P * max(len(p_salvage), 1))(*p_salvage), planet, result)
        # (every seventh world: a folder where a packet's file goes, so that file can't be made)
        trap = f'tpak{rng.randrange(0, 3)}.fit' if r % 7 == 3 else None
        if trap:
            for side in ('orig', 'port'):
                (c.folder / side / 'temp' / trap).mkdir()
        ra = b.call(START, ecx=0, args=(c.cstr(name),))
        rp = p.probe_ml_write(0, name.encode(), None, 0)
        both(f'world {r}: result', ra, rp)
        if ra != 0 and trap is None:
            finish(False, f'FAIL: world {r}: the starting FIT failed ({ra}) on a world that should write')
        count('starting FITs')
        for pd, vd in pilots:
            if vd['objectClass'] == 2 and pd['alignment'] == alignment and vd['local'] != -1 and (
                    pd['notMine'] == 0 or result >= 4):
                count('pilot packets')
        for xd in [m for m in mechs if m['objectClass'] == 2 and m['alignment'] == alignment and m['local'] != -1
                   and (m['notMine'] == 0 or result > 3)]:
            count('mech packets')
        count('salvage mech packets', sum(1 for kd, xd in salvage if kd == 'mech' and xd['objectClass'] == 2))
        if planet == 0:
            count('purchase planet')
        if result > 3:
            count('results of 4 or more')
        if ra != 0:
            count('starting FITs that failed')
        if trap:
            count('worlds with a folder in a packet\'s place')
        count('files compared', compare_folder(f'world {r}', c, 'save') + compare_folder(f'world {r}', c, 'temp'))
        # The mechs it marked as won: every mech object the world had.
        for k, (a, q) in enumerate(mech_objects):
            both(f'world {r}: mech {k} notMineYet', s32(o.r32(a + 0x944)), p.probe_ml_notmine(q))
        clear(c)
    # destroyAllFITFiles on a folder of files.
    for k in range(6):
        names = [n for n in ('a.fit', 'B.FIT', 'c.txt', 'd.fit.bak', 'e.Fit', 'noext', 'x.fit1') if rng.random() < 0.7]
        for side in ('orig', 'port'):
            temp = c.folder / side / 'temp'
            for name in names:
                (temp / name).write_bytes(b'x' * k)
            if k % 2:
                (temp / 'dir.fit').mkdir(exist_ok=True)
        b.call(DESTROY_ALL, args=(c.cstr('orig/temp/'),))
        p.probe_ml_destroy_all(b'port/temp/')
        left = [sorted(x.name for x in (c.folder / side / 'temp').iterdir()) for side in ('orig', 'port')]
        both(f'destroyAllFITFiles {k}: what is left', left[0], left[1])
        count('destroyAllFITFiles folders')
        for side in ('orig', 'port'):
            for x in (c.folder / side / 'temp').iterdir():
                if x.is_dir():
                    x.rmdir()
                else:
                    x.unlink()
    finish(True, f'PASS: {counts}')


if __name__ == '__main__':
    main()
