"""Elemental::render (MC1-111, docs/elementals.md "Drawn"), against the original x86. On test_elemscreen.py's world.

    .venv/bin/python tests/differential/test_elemrender.py [rounds]

Each round draws one elemental's state (its side, tonnage, whether it can jump, its path, the turn it was last on the
screen), the home team (its side, drawTerrainGrid), the contact the home team holds of it (none, seen, on sensors),
camera 1, the scenario's sensor shapes (their frame counts), the sound system, and what the appearance's recalcBounds
answers; then calls render on both sides. The actor's render (30, depth) and recalcBounds (32) are logged stand-ins on
both sides. The draw list is compared (groups, then each shape element's words and each line's bits), then the whole
elemental, its actor and its pilot (render's alarm and the marine's removal are logged and compared too).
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

import test_buildings as tb  # noqa: E402
import test_effects as fx  # noqa: E402
from original import finish  # noqa: E402
from terrain import Fail, bits, f32  # noqa: E402
from test_effects import I32, TURN, U32, U64, fl  # noqa: E402
from test_elemscreen import ElemScreen, USE_OLD_PROJECT  # noqa: E402
from test_elementals import PACKET_KIND, u32  # noqa: E402
from test_terrobjs import terrobj_world  # noqa: E402
from fastfiles import s32  # noqa: E402

RENDER = 0x0065e070
SCENARIO, SOUND_SYSTEM, USE_SOUND = 0x00809404, 0x00809454, 0x007a5460
LINE_ELEMENT = 0x007806c8


class ElemRender(ElemScreen):
    def __init__(self, rng):
        super().__init__(rng)
        p = self.probe
        P = ctypes.c_void_p
        p.probe_em_swap_actor.argtypes, p.probe_em_swap_actor.restype = [P], None
        p.probe_em_render_world.argtypes = [I32, I32, I32, ctypes.POINTER(ctypes.c_int32), I32, I32, I32]
        p.probe_em_render_world.restype = None
        p.probe_em_place.argtypes, p.probe_em_place.restype = [P, I32, I32], None
        p.probe_em_contact.argtypes, p.probe_em_contact.restype = [P, ctypes.c_char_p, ctypes.c_char_p], None
        p.probe_em_list.argtypes, p.probe_em_list.restype = [ctypes.POINTER(ctypes.c_uint32), I32], I32
        self.render_made = 0
        self.stubbed = False

    def stand_ins(self):
        """The actor's render (slot 0x10) and recalcBounds (slot 0x1c) logged on the original's side, and the port's
        actors made logging ones."""
        o = self.o
        app = o.r32(self.walkers[0] + 0x1c4)
        vt = o.r32(app)
        self.seen = 0
        for slot, size, make in ((0x10, 4, lambda o: (self.elog.append((30, o.arg(0) & 0xffffffff)), 0)[1]),
                                 (0x1c, 4, lambda o: (self.elog.append((32,)), self.seen)[1])):
            at = o.code(b'\xc3')
            o.stub_function(at, make, size)
            o.u32(vt + slot, at)
        for a in self.walkers:
            self.probe.probe_em_swap_actor(self.o2p[a])
        self.sound_block = o.alloc(0x1000)
        o.write(self.sound_block, bytes(0x1000))
        self.scenario = o.alloc(0x300)
        o.write(self.scenario, bytes(0x300))
        o.u32(SCENARIO, self.scenario)
        self.shape_at = []
        for _ in range(6):
            self.shape_at.append(o.alloc(16))
            o.write(self.shape_at[-1], bytes(16))
        self.stubbed = True

    def round(self, rng, r):
        o, p = self.o, self.probe
        a = rng.choice(self.walkers)
        what = f'round {r}: elemental {a:#x}'
        self.draw(rng, a)
        if o.r32(a + 0x44) or o.r32(a + 0x3c):
            raise Fail(f'{what}: a contact or a place already (test bug)')
        # About another object, mostly: the camera is drawn about the objects'.
        if rng.random() < 0.7:
            others = [x for x in self.kind if x != a]
            x, y, z = self.position(rng.choice(others) if others else a)
            self.write_fields(a, [(0x18, struct.pack('<3f', f32(x + rng.uniform(-400, 400)),
                                                     f32(y + rng.uniform(-400, 400)), f32(z + rng.uniform(-20, 60))))])
        turn = rng.randrange(1, 1 << 20)
        visible = rng.choice((0, turn, turn, turn - 1))
        tonnage = rng.choice((0.0, 20.0, 35.0, 35.5, 50.0, 80.0, float('nan'), -1.0))
        self.write_fields(a, [(0x60, struct.pack('<i', visible)),
                              (0x38, struct.pack('<f', f32(tonnage))),
                              (0x78, struct.pack('<i', rng.choice((0, 0, 1, 3, 7, 8, 9, 20)))),
                              (0x54, struct.pack('<2I', *(bits(rng.uniform(-900, 900)) for _ in range(2))))])
        self.set_eye()
        old = rng.choice((0, 0, 1))
        o.u32(USE_OLD_PROJECT, old)
        o.u32(TURN, turn)
        p.probe_em_project(old, turn)
        home, ident = rng.choice((0, 1, -1)), rng.randrange(3)
        o.u32(self.team + 4, ident)
        o.u32(self.team + 8, u32(home))
        grid = rng.choice((0, 1, 1))
        o.u32(fx.DRAW_GRID, grid)
        counts = [rng.randrange(1, 9) for _ in range(6)]
        for k in range(6):
            o.write(self.shape_at[k], b'1.10' + struct.pack('<i', counts[k]) + bytes(8))
            o.u32(self.scenario + 0x260 + 4 * k, self.shape_at[k])
        self.seen = rng.choice((0, 1))
        have, use = rng.choice((0, 1, 1)), rng.choice((0, 1, 1))
        o.u32(SOUND_SYSTEM, self.sound_block if have else 0)
        o.u32(USE_SOUND, use)
        p.probe_em_render_world(home, ident, grid, (I32 * 6)(*counts), self.seen, have, use)
        # The contact the home team holds of it.
        types = bytes(rng.choice((0, 1, 2)) for _ in range(3))
        tags = bytes(rng.randrange(2) for _ in range(3))
        record = o.alloc(0x60)
        o.write(record, bytes(0x60))
        o.write(record + 8, types)
        o.write(record + 0xe, tags)
        o.u32(a + 0x44, record)
        # Its place on the map (the cell the visibility flags are read at: the elemental's own, mostly).
        row, col = (rng.randrange(0, 160), rng.randrange(0, 160)) if rng.random() < 0.8 else (rng.randrange(-2, 400),
                                                                                              rng.randrange(-2, 400))
        place = o.alloc(0x24)
        o.write(place, bytes(0x24))
        o.write(place + 4, struct.pack('<2i', row, col))
        o.u32(a + 0x3c, place)
        p.probe_em_place(self.o2p[a], row, col)
        p.probe_em_contact(self.o2p[a], types, tags)
        self.reset_list()
        self.elog = []
        self.call(RENDER, ecx=a)
        p.probe_el_call(self.o2p[a], 36, (U64 * 12)(), (U64 * 8)())
        o.u32(a + 0x44, 0)
        o.u32(a + 0x3c, 0)
        p.probe_em_place(self.o2p[a], -1, 0)
        p.probe_em_contact(self.o2p[a], None, None)
        self.compare_elog(what)
        self.compare_list(what)
        self.compare_state(a, f'{what}: rendered')
        self.compare_pilots(what)
        self.compare_fatals(what)

    def compare_list(self, what):
        o = self.o
        room = 8 + 3 * fx.MAX_GROUPS + 18 * 4096
        out = (U32 * room)()
        n = self.probe.probe_em_list(out, room)
        port, k = list(out)[:n], 1
        self.check(f'{what}: the draw list\'s groups', len(self.groups), port[0])
        elements = []
        for depth, sortable, made in self.groups:
            got = port[k:k + 3]
            self.check(f'{what}: a group (depth, sortable, count)', [depth & 0xffffffff, sortable, len(made)],
                       [int(fl(got[0])) & 0xffffffff, got[1], got[2]])
            k += 3
            elements += made
        self.check(f'{what}: the elements', len(elements), port[k])
        k += 1
        counts = self.counts
        for i, e in enumerate(elements):
            vt = o.r32(e)
            if vt == LINE_ELEMENT and port[k] == 8:
                orig = [o.r32(e + 4)] + list(struct.unpack('<4I', o.read(e + 0xc, 16))) + \
                    [o.r32(e + 0x1c), o.r32(e + 0x20)]
                got = port[k + 1:k + 8]
                self.check(f'{what}: element {i} (a line)', [hex(w) for w in orig], [hex(w) for w in got])
                k += 8
                counts['lines drawn'] = counts.get('lines drawn', 0) + 1
                continue
            if vt != fx.VFX_ELEMENT or port[k] != 4:
                raise Fail(f'{what}: element {i}: original\'s vtable {vt:#x}, port\'s kind {port[k]}')
            place = port[k + 1]
            orig = list(struct.unpack('<14I', o.read(e + 4, 56)))
            got = port[k + 2:k + 16]
            k += 16
            if place >= 6 or orig[2] != self.shape_at[place]:
                raise Fail(f'{what}: element {i}: original\'s shape {orig[2]:#x}, port\'s sensor shape {place}')
            counts[f'blips drawn (sensor shape {place})'] = counts.get(f'blips drawn (sensor shape {place})', 0) + 1
            orig[2] = 0
            orig[7] = 0 if orig[7] == 0 else 0xffffffff
            orig[10:14] = got[10:14] = [0, 0, 0, 0]  # (no name written: the element region's old bytes)
            cut = lambda b: b[:b.index(0) + 1].ljust(8, b'\0') if 0 in b else b
            for w in (orig, got):
                b = struct.pack('<4I', *w[10:14])
                w[10:14] = list(struct.unpack('<4I', cut(b[:8]) + bytes(8)))
            if orig != got:
                raise Fail(f'{what}: element {i}: original {[hex(w) for w in orig]}, port {[hex(w) for w in got]}')

def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 600
    start = time.time()
    rng = random.Random(1112)
    t = ElemRender(rng)
    o, p = t.o, t.probe
    counts = t.counts
    t.ident_of = {}
    done = 0
    try:
        terrobj_world(t, rng, PACKET_KIND)
        t.make_sides()
        p.probe_bd_hooks()
        t.setup_elementals()
        t.compare_all('the sides made')
        for k in tb.BUILDINGS:
            for ident in t.idents[k]:
                t.piece_world()
                t.new_building(k, f'{fx.NAMES[k]} {ident}', ident, listed=0)
        t.marine_world(rng)
        t.prepare(rng)
        t.compare_all('the walkers\' world made')
        t.stand_ins()
        for r in range(rounds):
            t.round(rng, r)
            done += 1
        p.probe_mr_unhook()
        p.probe_el_unhook()
        p.probe_bd_unhook()
        p.probe_to_unhook()
        p.probe_tr_unhook()
        p.probe_fx_unhook()
        t.pilots_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e} (after {counts})')
    except UcError as e:
        eip = o.uc.reg_read(UC_X86_REG_EIP)
        finish(False, f'FAIL: the original stopped at {eip:#x} ({e}), after {counts}')
    fns = ', '.join(f'{k}: {v}' for k, v in sorted(counts.items(), key=str))
    finish(True, f'PASS: {done} of {rounds} rounds ({fns}); {time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
