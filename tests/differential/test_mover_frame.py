"""Mover's per-frame functions (docs/movers.md, "Each frame"), against the original x86: updateDamageTakenRate (the
damage rate raising the pilot's alarm 2), updateWeaponFireChunks (each shot another machine sent, unpacked and fired at
its target), updateCriticalHitChunks and updateRadioChunks (the pilot's radio, the second list's offset).

    .venv/bin/python tests/differential/test_mover_frame.py [rounds]

Each round: a world (the time, the turn, the damage frequency, the map's size, the ground's height, a weapon seed), a
Mover (a stand-in whose isWeaponIndex, handleWeaponFire and the unpack's isWeaponMissile are logged on both sides) with
random lists and counts, a pilot (a real MechWarrior with a radio that says nothing: its alarm record and the
timestamps the radio keeps are compared), a network roster of movers, and an object list holding some of the parts
the shots name. Then random calls; after each, compared: the answer, the calls made in order (the cell's point and the
angle within a tolerance), the asserts' texts, the debug dumps, CurMoverWeaponFireChunk, TargetRolo, the mover's
damage tally, check time and counts, the pilot's fields.

Not here: a bad target type (the two bits name only the four), no network game for a mover target, no object list
(the original reads through 0), an index outside MPlayer's table, a damage rate with no pilot (docs/fixes.md), the
radio's speech.
"""
import ctypes
import math
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import scratch  # noqa: E402
from original import Original, finish, load_probe  # noqa: E402

EVENTS_TURN, SCENARIO_TIME, DAMAGE_FREQ, TARGET_ROLO = 0x007f09c0, 0x007f09c4, 0x007918e0, 0x00791798
METERS_MAP_SIDE, METERS_PER_CELL, CUR_CHUNK = 0x00809f40, 0x00808014, 0x007dfe38
MPLAYER, OBJECT_LIST = 0x007a9e2c, 0x007e3718
ASSERT, FATAL, DEBUG_CHUNK, ELEVATION = 0x00644250, 0x00644180, 0x00661ee0, 0x006ba540
FNS = (0x006873d0, 0x00687760, 0x00687b70, 0x00687c90)
WIDTH = 16
I32, F, P = ctypes.c_int32, ctypes.c_float, ctypes.c_void_p
PI64, PU8 = ctypes.POINTER(ctypes.c_int64), ctypes.c_char_p
SIGNATURES = {
    'probe_mf_reset': ([ctypes.c_char_p], None), 'probe_mf_unhook': ([], None),
    'probe_mf_world': ([F, I32, F, F, F, F, I32], None),
    'probe_mf_mover_new': ([I32, I32], P), 'probe_mf_roster': ([I32, P], None),
    'probe_mf_list': ([ctypes.POINTER(P), I32], None),
    'probe_mf_mover_set': ([P, PU8, P], None), 'probe_mf_mover_get': ([P, PU8], None),
    'probe_mf_pilot_new': ([], P), 'probe_mf_pilot_set': ([P, PU8, I32], None),
    'probe_mf_pilot_get': ([P, PU8], None), 'probe_mf_current': ([PU8, ctypes.POINTER(I32)], None),
    'probe_mf_current_clear': ([], None), 'probe_mf_call': ([P, I32, I32], I32), 'probe_mf_log': ([PI64, I32], I32),
}
M64 = (1 << 64) - 1


class Fail(Exception):
    pass


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


def unbits(u):
    return struct.unpack('<f', struct.pack('<I', u & 0xffffffff))[0]


def close(a, c, rel=2e-5):
    if math.isnan(a) or math.isnan(c):
        return math.isnan(a) and math.isnan(c)
    return a == c or abs(a - c) <= rel * max(1.0, abs(a), abs(c))


class Frame:
    def __init__(self):
        self.probe = load_probe()
        self.folder = str(scratch('mover-frame')).encode()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o = self.o = Original()
        self.log = []
        self.ids = {}
        self.calls = 0
        self.tried = {}
        self.seen = set()
        self.pool, self.used = {}, {}
        self.seed = 0
        vt = self.vt = o.alloc(0x400)
        for slot in range(0, 0x400, 4):
            o.u32(vt + slot, 0x0e0f0000 + slot)

        def me(o):
            return self.ids[o.ecx]
        o.stub_import(vt + 0x2c8, lambda o: self.entry(me(o), 0x2c8, o.arg(0)) or
                      (1 if (o.arg(0) * 5 + self.seed) % 3 != 0 else 0), 4)
        o.stub_import(vt + 0x2d4, lambda o: self.entry(me(o), 0x2d4, o.arg(0)) or ((o.arg(0) * 7 + self.seed) & 1), 4)

        def fire(o):
            vec = o.arg(2)
            x, y, z = struct.unpack('<3I', o.read(vec, 12)) if vec else (0, 0, 0)
            self.entry(me(o), 0x32c, o.arg(0), self.ids.get(o.arg(1), 0) if o.arg(1) else 0, 1 if vec else 0, x, y, z,
                       o.arg(3), o.arg(4), o.arg(5), o.arg(6), o.arg(7), o.arg(8))
            return 0
        o.stub_import(vt + 0x32c, fire, 36)

        def cstr(a):
            e = o.read(a, 120)
            return e[:e.index(b'\0')] if b'\0' in e else e
        def assert_(o):
            text = cstr(o.arg(2))
            code = 9
            for k, name in ((1, b'NULL Mover Target'), (2, b'NULL Terrain Target'), (3, b'NULL Special Target')):
                if name in text:
                    code = k
            self.entry(0, 0xa55, code)
        o.stub_function(ASSERT, assert_)
        o.stub_function(FATAL, lambda o: self.entry(0, 0xa55, 4))
        o.stub_function(DEBUG_CHUNK, lambda o: self.entry(0, 0xdb6))
        # The ground: ScenarioMap::getTerrainElevation answers one number a round, from this slot.
        self.ground = o.alloc(4)
        o.write(ELEVATION, b'\xd9\x05' + struct.pack('<I', self.ground) + b'\xc2\x0c\x00')

    def block(self, size):
        """A block for this round's objects: each round's reuse the last's."""
        key = (size, self.used.get(size, 0))
        self.used[size] = key[1] + 1
        if key not in self.pool:
            self.pool[key] = self.o.alloc(size)
        return self.pool[key]

    def entry(self, *e):
        self.log.append(tuple(e) + (0,) * (WIDTH - len(e)))

    def new_id(self, addr):
        n = len(self.ids) + 1
        self.ids[addr] = n
        return n

    def compare_log(self, what):
        out = (ctypes.c_int64 * (WIDTH * 4096))()
        n = self.probe.probe_mf_log(out, 4096)
        port = [tuple(out[WIDTH * k + j] & 0xffffffff for j in range(WIDTH)) for k in range(n)]
        orig, self.log = self.log, []
        for e in orig:
            if e[1] == 0xa55:
                self.seen.add(('assert', e[2]))
            if e[1] == 0x32c:
                self.seen.add(('fire', 'point' if e[4] else 'object' if e[3] else 'nothing'))
        if len(orig) != len(port):
            raise Fail(f'{what}: calls original {[tuple(hex(x) for x in e[:3]) for e in orig]}, '
                       f'port {[tuple(hex(x) for x in e[:3]) for e in port]}')
        for a, c in zip(orig, port):
            a = tuple(x & 0xffffffff for x in a)
            if a[1] == 0x32c and c[1] == 0x32c:
                if a[:5] != c[:5] or a[8] != c[8] or a[10:] != c[10:]:
                    raise Fail(f'{what}: handleWeaponFire original {tuple(hex(x) for x in a)}, '
                               f'port {tuple(hex(x) for x in c)}')
                for k in (5, 6, 7, 9):
                    if not close(unbits(a[k]), unbits(c[k]), 1e-4):
                        raise Fail(f'{what}: handleWeaponFire word {k} original {unbits(a[k])!r}, '
                                   f'port {unbits(c[k])!r}')
            elif a != c:
                raise Fail(f'{what}: call original {tuple(hex(x) for x in a)}, port {tuple(hex(x) for x in c)}')

    # The round's world.
    def world(self, rng):
        o, p = self.o, self.probe
        self.seed = rng.randrange(0, 1000)
        t = f32(rng.uniform(0, 300))
        turn = rng.choice((0, 1, 5))
        freq = f32(rng.choice((2.0, 5.0, 10.0, 12.5)))
        side = f32(rng.choice((7680.0, 3840.0, 4096.0)))
        cell = f32(rng.choice((128.0, 64.0, 100.0)))
        ground = f32(rng.uniform(-100, 900))
        self.t, self.freq = t, freq
        p.probe_mf_world(t, turn, freq, side, cell, ground, self.seed)
        o.u32(EVENTS_TURN, turn)
        o.write(SCENARIO_TIME, struct.pack('<f', t))
        o.write(DAMAGE_FREQ, struct.pack('<f', freq))
        o.write(METERS_MAP_SIDE, struct.pack('<f', side))
        o.write(METERS_PER_CELL, struct.pack('<f', cell))
        o.write(self.ground, struct.pack('<f', ground))

    def decode(self, word, numOther):
        """The part a shot names (types 1 and 2) or the roster index (0), as WeaponFireChunk::unpack says."""
        kind, weapon = word & 3, (word >> 2) & 0x1f
        missile = (numOther + weapon) * 7 + self.seed & 1
        d = word >> 8
        if kind == 0:
            if missile:
                d >>= 12
            return kind, d & 0x1f
        if kind == 3:
            return kind, 0
        if missile:
            d >>= 4
        if kind == 1:
            return kind, (d & 7) + 0x1000 + (((d >> 12) & 0xff) * 400 + ((d >> 3) & 0x1ff)) * 8
        train, car = (d >> 8) & 0xff, d & 0xff
        return kind, car + ((train * 5 + 0x6400) * 0x14 if train != 0x80 else 0x802c8)

    def round(self, rng, n):
        o, p = self.o, self.probe
        p.probe_mf_reset(self.folder)
        self.ids = {}
        self.used = {}
        self.world(rng)
        # The mover's image (original offsets), then its pieces.
        img = bytearray(0x900)
        struct.pack_into('<i', img, 4, rng.choice((2, 3, 4, 8)))
        img[0x118] = rng.choice((0, 0, 2, 7, 20, 0x70))
        struct.pack_into('<i', img, 0x1d8, rng.choice((-1, 0, 0, 3, 11)))
        struct.pack_into('<f', img, 0xec, f32(rng.choice((0.0, 5.0, 60.0, 109.0, 120.0, 500.0, rng.uniform(0, 400)))))
        near = self.t
        struct.pack_into('<f', img, 0xf0, f32(rng.choice((near - 1, near + 1, near, 0.0, float('nan'), near - 30))))
        for w in range(2):
            struct.pack_into('<i', img, 0x268 + 4 * w, rng.choice((-1, 0, 1, 2, 5, 12, 0x80)))
            struct.pack_into('<i', img, 0x670 + 4 * w, rng.choice((0, 1, 4, 0x80)))
            struct.pack_into('<i', img, 0x778 + 4 * w, rng.choice((-2, 0, 1, 3, 7)))
        for k in range(0x80 * 2):
            struct.pack_into('<I', img, 0x270 + 4 * k, rng.getrandbits(32))
        for k in range(16):
            img[0x780 + k] = rng.choice((rng.randrange(0x28), rng.randrange(256), 0x22, 0x23, 0x14, 0x17))
        mover = self.block(0x900)
        o.write(mover, bytes(0x900))
        o.u32(mover, self.vt)
        mid = self.new_id(mover)
        pm = p.probe_mf_mover_new(mid, 0)
        # The pilot.
        has_pilot = rng.random() < 0.9
        pilot = pp = 0
        pil = bytearray(0x58)
        if has_pilot:
            pilot = self.block(0x1f00)
            o.write(pilot, bytes(0x1f00))
            radio = self.block(0x10)
            o.write(radio, bytes(0x10))
            o.u32(radio + 0xc, 1)
            o.u32(pilot + 0x1e4c, radio)
            o.u32(pilot + 0x64, mover)
            pp = p.probe_mf_pilot_new()
            self.pilot_state(rng, pilot, pp)
        for i in range(0x900):
            pass
        o.write(mover, bytes(img))
        o.u32(mover, self.vt)
        o.u32(mover + 0x124, pilot)
        p.probe_mf_mover_set(pm, bytes(img), pp or None)
        self.pilot, self.pp, self.mover, self.pm, self.img = pilot, pp, mover, pm, img
        self.before = o.read(pilot + 0x40, 0x1c) + o.read(pilot + 0xa84 + 2 * 0x2c, 0x2c) if pilot else b''
        # The network's roster (MPlayer +0x64, 24 movers), and the object list.
        mp = self.block(0x400)
        o.write(mp, bytes(0x400))
        o.u32(MPLAYER, mp)
        for i in range(24):
            if rng.random() < 0.6:
                a = self.block(0x900)
                o.write(a, bytes(0x900))
                o.u32(a, self.vt)
                o.u32(mp + 0x64 + 4 * i, a)
                p.probe_mf_roster(i, p.probe_mf_mover_new(self.new_id(a), 0))
                self.o2p_roster = None
                self.ids[a] = self.ids[a]
                self.roster_port = getattr(self, 'roster_port', {})
        # The shots' parts: some in the list.
        parts, seen = [], set()
        for w in range(2):
            for k in range(img_count(img, w)):
                word = struct.unpack_from('<I', img, 0x270 + 0x200 * w + 4 * k)[0]
                kind, part = self.decode(word, img[0x118])
                if kind in (1, 2) and part not in seen and len(parts) < 6 and rng.random() < 0.7:
                    seen.add(part)
                    parts.append(part)
        objs_o, objs_p = [], []
        for part in parts:
            a = self.block(0x900)
            o.write(a, bytes(0x900))
            o.u32(a, self.vt)
            o.u32(a + 0xc, part & 0xffffffff)
            objs_o.append(a)
            objs_p.append(p.probe_mf_mover_new(self.new_id(a), part))
        for k in range(len(objs_o) - 1):
            o.u32(objs_o[k] + 0x10, objs_o[k + 1])
        node = self.block(0x18)
        o.write(node, b'DEFAULT\0' + bytes(0x10))
        o.u32(node + 0xc, objs_o[0] if objs_o else 0)
        queue = self.block(8)
        o.u32(queue, node)
        o.u32(queue + 4, node)
        o.u32(OBJECT_LIST, queue)
        arr = (P * max(1, len(objs_p)))(*objs_p)
        p.probe_mf_list(arr, len(objs_p))
        for step in range(n):
            self.call(rng, step)

    def pilot_state(self, rng, pilot, pp):
        o = self.o
        t = self.t
        buf = bytearray(0x1c + 0x2c)
        for off in (0x0, 0xc, 0x18):
            struct.pack_into('<f', buf, off, f32(rng.choice((0.0, t - 100, t - 14, t - 9, t - 1, t + 3))))
        for off in (0x4, 0x8):
            struct.pack_into('<i', buf, off, rng.choice((0, 0, 1)))
        struct.pack_into('<i', buf, 0x10, rng.choice((-1, 0, 5, 0x22, 0x23)))
        struct.pack_into('<i', buf, 0x14, rng.randrange(-2, 3))
        buf[0x1c + 1] = rng.choice((0, 0, 3, 9, 10))
        for k in range(10):
            struct.pack_into('<I', buf, 0x1c + 4 + 4 * k, rng.getrandbits(32))
        state = rng.choice((0, 0, 0, 2))
        o.write(pilot + 0x34, struct.pack('<i', state))
        o.write(pilot + 0x40, bytes(buf[:0x1c]))
        o.write(pilot + 0xa84 + 2 * 0x2c, bytes(buf[0x1c:]))
        self.probe.probe_mf_pilot_set(pp, bytes(buf), state)

    def call(self, rng, step):
        o, p = self.o, self.probe
        fn = rng.randrange(4)
        if fn == 0 and not self.pp:
            fn = 1  # (no pilot: the original raises the alarm through 0: docs/fixes.md)
        which = rng.choice((0, 1))
        what = f'step {step} fn {fn} which {which}'
        self.tried[fn] = self.tried.get(fn, 0) + 1
        if fn != 0:
            self.tried[(fn, which)] = 1
        o.write(CUR_CHUNK, bytes(0x28))
        o.u32(TARGET_ROLO, 0)
        p.probe_mf_current_clear()
        try:
            eax = o.call(FNS[fn], ecx=self.mover, stack_args=(which,) if fn else ())
        except Exception as e:
            raise Fail(f'{what}: the original stopped: {e} (eip {o.uc.reg_read(__import__("unicorn").x86_const.UC_X86_REG_EIP):#x})') from e
        got = p.probe_mf_call(self.pm, fn, which)
        self.calls += 1
        if fn and ctypes.c_int32(eax).value != got:
            raise Fail(f'{what}: answer original {ctypes.c_int32(eax).value}, port {got}')
        self.compare_log(what)
        self.compare_state(what)
        if self.pilot:
            now = o.read(self.pilot + 0x40, 0x1c) + o.read(self.pilot + 0xa84 + 2 * 0x2c, 0x2c)
            if now != self.before:
                self.seen.add(('pilot', fn, 'radio' if now[:0x1c] != self.before[:0x1c] else 'alarm'))
            self.before = now

    def compare_state(self, what):
        o, p = self.o, self.probe
        cur = ctypes.create_string_buffer(0x28)
        rolo = I32()
        p.probe_mf_current(cur, ctypes.byref(rolo))
        orig = o.read(CUR_CHUNK, 0x28)
        for off, size in ((0, 1), (4, 4), (8, 4), (0xc, 4), (0x10, 1), (0x12, 4), (0x16, 1), (0x18, 4), (0x1c, 1),
                          (0x1d, 1), (0x1e, 1), (0x1f, 1), (0x20, 1), (0x24, 4)):
            if orig[off:off + size] != cur.raw[off:off + size]:
                raise Fail(f'{what}: CurMoverWeaponFireChunk +{off:#x} original {orig[off:off + size].hex()}, '
                           f'port {cur.raw[off:off + size].hex()}')
        a = struct.unpack('<i', o.read(TARGET_ROLO, 4))[0]
        if a != rolo.value:
            raise Fail(f'{what}: TargetRolo original {a}, port {rolo.value}')
        img = ctypes.create_string_buffer(0x900)
        p.probe_mf_mover_get(self.pm, img)
        om = o.read(self.mover, 0x900)
        for off, size in ((0xec, 4), (0xf0, 4), (0x268, 8), (0x670, 8), (0x778, 8)):
            if om[off:off + size] != img.raw[off:off + size] and not (off in (0xec, 0xf0) and
                                                                    math.isnan(struct.unpack_from('<f', om, off)[0])):
                raise Fail(f'{what}: mover +{off:#x} original {om[off:off + size].hex()}, '
                           f'port {img.raw[off:off + size].hex()}')
        if self.pp:
            out = ctypes.create_string_buffer(0x1c + 0x2c)
            p.probe_mf_pilot_get(self.pp, out)
            orig = o.read(self.pilot + 0x40, 0x1c) + o.read(self.pilot + 0xa84 + 2 * 0x2c, 0x2c)
            if orig != out.raw:
                k = next(i for i in range(len(orig)) if orig[i] != out.raw[i])
                raise Fail(f'{what}: the pilot\'s byte {k:#x} original {orig[k]:#x}, port {out.raw[k]:#x}')


def img_count(img, w):
    return min(max(struct.unpack_from('<i', img, 0x268 + 4 * w)[0], 0), 0x80)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 600
    rng = random.Random(14701)
    t = Frame()
    t.probe.probe_mf_reset(t.folder)
    try:
        for _ in range(rounds):
            t.round(rng, rng.randrange(3, 9))
    except Fail as e:
        t.probe.probe_mf_unhook()
        finish(False, f'FAIL: {e}')
    t.probe.probe_mf_unhook()
    missed = [str(k) for k in (0, 1, 2, 3, (1, 0), (1, 1), (2, 0), (2, 1), (3, 0), (3, 1)) if k not in t.tried]
    for want in (('assert', 1), ('assert', 2), ('assert', 3), ('fire', 'point'), ('fire', 'object'), ('pilot', 0, 'alarm'),
                 ('pilot', 3, 'radio')):
        if want not in t.seen:
            missed.append(str(want))
    if missed:
        finish(False, f'FAIL: never reached: {", ".join(missed)} (test bug)')
    finish(True, f'ok: {rounds} movers, {t.calls} calls of the four per-frame functions: as the original')


if __name__ == '__main__':
    main()
