"""Elemental::onScreen (MC1-111, docs/elementals.md "Drawn"), against the original x86. On test_elemmove.py's world (the
real map and Terrain, the sides, real pilots, the elementals made from type 653 "Hicks" with a profile).

    .venv/bin/python tests/differential/test_elemscreen.py [rounds]

Each round draws one elemental's state and moves it (mostly about another object, so the camera sees it), draws camera 1
(test_effects.py's set_eye: its projection, size, spot on the map's picture, active or not, scale 1 or 100 or 50,
sometimes none), whether the old projection is used (useOldProject), and the turn; then calls onScreen on both sides and
compares the answer, the screen position (bits) and windowsVisible, then the whole elemental, its actor and its pilot.
BigGameObject's onScreen (which the port ran for an elemental until MC1-111) is run on the port's side on the same
camera, and the rounds where it answers or places differently are counted.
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
from test_effects import I32, TURN, U64  # noqa: E402
from test_elemmove import ElemMove, s8  # noqa: E402,F401
from test_elementals import PACKET_KIND, u32  # noqa: E402
from test_terrobjs import terrobj_world  # noqa: E402
from fastfiles import s32  # noqa: E402

ON_SCREEN = 0x0065da40
USE_OLD_PROJECT = 0x0080941c


class ElemScreen(ElemMove):
    def __init__(self, rng):
        super().__init__(rng)
        self.probe.probe_em_project.argtypes = [I32, I32]
        self.probe.probe_em_project.restype = None

    def round(self, rng, r):
        o, p = self.o, self.probe
        a = rng.choice(self.walkers)
        what = f'round {r}: elemental {a:#x}'
        self.draw(rng, a)
        # Where it is: about another object's place, mostly (the camera is drawn about the objects').
        if rng.random() < 0.7:
            others = [x for x in self.kind if x != a]
            x, y, z = self.position(rng.choice(others) if others else a)
            self.write_fields(a, [(0x18, struct.pack('<3f', f32(x + rng.uniform(-400, 400)),
                                                     f32(y + rng.uniform(-400, 400)), f32(z + rng.uniform(-20, 60))))])
        # What the screen words held before (onScreen writes them whatever the camera is).
        junk = rng.choice((0, 0, bits(rng.uniform(-900, 900))))
        self.write_fields(a, [(0x54, struct.pack('<2I', junk, junk ^ 0x3f800000))])
        self.set_eye()
        old, turn = rng.choice((0, 0, 1)), rng.randrange(1, 1 << 20)
        o.u32(USE_OLD_PROJECT, old)
        o.u32(TURN, turn)
        p.probe_em_project(old, turn)
        self.compare_state(a, f'{what}: drawn')
        out = (U64 * 8)()
        ans = s32(self.call(ON_SCREEN, ecx=a))
        c = p.probe_el_call(self.o2p[a], 35, (U64 * 12)(), out)
        self.check(f'{what}: its answer', ans, c)
        self.check(f'{what}: its screen position', (o.r32(a + 0x54), o.r32(a + 0x58)), (u32(out[0]), u32(out[1])))
        self.check(f'{what}: windowsVisible', o.r32(a + 0x60), u32(out[5]))
        counts = self.counts
        key = f'onScreen answers {c} ({"old" if old else "terrain"} projection, camera {"on" if self.camera_there else "off"})'
        counts[key] = counts.get(key, 0) + 1
        same = (ans, o.r32(a + 0x54), o.r32(a + 0x58)) == (s32(u32(out[2])), u32(out[3]), u32(out[4]))
        counts['BigGameObject::onScreen the same'] = counts.get('BigGameObject::onScreen the same', 0) + int(same)
        counts['BigGameObject::onScreen different'] = counts.get('BigGameObject::onScreen different', 0) + int(not same)
        self.compare_state(a, f'{what}: onScreen')
        self.compare_pilots(what)
        self.compare_fatals(what)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 1500
    start = time.time()
    rng = random.Random(1111)
    t = ElemScreen(rng)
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
