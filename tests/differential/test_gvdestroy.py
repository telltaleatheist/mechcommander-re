"""GroundVehicleType::handleDestruction (0x66a120, MC1-217) against the original x86.

    .venv/bin/python tests/differential/test_gvdestroy.py [worlds [steps]]

test_gvnet.py's world (the real map, real pilots, groups, sensors and teams), each round a vehicle destroyed: its group
and whether it is the group's point, its sensor, the map-edge word (+0x79c), the status, +0x794 and +0x798, its side
against the home team's, and the collider (none or another unit). The call's answer, the pilot (MechWarrior::triggerAlarm
is real on both sides), the group, the sensor, the interface's calls (SetPoint and RemoveMech, logged), the side cues and
the vehicle's words are compared.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402
from original import finish  # noqa: E402
from terrain import GAME_MAP, Fail, f32  # noqa: E402
from test_effects import I32, P, U64  # noqa: E402
from test_gvnet import GVNet  # noqa: E402
from test_mover import MAX_SENSORS  # noqa: E402
from test_refit import TMAP_GLOBAL  # noqa: E402
from test_wchunk import FILE_CTOR, FILE_DELETE, FILE_DTOR, FILE_NEW, FILE_WRITE_STRING  # noqa: E402
from fastfiles import s32  # noqa: E402

SIGNATURES = {
    'probe_gd_hooks': ([I32], None), 'probe_gd_destroy': ([P, P], I32), 'probe_gd_cues': ([I32, ctypes.POINTER(I32)], None),
    'probe_gd_words': ([P, ctypes.POINTER(ctypes.c_uint32)], None),
    'probe_gh_log': ([ctypes.POINTER(U64), I32], I32),
}
DESTRUCTION, REMOVE_MECH, SET_POINT = 0x0066a120, 0x006d05f0, 0x006d3180
FRIENDLY, ENEMY = 0x00809464, 0x00809468
BLOCKS = (0x66a120, 0x66a147, 0x66a152, 0x66a15e, 0x66a168, 0x66a16d, 0x66a17d, 0x66a193, 0x66a19f, 0x66a1a1,
          0x66a1d8, 0x66a1e2, 0x66a1e4, 0x66a1ee)
NOT_REACHED = {0x66a138: 'no pilot (Fatal, then a call through 0): test_gvdestroy_bounds.cpp'}


class GVDestroy(GVNet):
    def __init__(self):
        super().__init__()
        o = self.o
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.hit = {}
        self.dlog = []

        def hit(uc, address, size, user):
            self.hit[address] = self.hit.get(address, 0) + 1
        for a in BLOCKS:
            o.uc.hook_add(UC_HOOK_CODE, hit, None, begin=a, end=a)
        o.stub_function(REMOVE_MECH, lambda o: self.dlog.append((73, o.arg(0))) or 0, 4)
        o.stub_function(SET_POINT, lambda o: self.dlog.append((71, o.arg(0), o.arg(1))) or 0, 8)
        self.probe.probe_gd_hooks(1)

    def step(self, rng, what):
        o, p = self.o, self.probe
        prep = self.prepare(rng, what)
        if prep is None:
            return
        m, pilot = prep
        self.count_round = getattr(self, 'count_round', 0) + 1
        if len(self.groups) and rng.random() < 0.8:
            g = rng.choice(self.groups)
            self.mover_set(m, ptrs=[(0x188, g, self.o2p[g])])
            point = rng.choice((m, m, 0, rng.choice(self.mine)))
            if point and not o.r32(point + 0x124):
                point = m
            o.u32(g + 0x3c, point)
            p.probe_mo_group_set(self.o2p[g], s32(o.r32(g + 4)), self.ports[point] if point else None)
        else:
            self.mover_set(m, ptrs=[(0x188, 0, 0)])
        if not o.r32(m + 0x128) and rng.random() < 0.6 and len(self.handed) < MAX_SENSORS:
            self.hand_sensor(rng, what, m, False)
            s = self.handed[-1]
            self.mover_set(m, ptrs=[(0x128, s, self.sensors[s])])
        speed = f32(rng.choice((0.0, 0.8, 1.0, 12.5)))
        self.mover_set(m, [(0x79c, struct.pack('<i', rng.choice((0, 0, 1)))), (0x30, struct.pack('<i', rng.choice((0, 0, 1, 2)))),
                           (0x794, struct.pack('<f', speed)), (0x798, bytes(rng.randrange(256) for _ in range(4))),
                           (0x34, struct.pack('<i', rng.choice((1, -1, 0)))), (0xc, struct.pack('<i', rng.choice((7, 0x1234, 0xfffff))))])
        others = [a for a in self.mine if a != m]
        collider = rng.choice(others + [0]) if others else 0
        cues = rng.choice(((0, 0), (1, 0), (0, 1), (1, 1)))
        o.u32(FRIENDLY, cues[0])
        o.u32(ENEMY, cues[1])
        p.probe_gd_cues(1, (I32 * 2)(*cues))
        self.dlog = []
        p.probe_gh_log((U64 * 256)(), 256)
        hits_before = set(self.hit)
        try:
            ret = self.call(DESTRUCTION, ecx=0, args=(m, collider)) & 0xffffffff
        except UcError as e:
            raise Fail(f'{what}: the original stopped ({e}) at {o.uc.reg_read(UC_X86_REG_EIP):#x}; vehicle {m:#x}')
        pret = p.probe_gd_destroy(self.ports[m], self.ports[collider] if collider else None)
        self.check(f'{what}: the answer', s32(ret), pret)
        out = (U64 * 256)()
        n = p.probe_gh_log(out, 256)
        port, i = [], 0
        while i < n:
            size = 3 if out[i] == 71 else 2
            port.append(tuple(int(x) & 0xffffffff for x in out[i:i + size]))
            i += size
        self.check(f'{what}: the interface\'s calls', [tuple(x & 0xffffffff for x in e) for e in self.dlog], port)
        self.dlog = []
        cc = (I32 * 2)()
        p.probe_gd_cues(0, cc)
        self.check(f'{what}: the side cues', (s32(o.r32(FRIENDLY)), s32(o.r32(ENEMY))), (cc[0], cc[1]))
        w = (ctypes.c_uint32 * 3)()
        p.probe_gd_words(self.ports[m], w)
        self.check(f'{what}: the vehicle\'s status, +0x794 and +0x798', (o.r32(m + 0x30), o.r32(m + 0x794), o.r32(m + 0x798)), tuple(w))
        self.rounds[0] = self.rounds.get(0, 0) + 1
        self.compare_everything(what)


def main():
    worlds = int(sys.argv[1]) if len(sys.argv) > 1 else 100
    steps = int(sys.argv[2]) if len(sys.argv) > 2 else 40
    rng = random.Random(12171)
    t = GVDestroy()
    name = 'Achilles'
    try:
        if t.load(name) != 0:
            raise Fail(f'{name}: the map did not load')
        t.dump_stubs()
        gm = t.o.r32(GAME_MAP)
        t.gm, t.height, t.width = gm, s32(t.o.r32(gm + 4)), s32(t.o.r32(gm + 8))
        t.anywhere, _ = t.points(rng, 40)
        t.map_name = name
        t.make_move_map(rng)
        for _ in range(worlds):
            t.world(rng, steps)
        t.drop_move_map()
        for a in (FILE_NEW, FILE_CTOR, FILE_WRITE_STRING, FILE_DTOR, FILE_DELETE):
            t.o.stubs.pop(a, None)
        t.o.u32(TMAP_GLOBAL, 0)
        t.unload(name)
        t.probe.probe_gd_hooks(0)
        t.probe.probe_mo_unhook()
        t.probe.probe_tm_unhook()
        t.probe.probe_gn_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e}')
    missed = [hex(a) for a in BLOCKS if a not in t.hit]
    finish(not missed, f'{"ok" if not missed else "NOT REACHED " + str(missed)}: {worlds} worlds of {steps} rounds '
                       f'({t.rounds.get(0, 0)} destroyed); blocks reached {sum(1 for a in BLOCKS if a in t.hit)}/{len(BLOCKS)}: as the original')


if __name__ == '__main__':
    main()
