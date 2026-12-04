"""The shots (docs/shots.md): bullets, lasers (beams and PPC bolts) and projectile lasers, against the original x86
on test_effects.py's world (Achilles, the smoke manager, the crater file).

    .venv/bin/python tests/differential/test_shots.py [rounds]

createObject for every packet of OBJECT2.PAK of kind 8 (bullet), 6 (laser) and 0x11 (projectile laser), twice;
compared the object's block and every byte of the original's object (its pointers by what they name), its smoke
trail and light (effects, test_effects.py's compare), the Fatal reports and the heaps. A dozen effects stand as the
shots' owners and targets (GameObject's own position, frame, side and hit: an effect's), some at class 0x1e (a
turret's: its hot spot -1), on sides -1 to 2; two projectile lasers at class 2 (a mech's) with frames of their own
stand as owners too (a shot's depth from its owner's facing).

Then `rounds` random rounds in a world drawn at random (test_effects.py's: the frame's length, the turn, the pause,
multiplayer, the camera): shots fired (createObject, connect with a shot's info or none, a target or a place on the
ground, its cell mined or not), updates (a shot that answers 0 deleted, as its weapon list does), render passes (the
draw list compared, its polygons too), and each shot's functions with its fields drawn at random (stages, timers,
frames, hot spots, its flight): update, render, onScreen, kill, init, isVisible, connect, setOwner, setTarget,
setTargetPosition, getFrame, setFrame, getAppearancePtr. After each: the answer, the object's every byte, its smoke's
and light's, what it put on objectList's first list (hit and miss effects, mines' explosions), the watcher list, the
random seed; the craters, the mined cells and the laser buffer's blocks every 50 rounds, the heaps every 500. Last
every shot deleted, and the heaps again.

Stood in for on the original's side as in test_effects.py, and the scenario's difficulty (a shot's damage left as
it is: the port's hook unset). The original faults where the port has its FIX (A)s (no
target position, a projectile laser with no owner past its first update, more than 5 bullet shots): never asked.
"""
import ctypes
import random
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from unicorn import UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402

import test_effects as fx  # noqa: E402
from fastfiles import s32  # noqa: E402
from objtypes import FATAL_PACKETS  # noqa: E402
from original import finish  # noqa: E402
from terrain import Fail, bits, f32  # noqa: E402
from test_effects import (CRATER_INIT, CRATER_MANAGER, CREATE_OBJECT, EXPL, DEBRIS, LIGHT, NEXT_ID, OBJECT_LIST,  # noqa: E402
                          RAND_SEED, SMOKE, WATCHERS, Effects, I32, F, P, U32, U64, PU32, close, fl)

BULLET, LASER, BOLT = 4, 5, 6
SHOTS = (BULLET, LASER, BOLT)
fx.NAMES.update({BULLET: 'bullet', LASER: 'laser', BOLT: 'projectile laser'})
fx.SIZES.update({BULLET: 0x124, LASER: 0xd4, BOLT: 0x130})
fx.APPEARANCE_AT.update({BULLET: 0xa0, BOLT: 0xa0})
fx.DELETING_DTOR.update({BULLET: 0x00655290, LASER: 0x00673160, BOLT: 0x006916a0})
PACKET_KIND = {BULLET: 8, LASER: 6, BOLT: 0x11}
KIND_OF = {8: BULLET, 6: LASER, 0x11: BOLT}
FUNCTIONS = {
    BULLET: {0: 0x00655510, 1: 0x00655ae0, 4: 0x00655270, 5: 0x00655260, 23: 0x00655280, 25: 0x00655460,
             26: 0x0065f6e0, 27: 0x00655d20, 28: 0x00655d30, 29: 0x00655d40},
    LASER: {0: 0x00673770, 1: 0x00673b90, 4: 0x00673150, 5: 0x00673070, 26: 0x0065f5e0, 29: 0x006745c0},
    BOLT: {0: 0x00691a40, 1: 0x006923d0, 4: 0x00691680, 5: 0x006915b0, 14: 0x006915c0, 15: 0x00691620,
           23: 0x00691690, 25: 0x00691990, 26: 0x0065f660, 27: 0x00692c60, 28: 0x00692c70, 29: 0x00692c80},
}
WATCHER_SET, DIFFICULTY = 0x00690d70, 0x0072fd00
MINE_EXPLOSION, MINE_DAMAGE, MINE_RANGE, GAME_MAP = 0x00808c98, 0x00808c8c, 0x00808bc0, 0x00807fd8
LASER_BLOCKS = 0x007de52c  # laserEffectBuffer, laserPane, laserWindow
# The pointers in the image (probe_sh_get's order past BigGameObject's 7).
CLASS_POINTERS = {
    BULLET: {0x88: 7, 0x90: 8, 0x98: 9, 0xa0: 10, 0x10c: 11, 0x11c: 12, 0xa8: 13, 0xbc: 14, 0xd0: 15, 0xe4: 16,
             0xf8: 17},
    LASER: {0x94: 7, 0x9c: 8, 0xa4: 9, 0xa8: 13},
    BOLT: {0x88: 7, 0x90: 8, 0x98: 9, 0xa0: 10, 0xf4: 11, 0x128: 12, 0xa4: 13},
}
SHOT_AT = {BULLET: (0xa8, 0xbc, 0xd0, 0xe4, 0xf8), LASER: (0xa8,), BOLT: (0xa4,)}
CLASS_FLOATS = {
    BULLET: (0x9c, 0x110, 0x114, 0x118) + tuple(s + k for s in SHOT_AT[BULLET] for k in (8, 0x10)),
    LASER: (0x88, 0xb0, 0xb8, 0xc4, 0xc8),
    BOLT: (0x9c, 0xac, 0xb4) + tuple(range(0xb8, 0xf4, 4)) + tuple(range(0xf8, 0x128, 4)),
}
# Left by createInstance as the block held them (the port's: its constructor's).
UNSET = {
    BULLET: tuple(range(0xa8, 0x10c, 4)) + (0x110, 0x114, 0x118),
    LASER: (0xa8, 0xb8, 0xc0, 0xc4, 0xc8),
    BOLT: tuple(range(0xa4, 0xf4, 4)),
}
SMOKE_LIGHT = {BULLET: (0x10c, 0x11c), BOLT: (0xf4, 0x128), LASER: ()}
TARGET_AT = {BULLET: 0x90, LASER: 0x9c, BOLT: 0x90}
OWNER_AT = {BULLET: 0x88, LASER: 0x94, BOLT: 0x88}

SIGNATURES = {
    'probe_sh_kind': ([P], I32), 'probe_sh_get': ([P, ctypes.c_char_p, ctypes.POINTER(U64)], None),
    'probe_sh_set': ([P, ctypes.c_char_p], None), 'probe_sh_call': ([P, I32, ctypes.POINTER(U64),
                                                                     ctypes.POINTER(U64)], I32),
    'probe_sh_watcher': ([P, I32], U64), 'probe_sh_watchers': ([ctypes.POINTER(U64), I32], I32),
    'probe_sh_laser_blocks': ([PU32], None), 'probe_sh_mines': ([I32, F, F], None), 'probe_sh_cell': ([I32], U32),
    'probe_sh_set_cell': ([I32, U32], None), 'probe_sh_laser_target': ([P, P], None),
    'probe_sh_cell_of': ([F, F, F], I32),
}


class Shots(Effects):
    def __init__(self, rng):
        super().__init__(rng)
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.watch_of = {}      # a laser's watchers: the port's address -> the original's
        self.anchors = []       # the effects the shots fly from and at
        self.frame_owners = []  # projectile lasers standing as mechs (class 2)
        self.mined = set()      # cells mined (by index)
        self.list_end = (0, 0)  # objectList's first list's tail on both sides, as last seen
        # The scenario's difficulty (a shot's damage, the port's hook unset): the damage as it is.
        self.o.write(DIFFICULTY, b'\xd9\x44\x24\x04\xc3')  # fld dword [esp+4]; ret

    def heap_memory(self, what, oh, ph, masks=()):
        if oh == self.sys_orig and self.o.r32(WATCHERS):
            # The watcher list's block: the original's 4-byte addresses, the port's kept beside it.
            masks = list(masks) + [(self.o.r32(self.o.r32(WATCHERS) + 8), 800)]
            # The crater file, open while the craters are (its object beside its block on the port's side).
            if getattr(self, 'crater', 0) and self.o.r32(self.crater + 0x10):
                masks.append((self.o.r32(self.crater + 0x10), 0x6c))
        super().heap_memory(what, oh, ph, masks)

    # The objects.
    def add_object(self, addr, port, what):
        kind = self.probe.probe_sh_kind(port)
        if kind not in SHOTS:
            return super().add_object(addr, port, what)
        self.pair(addr, port)
        self.kind[addr] = kind
        _, ptrs = self.port_image(addr)
        for off, k in zip(SMOKE_LIGHT[kind], (11, 12)):
            a = self.o.r32(addr + off)
            if bool(a) != bool(ptrs[k]):
                raise Fail(f'{what}: +{off:#x}: original {a:#x}, port {ptrs[k]:#x}')
            if a:
                super().add_object(a, ptrs[k], f'{what}: +{off:#x}')
        if kind == LASER:
            for which, off in ((0, 0x94), (1, 0x9c)):
                self.watch_of[self.probe.probe_sh_watcher(port, which)] = addr + off
        return kind

    def port_image(self, addr):
        if self.kind[addr] not in SHOTS:
            return super().port_image(addr)
        img, ptrs = ctypes.create_string_buffer(0x140), (U64 * 18)()
        self.probe.probe_sh_get(self.o2p[addr], img, ptrs)
        return img.raw, list(ptrs)

    def compare_object(self, addr, what, unset=()):
        kind = self.kind[addr]
        if kind not in SHOTS:
            return super().compare_object(addr, what, unset)
        o = self.o
        size = fx.SIZES[kind]
        orig = o.read(addr, size)
        img, ptrs = self.port_image(addr)
        pointers = {**fx.POINTERS, **CLASS_POINTERS[kind]}
        floats = fx.FLOATS + CLASS_FLOATS[kind]
        padding = fx.PADDING + ((0x85, 0x86, 0x87) if kind == LASER else ())
        for off in range(4, size, 4):
            a = struct.unpack_from('<I', orig, off)[0]
            if off in unset:
                continue
            if off in pointers:
                k = pointers[off]
                c = ptrs[k]
                if k == 0:
                    c = self.probe.probe_ot_block(c) if c else 0
                elif k == 9:
                    # The target position: its own (plain new) on both sides, compared by value.
                    if bool(a) != bool(c):
                        raise Fail(f'{what}: +{off:#x} (the target position): original {a:#x}, port {c}')
                    if a:
                        vo = struct.unpack('<3f', o.read(a, 12))
                        vc = struct.unpack_from('<3f', img, 0x130)
                        if not all(close(x, y) for x, y in zip(vo, vc)):
                            raise Fail(f'{what}: the target position: original {vo}, port {vc}')
                    continue
                elif k != 10:
                    c = self.to_orig(c, f'{what}: +{off:#x}')
                if a != c:
                    raise Fail(f'{what}: +{off:#x} (a pointer): original {a:#x}, port {c:#x}')
                continue
            c = struct.unpack_from('<I', img, off)[0]
            if off in floats:
                if not close(fl(a), fl(c)):
                    raise Fail(f'{what}: +{off:#x}: original {fl(a)!r}, port {fl(c)!r}')
                continue
            for b in range(4):
                if off + b not in padding and orig[off + b] != img[off + b]:
                    raise Fail(f'{what}: +{off + b:#x}: original {orig[off:off + 4].hex()}, port '
                               f'{img[off:off + 4].hex()}')
        for off in SMOKE_LIGHT[kind]:
            if o.r32(addr + off) in self.kind:
                self.compare_object(o.r32(addr + off), f'{what}: its +{off:#x}')

    def set_object(self, addr, image):
        kind = self.kind[addr]
        if kind not in SHOTS:
            return super().set_object(addr, image)
        size = fx.SIZES[kind]
        orig = bytearray(self.o.read(addr, size))
        pointers = {**fx.POINTERS, **CLASS_POINTERS[kind]}
        for off in range(4, size, 4):
            if off not in pointers:
                orig[off:off + 4] = image[off:off + 4]
        self.o.write(addr, orig)
        self.probe.probe_sh_set(self.o2p[addr], bytes(orig) + bytes(0x140 - size))

    def settle(self, addr):
        """A new shot's fields its constructor left (the block's old bytes on the original's side): the port's
        values written to the original's, its shots' attackers none."""
        kind = self.kind[addr]
        img = bytearray(self.port_image(addr)[0][:fx.SIZES[kind]])
        orig = bytearray(self.o.read(addr, fx.SIZES[kind]))
        for off in UNSET[kind]:
            orig[off:off + 4] = img[off:off + 4] if off not in CLASS_POINTERS[kind] else bytes(4)
        if kind == LASER:
            orig[0x85:0x88] = bytes(3)
        self.o.write(addr, bytes(orig))
        self.set_object(addr, bytes(orig))

    def random_image(self, addr):
        kind = self.kind[addr]
        if kind not in SHOTS:
            return super().random_image(addr)
        r, o = self.rng, self.o
        img = bytearray(o.read(addr, fx.SIZES[kind]))
        near = lambda: self.near(r)
        struct.pack_into('<i', img, 0x24, r.choice((0, 1)))
        struct.pack_into('<i', img, 0x2c, r.choice((0, 0, 0, 0, 1)))
        struct.pack_into('<i', img, 0x74, r.choice((self.turn, self.turn - 1, 0)))
        shot = lambda off: struct.pack_into('<ifif', img, off + 4, r.choice((-1, 0, 3, r.randrange(0, 100))),
                                            f32(r.uniform(0, 40)), r.choice((-1, 0, 2, 7)), f32(r.uniform(-180, 180)))
        if kind == LASER:
            typ = o.r32(addr + 0x14)
            stages, ppc, frames = o.read(typ + 0x31, 1)[0], o.r32(typ + 0x50), o.r32(typ + 0x54)
            img[0x84] = r.choice((0xff, 0, 0, 1, max(stages - 1, 0), stages, stages + 1)) & 0xff
            struct.pack_into('<fII', img, 0x88, f32(r.choice((-1.0, 0.0, r.uniform(-0.2, 1)))),
                             r.randrange(0, 256), r.choice((r.randrange(0, 256), struct.unpack_from('<I', img,
                                                                                                    0x8c)[0])))
            struct.pack_into('<I', img, 0x98, r.randrange(0, 4))
            shot(0xa8)
            struct.pack_into('<i', img, 0xbc, r.choice((0, 0, 1)))
            if ppc:
                struct.pack_into('<i', img, 0xc0, r.randrange(0, max(frames, 1)))
            struct.pack_into('<ff', img, 0xc4, f32(r.uniform(-0.1, 0.5)), f32(r.uniform(-0.1, 0.5)))
            struct.pack_into('<ii', img, 0xcc, r.choice((0, 0, 1)), r.choice((0, 0, 1)))
            return bytes(img)
        struct.pack_into('<i', img, 0x84, r.choice((0, 0, 0, 1)))
        struct.pack_into('<I', img, 0x8c, r.randrange(0, 4))
        struct.pack_into('<I', img, 0x94, r.randrange(0, 4))
        struct.pack_into('<f', img, 0x9c, f32(r.choice((1.0e8, 0.0, r.uniform(0, 1.0e5)))))
        if kind == BULLET:
            struct.pack_into('<i', img, 0xa4, r.randrange(0, 6))
            for off in SHOT_AT[BULLET]:
                shot(off)
            if r.random() < 0.5:
                struct.pack_into('<3f', img, 0x110, *near())
            struct.pack_into('<i', img, 0x120, r.choice((-150, 150, 0)))
        else:
            shot(0xa4)
            if r.random() < 0.5:
                head = near()
                for k, off in enumerate(range(0xb8, 0xf4, 12)):
                    struct.pack_into('<3f', img, off, *[f32(v + r.uniform(-20, 20) * (k > 0)) for v in head])
            struct.pack_into('<3f', img, 0xf8, *[f32(r.uniform(-50, 50)) for _ in range(3)])
            struct.pack_into('<i', img, 0x12c, r.choice((-150, 150, 0)))
        return bytes(img)

    def near(self, r):
        """A place about the anchors."""
        x, y, z = struct.unpack('<3f', self.o.read(r.choice(self.anchors) + 0x18, 12))
        return [f32(x + r.uniform(-250, 250)), f32(y + r.uniform(-250, 250)), f32(max(0.0, z + r.uniform(-20, 40)))]

    def delete(self, addr):
        kind = self.kind[addr]
        if kind not in SHOTS:
            return super().delete(addr)
        o, p = self.o, self.probe
        parts = [o.r32(addr + off) for off in SMOKE_LIGHT[kind]]
        self.call(fx.DELETING_DTOR[kind], ecx=addr, args=(1,))
        p.probe_fx_delete(self.o2p[addr])
        self.forget(addr)
        for a in parts:
            if a in self.kind:
                self.forget(a)
        self.compare_fatals(f'delete {addr:#x}')

    # The world past the object.
    def follow_list(self, what):
        """What was added to objectList's first list since last seen (from its tail on): paired, added, compared."""
        o, p = self.o, self.probe
        a, c = self.list_end
        out = (U64 * 2)()
        p.probe_art_first_list(out)
        first = o.r32(o.r32(OBJECT_LIST))
        added = []
        while True:
            na = o.r32(a + 0x10) if a else o.r32(first + 0xc)
            if c:
                img, ptrs = ctypes.create_string_buffer(0xe0), (U64 * 12)()
                p.probe_fx_get(c, img, ptrs)
                nc = ptrs[6]
            else:
                nc = out[0]
            if bool(na) != bool(nc):
                raise Fail(f'{what}: objectList\'s first list: original next {na:#x}, port {nc:#x}')
            if not na:
                break
            if na not in self.kind:
                self.add_object(na, nc, f'{what}: listed')
                added.append(na)
                self.counts['listed'] = self.counts.get('listed', 0) + 1
            elif self.o2p[na] != nc:
                raise Fail(f'{what}: objectList\'s first list names {na:#x}, the port another')
            a, c = na, nc
        self.list_end = (a, c)
        for na in added:  # (once all are paired: one's next may be another new one)
            self.compare_object(na, f'{what}: listed {na:#x}')

    def compare_watchers(self, what):
        o = self.o
        lst = o.r32(WATCHERS)
        n = s32(o.r32(lst))
        orig = [o.r32(o.r32(lst + 8) + 4 * k) for k in range(n)]
        buf = (U64 * 256)()
        m = self.probe.probe_sh_watchers(buf, 256)
        got = [self.watch_of.get(buf[k], 0xdead) for k in range(max(m, 0))]
        self.check(f'{what}: the watcher list', [hex(w) for w in orig], [hex(w) for w in got])

    def compare_mines(self, what):
        o = self.o
        cells = o.r32(o.r32(GAME_MAP))
        for k in sorted(self.mined):
            self.check(f'{what}: cell {k}\'s word1', hex(o.r32(cells + 8 * k + 4)), hex(self.probe.probe_sh_cell(k)))

    def compare_laser_blocks(self, what):
        got = (U32 * 3)()
        self.probe.probe_sh_laser_blocks(got)
        self.check(f'{what}: the laser buffer, pane and window', [hex(self.o.r32(LASER_BLOCKS + 4 * k))
                                                                   for k in range(3)], [hex(v) for v in got])

    def mine(self, x, y, z):
        """The cell a shot lands in, mined at random (word1's mine fields) on both sides."""
        o, r = self.o, self.rng
        k = self.probe.probe_sh_cell_of(x, y, z)
        if k < 0:
            return
        cells = o.r32(o.r32(GAME_MAP))
        w = o.r32(cells + 8 * k + 4) & ~0x7800
        w |= r.choice((0x1000, 0x0800, 0x1800, 0x2000, 0x4000, 0x6000, 0x5000, 0))
        o.u32(cells + 8 * k + 4, w)
        self.probe.probe_sh_set_cell(k, w)
        self.mined.add(k)

    # Calls on both sides.
    def shot_fn(self, addr, fn, words, orig_args):
        o, p = self.o, self.probe
        kind = self.kind[addr]
        res = (U64 * 9)()
        if fn == 2:
            a = self.call(o.r32(o.r32(addr) + 0x4c), ecx=addr)
        else:
            a = self.call(FUNCTIONS[kind][fn], ecx=addr, args=orig_args)
        p.probe_sh_call(self.o2p[addr], fn, (U64 * 11)(*words), res)
        return a, list(res)

    def connect(self, addr, what):
        """connect: an owner (a laser's may be none), a place (its target's, or the ground's), a shot's info or none,
        a hot spot; then a target (or none) set."""
        o, p, r = self.o, self.probe, self.rng
        kind = self.kind[addr]
        owners = self.anchors + self.frame_owners
        owner = 0 if kind == LASER and r.random() < 0.1 else r.choice(owners)
        target = r.choice(self.anchors) if r.random() < 0.6 else 0
        at = list(struct.unpack('<3f', o.read(target + 0x18, 12))) if target and r.random() < 0.7 else self.near(r)
        if not target and r.random() < 0.5:
            self.mine(*at)
        hs = r.randrange(0, 4)
        info = r.random() < 0.8
        shot = (r.choice(self.anchors + [0]), r.randrange(-1, 60), f32(r.uniform(0, 30)), r.choice((-1, 0, 3, 7)),
                f32(r.uniform(-180, 180)))
        words = [self.o2p[owner]] + [bits(v) for v in at] + [int(info), self.o2p[shot[0]], shot[1] & 0xffffffff,
                                                              bits(shot[2]), shot[3] & 0xffffffff, bits(shot[4]), hs]
        vec = tuple(bits(v) for v in at)
        if kind == BULLET:
            args = (owner,) + vec + (hs,)
        else:
            block = 0
            if info:
                block = o.alloc(0x14)
                o.write(block, struct.pack('<IifIf', shot[0], shot[1], shot[2], shot[3] & 0xffffffff, shot[4]))
            args = (owner,) + vec + (block, hs)
        self.shot_fn(addr, 26, words, args)
        if kind == LASER:
            self.call(WATCHER_SET, ecx=addr + 0x9c, args=(target,))
            p.probe_sh_laser_target(self.o2p[addr], self.o2p[target])
        else:
            self.shot_fn(addr, 28, [self.o2p[target]] + [0] * 10, (target,))
        self.compare_fatals(f'{what}: connect')
        self.compare_object(addr, f'{what}: connect')


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 3000
    start = time.time()
    rng = random.Random(7702)
    t = Shots(rng)
    o, p = t.o, t.probe
    counts = t.counts
    shots = []
    try:
        kinds = t.start()
        idents = {k: sorted(i for i in kinds if kinds[i] == fx.PACKET_KIND[k] and i not in FATAL_PACKETS)
                  for k in (EXPL, LIGHT, DEBRIS, SMOKE)}
        sidents = {k: sorted(i for i in kinds if kinds[i] == PACKET_KIND[k] and i not in FATAL_PACKETS) for k in SHOTS}
        for k in SHOTS:
            if not sidents[k]:
                raise Fail(f'no {fx.NAMES[k]} packets')
        # The craters (crater.pak, as a mission's) and the mines' explosion.
        t.crater = o.alloc(0x2c)
        o.write(t.crater, bytes(0x2c))
        o.u32(CRATER_MANAGER, t.crater)
        a = s32(t.call(CRATER_INIT, ecx=t.crater, args=(10, 0x10000, t.cstr('crater'))))
        t.check('CraterManager::init(crater)', hex(a & 0xffffffff),
                hex(p.probe_fx_crater_init(10, 0x10000, b'crater') & 0xffffffff))
        mine = (idents[EXPL][0], f32(25.0), f32(12.0))
        o.u32(MINE_EXPLOSION, mine[0])
        o.write(MINE_DAMAGE, struct.pack('<f', mine[1]))
        o.write(MINE_RANGE, struct.pack('<f', mine[2]))
        p.probe_sh_mines(*mine)
        out = (U64 * 2)()
        p.probe_art_first_list(out)
        t.list_end = (o.r32(o.r32(o.r32(OBJECT_LIST)) + 0x10), out[1])

        # The anchors: effects about one spot, on sides -1 to 2, some at a turret's class.
        t.world(mp=False)
        cx, cy = f32(rng.uniform(-t.half() / 2, t.half() / 2)), f32(rng.uniform(-t.half() / 2, t.half() / 2))
        while len(t.anchors) < 12:
            k = rng.choice((EXPL, LIGHT, DEBRIS))
            a = t.create(rng.choice(idents[k]), 'an anchor')
            if not a:
                continue
            img = bytearray(o.read(a, fx.SIZES[k]))
            struct.pack_into('<3f', img, 0x18, f32(cx + rng.uniform(-400, 400)), f32(cy + rng.uniform(-400, 400)),
                             f32(rng.uniform(0, 30)))
            struct.pack_into('<i', img, 4, 0x1e if rng.random() < 0.25 else struct.unpack_from('<i', img, 4)[0])
            struct.pack_into('<i', img, 0x34, rng.choice((-1, 0, 1, 2)))
            t.set_object(a, bytes(img))
            t.compare_object(a, 'an anchor')
            t.anchors.append(a)
        t.places = [a + 0x18 for a in t.anchors]

        # createObject: every shot packet twice.
        for ident in [i for k in SHOTS for i in sidents[k]] * 2:
            t.world(mp=False)
            a = t.create(ident, f'createObject({ident})', unset=UNSET[KIND_OF[kinds[ident]]])
            if a:
                t.settle(a)
                t.compare_object(a, f'createObject({ident}): settled')
                shots.append(a)
                counts['created'] = counts.get('created', 0) + 1
        t.compare_heaps('after createObject')
        for k in SHOTS:
            if not any(t.kind[a] == k for a in shots):
                raise Fail(f'createObject made no {fx.NAMES[k]}')
        # Two projectile lasers as mechs (class 2), their frames their own: owners whose facing sets the depth.
        for a in [a for a in shots if t.kind[a] == BOLT][:2]:
            shots.remove(a)
            img = bytearray(o.read(a, 0x130))
            struct.pack_into('<i', img, 4, 2)
            t.set_object(a, bytes(img))
            v = [f32(rng.uniform(-1, 1)) for _ in range(9)]
            at = o.alloc(0x24)
            o.write(at, struct.pack('<9f', *v))
            t.shot_fn(a, 15, [bits(x) for x in v] + [0, 0], (at,))
            t.compare_object(a, 'a mech\'s stand-in')
            t.frame_owners.append(a)
        for a in shots:
            t.connect(a, f'connect {a:#x}')

        for r in range(rounds):
            t.world()
            what = f'round {r}'
            roll = rng.random()
            live = [a for a in shots if a in t.kind]
            if roll < 0.08 or len(live) < 6:
                k = rng.choice(SHOTS)
                ident = rng.choice(sidents[k])
                a = t.create(ident, f'{what}: createObject({ident})', unset=UNSET[k])
                if a:
                    t.settle(a)
                    t.connect(a, f'{what}: fired')
                    shots.append(a)
                    counts['fired'] = counts.get('fired', 0) + 1
                continue
            if roll < 0.12:
                t.reset_list()
                for a in list(t.kind):
                    if t.kind[a] in SHOTS:
                        t.shot_fn(a, 1, [0] * 11, ())
                    else:
                        t.call_fn(a, 1, [0] * 9, ())
                    t.compare_fatals(f'{what}: render pass')
                counts['render passes'] = counts.get('render passes', 0) + 1
                counts['drawn'] = counts.get('drawn', 0) + t.compare_draw_list(f'{what}: render pass')
                t.follow_list(f'{what}: render pass')
                for a in live:
                    t.compare_object(a, f'{what}: render pass: {a:#x}')
                continue
            addr = rng.choice(live)
            kind = t.kind[addr]
            if rng.random() < 0.3:
                t.set_object(addr, t.random_image(addr))
            fns = list(FUNCTIONS[kind]) + [2, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1]
            fn = rng.choice(fns)
            words, orig_args = [0] * 11, ()
            if fn == 26:
                t.connect(addr, f'{what}: connect')
                counts[fn] = counts.get(fn, 0) + 1
                continue
            if fn == 27:
                owner = rng.choice(t.anchors + t.frame_owners)
                words[0], orig_args = t.o2p[owner], (owner,)
            elif fn == 28:
                target = rng.choice(t.anchors + [0])
                words[0], orig_args = t.o2p[target], (target,)
            elif fn == 29:
                v = t.near(rng)
                words[:3], orig_args = [bits(x) for x in v], tuple(bits(x) for x in v)
            elif fn == 14:
                orig_args = (o.alloc(0x24),)
            elif fn == 15:
                v = [f32(rng.uniform(-1, 1)) for _ in range(9)]
                at = o.alloc(0x24)
                o.write(at, struct.pack('<9f', *v))
                words[:9], orig_args = [bits(x) for x in v], (at,)
            if fn == 1:
                t.reset_list()
            a, res = t.shot_fn(addr, fn, words, orig_args)
            name = f'{what}: {fx.NAMES[kind]} {addr:#x} fn {fn}'
            t.compare_fatals(name)
            if fn in (0, 2, 4, 25):
                t.check(f'{name}: the answer', s32(a), s32(res[0]))
            if fn == 23:
                t.check(f'{name}: the appearance', hex(a), hex(res[0]))
            if fn == 14:
                got = struct.unpack('<9f', o.read(orig_args[0], 0x24))
                if not all(close(x, fl(y)) for x, y in zip(got, res)):
                    raise Fail(f'{name}: original {got}, port {[fl(w) for w in res]}')
            if fn == 1:
                counts['drawn'] = counts.get('drawn', 0) + t.compare_draw_list(name)
            t.follow_list(name)
            t.compare_object(addr, name)
            if kind == LASER:
                t.compare_watchers(name)
            t.check(f'{name}: the random seed', o.r32(RAND_SEED), p.probe_fx_seed())
            counts[fn] = counts.get(fn, 0) + 1
            if fn == 0 and s32(a) == 0:
                # Arrived: its weapon list lets it go.
                t.delete(addr)
                shots.remove(addr)  # (its block may come back as another object)
                t.compare_watchers(f'{name}: deleted')
                counts['arrived'] = counts.get('arrived', 0) + 1
            elif fn == 5 and kind == LASER:
                # init() leaves a laser with no type (only createInstance calls it, before init(type)): let it go.
                t.delete(addr)
                shots.remove(addr)
                t.compare_watchers(f'{name}: deleted')
            if r % 50 == 49:
                t.compare_craters(f'after {what}')
                t.compare_mines(f'after {what}')
                t.compare_laser_blocks(f'after {what}')
            if r % 500 == 499:
                t.compare_heaps(f'after {what}')
        t.compare_heaps('after the rounds')
        for a in shots + t.frame_owners:
            if a in t.kind:
                t.delete(a)
        t.compare_watchers('every shot deleted')
        t.compare_craters('every shot deleted')
        t.compare_heaps('every shot deleted')
        p.probe_fx_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e} (after {counts})')
    except UcError as e:
        eip = o.uc.reg_read(UC_X86_REG_EIP)
        finish(False, f'FAIL: the original stopped at {eip:#x} ({e}), after {counts}')
    fns = ', '.join(f'{k}: {v}' for k, v in sorted(counts.items(), key=str))
    finish(True, f'PASS: createObject of {sum(len(v) for v in sidents.values())} shot packets as the original; '
                 f'{rounds} rounds ({fns}); {t.sounds} sounds asked for; {time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
