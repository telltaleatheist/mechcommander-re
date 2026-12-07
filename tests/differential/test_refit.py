"""The refit, capture and carrier orders (MC1-108, docs/pilots.md "Part 2e"), against the original x86: TacticalOrder's
execute and status for codes 0x15 (capture), 0x16 (refit by a vehicle), 0x17 (refit in a bay), 0x18 (load into a
carrier) and 0x19 (unload), and with them DoRefit, GroundVehicle's and BattleMech's own slots, Mover::needsRefit and
Mover::calcOptimalRange, and the code 0x10 an elemental in a carrier takes (execute and status aim at the carrier).

    .venv/bin/python tests/differential/test_refit.py [worlds]

test_mover_paths.py's world (the real map, the pilots, the object map, the paths) with every mover of a kind the
orders read: a mech (class 2), a vehicle (3), an elemental (4), each in a block of 0x950 bytes of objectCache on both
sides (the original's, the port's object of its class), the original's vtable the plain Mover's with the slots the
port has for the class (BattleMech's isCaptureable; GroundVehicle's isCaptureable, getRefitPoints and
burnRefitPoints) and an elemental's the real one. Buildings and repair bays (classes 0x10 and 0x1b) are made beside
them, in ordinary memory, with the real vtables. Each round draws the order's code, the unit and the targets, their
fields past the Mover's 0x8a0 bytes, parts (the body's locations, armor, ammo), alignments and states, then calls
execute or status on both sides and compares everything.
"""
import ctypes
import math
import os
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import s32  # noqa: E402
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402
from original import finish  # noqa: E402
from terrain import GAME_MAP, Fail, f32  # noqa: E402
from test_effects import I32, P, U64  # noqa: E402
from test_gameobj import POINTERS  # noqa: E402
from test_move import OM_ADD, OM_REMOVE  # noqa: E402
from test_mover import ADD_SALVAGE, HEAP_FREE, HEAP_MALLOC, VT_MOVER  # noqa: E402
from test_gameobj import CLAN_LIST, IS_LIST, CAPTURE_RANGE  # noqa: E402
from test_mover_paths import MoverPaths, ORDERS, PILOT_VEHICLE  # noqa: E402
from warrior import CALC_OPTIMAL_RANGE  # noqa: E402
from test_teams import FATAL  # noqa: E402
from test_wchunk import FILE_CTOR, FILE_DELETE, FILE_DTOR, FILE_NEW, FILE_WRITE_STRING  # noqa: E402

MECH, VEHICLE, ELEMENTAL, BUILDING, TREE, TREE_TYPE = range(6)
BLOCK = 0x950  # the original's block for each mover
VT_BUILDING, VT_TREE = 0x0077cb58, 0x0077f89c
# The slots the port has for a class: BattleMech::isCaptureable; GroundVehicle's isCaptureable, getRefitPoints and
# burnRefitPoints.
SLOTS = {MECH: {0x120: 0x00682a80}, VEHICLE: {0x120: 0x0066a340, 0x1b0: 0x0066a390, 0x1b4: 0x0066a3b0},
         ELEMENTAL: {0x11c: 0x0065bc00}}
CLASS = {MECH: 2, VEHICLE: 3, ELEMENTAL: 4, BUILDING: 0x10, TREE: 0x1b}
# A class's fields past the base's: (offset, size) of the plain data, and the offsets of the pointers by slot.
DATA = {MECH: [(0x8a8, 2), (0x940, 4)],
        VEHICLE: [(0x8c4, 4), (0x8c8, 4), (0x8cc, 4), (0x8e8, 4), (0x924, 1)],
        ELEMENTAL: [],
        BUILDING: [(0xe0, 4), (0xe8, 1)],
        TREE: [(0x110, 4), (0x114, 1), (0x12c, 4), (0x130, 4)]}
PTRS = {MECH: [], VEHICLE: [0x8ec + 4 * i for i in range(10)] + [0x914 + 4 * i for i in range(4)],
        ELEMENTAL: [0x8d4], BUILDING: [0xf0 + 4 * i for i in range(4)],
        TREE: [0x11c + 4 * i for i in range(4)] + [0x134]}
TMAP_GLOBAL, REAL_SALVAGE_COUNT, ADD_SALVAGE_STRING = 0x00809ef4, 0x0080a3f0, 0x00745830
ACTIVATE_MECH = 0x006d05a0  # InterfaceObject::ActivateMech(partId): hooked, a stand-in counts on both sides
GLOBALS = (0x007dfe60, 0x007dfe74, 0x007dfe8c, 0x007dfe94)  # RefitRange, RefitCostArray, RefitTime, RefitAmount
# Functions the round must reach (counted as they run in the original), by address.
COVER = {0x006c7a40: 'DoRefit', 0x006785b0: 'calcLegStatus', 0x00678630: 'calcTorsoStatus', 0x00745b00: 'AddSalvage', 0x00745be0: 'RemoveSalvage',
         0x0068c310: 'needsRefit', 0x0068bc40: 'calcOptimalRange', 0x0066a340: 'GroundVehicle::isCaptureable',
         0x0066a390: 'getRefitPoints', 0x0066a3b0: 'burnRefitPoints', 0x00682a80: 'BattleMech::isCaptureable',
         0x00695240: 'TreeBuilding::getRefitPoints', 0x00695260: 'TreeBuilding::burnRefitPoints',
         0x0065bc00: 'Elemental::inTransport', 0x00687d20: 'playMessage', 0x00745830: 'AddSalvageString', 0x006d05a0: 'ActivateMech'}
# (reached by the direct DoRefit test, test_refit_direct.py: a mech's leg location mending takes a long refit the world's
# few rounds rarely give)
DIRECT = ('calcLegStatus', 'calcTorsoStatus', 'RemoveSalvage')
KINDS = (VEHICLE, MECH, ELEMENTAL, VEHICLE, MECH, VEHICLE, ELEMENTAL, MECH)
PILOT_ALIGNMENT = 0x68
SIGNATURES = {
    'probe_rf_new': ([ctypes.c_int32], P), 'probe_rf_type_tree': ([P, ctypes.c_uint32], None),
    'probe_rf_init': ([P], None), 'probe_rf_destroy': ([P], None), 'probe_rf_set': ([ctypes.c_int32, P, ctypes.c_char_p, ctypes.POINTER(U64)], None),
    'probe_rf_get': ([ctypes.c_int32, P, ctypes.c_char_p, ctypes.POINTER(U64)], None),
    'probe_rf_body_set': ([P, ctypes.c_int32, ctypes.c_float, ctypes.c_int32, ctypes.c_int32], None),
    'probe_rf_body_get': ([P, ctypes.c_int32, ctypes.POINTER(ctypes.c_float), ctypes.POINTER(ctypes.c_int32),
                           ctypes.POINTER(ctypes.c_int32)], None),
    'probe_rf_tmap_new': ([], P), 'probe_rf_tmap_set': ([ctypes.c_int32, ctypes.POINTER(P)], None),
    'probe_rf_tmap_get': ([ctypes.POINTER(ctypes.c_int32), ctypes.POINTER(P)], None),
    'probe_ar_fatal_report': ([ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32], ctypes.c_int32),
    'probe_rf_tmap_add': ([P], ctypes.c_int32),
    'probe_rf_tmap_remove': ([P, ctypes.c_int32], ctypes.c_int32), 'probe_rf_tmap_refreshes': ([], ctypes.c_int32),
    'probe_rf_status': ([P, ctypes.c_int32], ctypes.c_int32),
    'probe_rf_slot': ([P, ctypes.c_int32, ctypes.c_float], ctypes.c_int32),
    'probe_rf_range': ([P, P], ctypes.c_int32),
    'probe_rf_activate_hook': ([], None), 'probe_rf_activated': ([ctypes.POINTER(ctypes.c_int32)], None),
    'probe_rf_globals': ([ctypes.POINTER(ctypes.c_float)], None),
    'probe_rf_network': ([ctypes.c_int32], None), 'probe_rf_queue': ([ctypes.POINTER(ctypes.c_uint32)], ctypes.c_int32),
    'probe_rf_do_refit': ([P, ctypes.c_float, ctypes.POINTER(ctypes.c_float), ctypes.c_int32], ctypes.c_int32),
}


class Refit(MoverPaths):
    mover_count = (7, 9)

    def __init__(self):
        super().__init__()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        # A network game's block on the original's side: its queue of hit chunks (+0x438, the words from +0x43c) in room.
        o = self.o
        self.net_rng = random.Random(10804)  # (apart from the world's: the network rounds change none of its draws)
        self.net_block = o.alloc(0x43c + 4 * 0x400 + 0x40)
        o.write(self.net_block, bytes(0x43c + 4 * 0x400 + 0x40))
        self.kinds = {}
        self.made = 0
        self.vtables = {}
        self.buildings = []
        self.counts = {}
        o = self.o
        for kind, slots in SLOTS.items():
            vt = o.alloc(0x400)
            o.write(vt, o.read(VT_MOVER, 0x400))
            for slot, fn in slots.items():
                o.u32(vt + slot, fn)
            self.vtables[kind] = vt
        self.vtables[BUILDING], self.vtables[TREE] = VT_BUILDING, VT_TREE
        self.carry_forced = True
        self.tidy = False
        self.carry_states = (0, 1, 2, 3, 4, 5, 0xff)
        self.covered = {}
        self.weapon_data = set()
        # The tactical map's salvage list: one map, its string and window hooks counting on both sides.
        self.tmap = o.alloc(0x800)
        o.write(self.tmap, bytes(0x800))
        window, vt, refresh = o.alloc(0x10), o.alloc(0x100), o.alloc(0x10)
        self.tmap_links = (window, vt, refresh)
        self.tmap_link()
        self.hook_calls = [0, 0]
        self.refreshes = 0  # the original's RefreshSalvage (0x00745cd0), stood in

        def tick(k):
            self.hook_calls[k] += 1
            return 0
        o.stub_function(ADD_SALVAGE_STRING, lambda o: tick(0), 4)
        o.stub_function(refresh, lambda o: tick(1), 0)
        o.stub_function(0x00745cd0, lambda o: setattr(self, 'refreshes', self.refreshes + 1) or 0, 0)
        self.probe.probe_rf_tmap_new()
        self.activated = [0, 0, 0]  # the original's ActivateMech: calls, last part id, the ids' sum

        def activate(o):
            self.activated[0] += 1
            self.activated[1] = o.arg(0)
            self.activated[2] = (self.activated[2] + o.arg(0)) & 0xffffffff
            return 0
        o.stub_function(ACTIVATE_MECH, activate, 4)
        self.probe.probe_rf_activate_hook()

        def hit(uc, address, size, name):
            self.covered[name] = self.covered.get(name, 0) + 1
        for address, name in COVER.items():
            o.uc.hook_add(UC_HOOK_CODE, hit, name, begin=address, end=address)

    def dump_stubs(self):
        o = self.o
        # The hit chunk's debug dump (a chunk that doesn't fit its word): its file stood in for, as test_wchunk does, so the
        # original allocates nothing for it (the port's dump goes to a hook that none is set for)
        vt = o.alloc(0x40)
        o.stub_import(vt + 8, lambda o: 0, 4)
        o.stub_import(vt + 0xc, lambda o: 0)

        def ctor(o):
            o.u32(o.ecx, vt)
            return o.ecx
        o.stub_function(FILE_NEW, lambda o: o.alloc(0x4c))
        o.stub_function(FILE_CTOR, ctor)
        o.stub_function(FILE_WRITE_STRING, lambda o: 0, 4)
        o.stub_function(FILE_DTOR, lambda o: 0)
        o.stub_function(FILE_DELETE, lambda o: 0)

    def count(self, key):
        self.counts[key] = self.counts.get(key, 0) + 1

    # The world: no network game, but in a server's round now and then (sendRefitChunks: network_round).
    def set_world(self):
        self.mp = 0
        super().set_world()

    def real_class_4(self, a):
        return self.kinds.get(a) == ELEMENTAL

    # Units.
    # The tactical map's salvage list.
    def tmap_link(self):
        # (the map's window, its vtable's refresh and the global naming the map: written again each time, as a
        # world's setup may clear what it does not know of)
        o = self.o
        window, vt, refresh = self.tmap_links
        o.u32(window, vt)
        o.u32(vt + 0x40, refresh)
        o.u32(self.tmap + 0x73c, window)
        o.u32(TMAP_GLOBAL, self.tmap)

    def salvage_set(self, count, entries):
        self.salvage_start = (count, [hex(x) for x in entries[:4]])
        self.tmap_link()
        """The list's count and entries (original addresses, 100 of them) on both sides; the hook counts at 0."""
        o = self.o
        o.u32(self.tmap + 0x5a8, count)
        entries = list(entries) + [0] * (100 - len(entries))
        o.write(self.tmap + 0x5ac, struct.pack('<100I', *entries))
        ports = (P * 100)(*[self.ports[x] if x else None for x in entries])
        self.probe.probe_rf_tmap_set(count, ports)
        self.hook_calls[:] = [0, 0]
        self.refreshes = 0
        o.u32(REAL_SALVAGE_COUNT, 0)

    def compare_activated(self, what):
        out = (ctypes.c_int32 * 3)()
        self.probe.probe_rf_activated(out)
        port = [out[0], out[1] & 0xffffffff, out[2] & 0xffffffff]
        if self.activated != port:
            raise Fail(f'{what}: ActivateMech (calls, last id, sum): original {self.activated}, port {port}')

    def compare_salvage(self, what):
        o = self.o
        out, ports = (ctypes.c_int32 * 4)(), (P * 100)()
        self.probe.probe_rf_tmap_get(out, ports)
        orig = [s32(o.r32(self.tmap + 0x5a8)), s32(o.r32(REAL_SALVAGE_COUNT)), *self.hook_calls]
        if orig != list(out):
            raise Fail(f"{what}: salvage count, realSalvageCount and hook calls: original {orig}, port {list(out)}")
        for i in range(100):
            a = o.r32(self.tmap + 0x5ac + 4 * i)
            c = self.p2o.get(ports[i], ('?', hex(ports[i]))) if ports[i] else 0
            if a != c:
                raise Fail(f'{what}: salvage[{i}] original {a:#x}, port names {c if isinstance(c, str) else hex(c)}; '
                           f'started with {self.salvage_start}; counts orig {s32(o.r32(self.tmap + 0x5a8))}, port {out[0]}')

    def new_mover(self, rng, what):
        kind = KINDS[self.made % len(KINDS)]
        self.made += 1
        o, p = self.o, self.probe
        a = self.call(HEAP_MALLOC, ecx=self.cache_orig, args=(BLOCK,)) & 0xffffffff
        c = p.probe_rf_new(kind)
        self.check(f'{what}: its block', a, p.probe_mo_block(c))
        self.zero_slack(self.cache_orig, a, BLOCK)
        o.u32(a, self.vtables[kind])
        self.pair(a, c)
        self.big[a] = True
        self.ports[a] = c
        self.blocks[a] = [(a, BLOCK)]
        self.mine.append(a)
        self.kinds[a] = kind
        raw, words = self.port_words(a)
        o.write(a + 4, bytes(raw[4:]))
        for off, k in self.ptr_index.items():
            o.u32(a + off, self.p2o.get(words[k], 0) if words[k] else 0)
        self.tail_from_port(a)
        self.call(o.r32(VT_MOVER + 4), ecx=a)  # (Mover::init, as the plain mover's)
        p.probe_rf_init(c)
        self.compare_everything(f'{what}: init')
        self.mover_set(a, fields=((0x80, struct.pack('<i', 100)),))
        return a

    def body_count(self, rng):
        # (a mech's legs and torso are locations 6, 7 and 1: DoRefit asks for the mech's calcLegStatus past seven)
        return rng.choice((7, 8, 8, rng.randrange(1, 9)))

    def give_parts(self, rng, m, what):
        super().give_parts(rng, m, what)
        if self.kinds[m] == ELEMENTAL:
            pass

    def vcall(self, addr, slot, args, what):
        if slot == 8 and self.kinds.get(addr) in (ELEMENTAL, VEHICLE, MECH):
            # (the vtables here are the plain mover's: Mover's destroy runs on both sides; the vehicle's own is
            # compared by diff_gvehicles, the mech's by diff_mechs)
            self.call(self.o.r32(VT_MOVER + 8), ecx=addr)
            self.probe.probe_rf_destroy(self.ports[addr])
            return None
        return super().vcall(addr, slot, args, what)

    def tail_image(self, a):
        img, ptrs = ctypes.create_string_buffer(0x960), (U64 * 16)()
        self.probe.probe_rf_get(self.kinds[a], self.ports[a], img, ptrs)
        return bytearray(img.raw), ptrs

    def tail_from_port(self, a):
        """The port's constructed tail in the original's (the original's block is zeros)."""
        img, ptrs = self.tail_image(a)
        for off, size in DATA[self.kinds[a]]:
            self.o.write(a + off, bytes(img[off:off + size]))
        for slot, off in enumerate(PTRS[self.kinds[a]]):
            self.o.u32(a + off, self.p2o.get(ptrs[slot], 0) if ptrs[slot] else 0)

    def tail_set(self, a, fields=(), ptrs=()):
        """Fields past the base's, on both sides: (offset, bytes) and (offset, original, port)."""
        kind = self.kinds[a]
        img, words = self.tail_image(a)
        for off, b in fields:
            img[off:off + len(b)] = b
            self.o.write(a + off, b)
        for off, orig, port in ptrs:
            words[PTRS[kind].index(off)] = port or 0
            self.o.u32(a + off, orig)
        self.probe.probe_rf_set(kind, self.ports[a], bytes(img), words)

    def compare_tail(self, a, what):
        kind, o = self.kinds[a], self.o
        img, words = self.tail_image(a)
        for off, size in DATA[kind]:
            if o.read(a + off, size) != bytes(img[off:off + size]):
                raise Fail(f'{what}: +{off:#x} original {o.read(a + off, size).hex()}, '
                           f'port {bytes(img[off:off + size]).hex()}')
        for slot, off in enumerate(PTRS[kind]):
            port = words[slot]
            named = self.p2o.get(port, ('?', hex(port))) if port else 0
            if o.r32(a + off) != named:
                raise Fail(f'{what}: +{off:#x} original {o.r32(a + off):#x}, port names {named}')

    def compare_bodies(self, a, what):
        o = self.o
        body, n = o.r32(a + 0xf8), o.read(a + 0xfc, 1)[0]
        for i in range(n if body else 0):
            cur, mx, st = ctypes.c_float(), ctypes.c_int32(), ctypes.c_int32()
            self.probe.probe_rf_body_get(self.ports[a], i, ctypes.byref(cur), ctypes.byref(mx), ctypes.byref(st))
            oc = struct.unpack('<f', o.read(body + 0x14 * i + 0xc, 4))[0]
            if abs(oc - cur.value) > 1e-4 * max(1.0, abs(oc)) or o.read(body + 0x14 * i + 0x11, 1)[0] != mx.value \
                    or o.read(body + 0x14 * i + 0x12, 1)[0] != st.value:
                raise Fail(f'{what}: body {i}: original {oc!r}, {o.read(body + 0x14 * i + 0x11, 2).hex()}, '
                           f'port {cur.value!r}, {mx.value:#x}, {st.value:#x}')

    def compare_mover(self, addr, what):
        super().compare_mover(addr, what)
        if addr in self.kinds:
            self.compare_tail(addr, what)
            self.compare_bodies(addr, what)

    def compare_memory(self, what):
        try:
            super().compare_memory(what)
        except Fail as e:
            import re
            dm = re.search(r'destroy (0x[0-9a-f]+)', what)
            if dm:
                x = int(dm.group(1), 16)
                e = Fail(f'{e} [destroyed kind {self.kinds.get(x)}, parts {[hex(self.o.r32(x + off)) for off in (0xf8, 0x10c, 0x114, 0x11c)]}, '
                         f'counts {[self.o.read(x + off, 1)[0] for off in (0xfc, 0x110, 0x120)]}]')
            m = re.search(r'from (0x[0-9a-f]+)', str(e))
            if m:
                at = int(m.group(1), 16)
                near = [(hex(a), hex(b), hex(sz), self.kinds.get(a)) for a, bl in self.blocks.items() for b, sz in bl
                        if b - 0x40 <= at < b + sz + 0x40]
                owners = [(hex(a), hex(off)) for a in self.mine for off in (0xf8, 0x10c, 0x114, 0x11c, 0x1c8, 0x1cc, 0x14, 0x124, 0x3c)
                          if abs(self.o.r32(a + off) - at) < 0x20]
                raise Fail(f'{e} [owners {owners}; near {near}; mine {[hex(x) for x in self.mine]}; buildings {[hex(x) for x in self.buildings]}]')
            raise

    def compare_everything(self, what):
        if os.environ.get('SHOWFATAL'):
            text = ctypes.create_string_buffer(512)
            k = 0
            while self.probe.probe_ar_fatal_report(k, text, 512) >= 0:
                print('PORT FATAL', what, text.value, flush=True)
                k += 1
            print('ORIG FATALS', self.orig_fatals, flush=True)
        super().compare_everything(what)
        for b in self.buildings:
            self.compare_image(b, f'{what}: building {b:#x}')
            self.compare_tail(b, f'{what}: building {b:#x}')

    # Buildings and repair bays.
    def new_building(self, rng, kind, what):
        o, p = self.o, self.probe
        a = self.call(HEAP_MALLOC, ecx=self.cache_orig, args=(0x140,)) & 0xffffffff
        c = p.probe_rf_new(kind)
        self.check(f'{what}: its block', a, p.probe_mo_block(c))
        self.zero_slack(self.cache_orig, a, 0x140)
        self.blocks[a] = [(a, 0x140)]
        o.write(a, bytes(0x140))  # (a block given back keeps its old bytes: a building's sensor is nothing until set)
        o.u32(a, self.vtables[kind])
        self.pair(a, c)
        self.big[a] = True
        self.ports[a] = c
        self.kinds[a] = kind
        if kind == TREE:
            t = o.alloc(0x80)
            o.write(t, bytes(0x80))
            tc = p.probe_rf_new(TREE_TYPE)
            self.pair(t, tc)
            self.type_tree = getattr(self, 'type_tree', {})
            self.type_tree[a] = (t, tc)
        # the port's constructed base in the original's
        img = self.port_image(a)
        o.write(a + 4, img[4:])
        self.tail_from_port(a)
        self.buildings.append(a)
        return a

    def go_set(self, a, fields=(), ptrs=None):
        img = bytearray(self.port_image(a))
        for off, b in fields:
            img[off:off + len(b)] = b
        cur = [struct.unpack_from('<I', img, off)[0] if off < len(img) else 0 for off in POINTERS]
        for off, v in (ptrs or {}).items():
            cur[POINTERS.index(off)] = v
        self.set_image(a, bytes(img), cur)

    def place_buildings(self, rng, w):
        """Buildings and bays made for the world, on the object map beside its movers."""
        o, p = self.o, self.probe
        self.buildings = []
        for k, kind in enumerate((BUILDING, BUILDING, TREE, TREE, TREE, BUILDING)):
            a = self.new_building(rng, kind, f'{w}: building {k}')
            R = rng.randrange(14 * 3, (self.height - 14) * 3)
            C = rng.randrange(14 * 3, (self.width - 14) * 3)
            x, y = self.center(R, C)
            self.go_set(a, [(4, struct.pack('<i', CLASS[kind])), (0x18, struct.pack('<3f', x, y, 0.0))])
            self.call(OM_ADD, ecx=self.objmap, args=(a,))
            p.probe_mv_objmap(1, self.ports[a], 0, 0)
            self.port_image(a)  # (pairs the record the add made)
            self.zero_slack(self.sys_orig, o.r32(a + 0x3c), 0x24)

    def world_made(self, rng, w):
        self.weapon_data.clear()
        super().world_made(rng, w)
        self.place_buildings(rng, w)
        self.compare_everything(f'{w}: buildings placed')

    def mover_fields(self, rng, m, place=False):
        super().mover_fields(rng, m, place)
        if m in self.kinds:  # (the class is the unit's own)
            self.mover_set(m, [(4, struct.pack('<i', CLASS[self.kinds[m]]))])

    def world_ending(self, rng, w):
        o, p = self.o, self.probe
        for b in self.buildings:
            rec = o.r32(b + 0x3c)
            if rec:
                stand_in = o.stubs.pop(OM_REMOVE, None)
                self.call(OM_REMOVE, ecx=self.objmap, args=(b,))
                p.probe_mv_objmap(3, self.ports[b], 0, 0)
                if stand_in:
                    o.stubs[OM_REMOVE] = stand_in
                self.unpair(rec)
        self.weapon_data.clear()  # (the heap's blocks are given back: an address may be another block's next time)
        super().world_ending(rng, w)
        for b in list(self.buildings):  # (let go as the movers are: destroyed, their blocks back)
            self.call(HEAP_FREE, ecx=self.cache_orig, args=(b,))
            p.probe_mo_drop_cached(self.ports[b])
            del self.blocks[b]
            del self.kinds[b]
            self.buildings = [x for x in self.buildings if x != b]
            self.compare_memory(f'{w}: building {b:#x} let go')
        self.buildings = []

    # State.
    def refit_globals(self, rng):
        """RefitRange, the cost array, RefitTime and RefitAmount: the game system file's, here at random."""
        o = self.o
        vals = [f32(rng.choice((0.0, 30.0, rng.uniform(5, 300)))),
                *[f32(rng.choice((0.5, 1.0, 2.0, rng.uniform(0.25, 4.0)))) for _ in range(6)],
                f32(rng.choice((0.0, 1.0, rng.uniform(0, 8)))), f32(rng.choice((10.0, rng.uniform(1, 120))))]
        o.write(GLOBALS[0], struct.pack('<f', vals[0]))
        o.write(GLOBALS[1], struct.pack('<6f', *vals[1:7]))
        o.write(GLOBALS[2], struct.pack('<f', vals[7]))
        o.write(GLOBALS[3], struct.pack('<f', vals[8]))
        self.probe.probe_rf_globals((ctypes.c_float * 9)(*vals))

    def salvage_item(self):
        if getattr(self, 'salvage', None) is None:
            a = self.o.alloc(0x40)
            self.o.write(a, bytes(0x40))
            c = self.probe.probe_mo_buffer(0x40)
            self.pair(a, c)
            self.salvage = (a, c)
        return self.salvage

    def parts(self, rng, a):
        """The body's locations, the armor (a refit vehicle's points in the fifth), the ammo totals: sane values."""
        o, p = self.o, self.probe
        nb, na = o.read(a + 0xfc, 1)[0] if o.r32(a + 0xf8) else 0, o.read(a + 0x110, 1)[0] if o.r32(a + 0x10c) else 0
        asize = 0x10 * na  # (the block's size: the count it was made with)
        if not o.r32(a + 0x10c) or na < 3:
            blk, host = self.malloc(self.cache_orig, 0x80)
            self.mover_set(a, ptrs=[(0x10c, blk, host)])
            na = rng.randrange(0, 9)
            asize = 0x80
            self.mover_set(a, fields=[(0x110, bytes([na]))])
        if nb < 6 and na > 4:  # (the original reads past a short body list for locations 4 and 5)
            na = 4
            self.mover_set(a, fields=[(0x110, bytes([na]))])
        armor = o.r32(a + 0x10c)
        data = b''.join(struct.pack('<fB3x', f32(rng.choice((0.0, rng.uniform(0, 80)))), rng.randrange(0, 90))
                        if rng.random() < 0.85 else struct.pack('<fB3x', 0.0, 0) for _ in range(8))
        if self.tidy:  # (whole armor: only a body location can be short, which needsRefit looks at one by one)
            data = b''.join(struct.pack('<fB3x', float(mx), mx) for mx in (rng.randrange(0, 90) for _ in range(8)))
        if self.kinds[a] == VEHICLE:  # (the refit points: armor[4].cur)
            e = bytearray(data)
            struct.pack_into('<f', e, 32, f32(rng.choice((0.0, 5.0, rng.uniform(0, 200)))))
            data = bytes(e)
        if self.net_rng.random() < 0.06:
            # (a location's current armor not a number: the x87's compares count it as short and as equal)
            e = bytearray(data)
            struct.pack_into('<f', e, 8 * self.net_rng.randrange(8), float('nan'))
            data = bytes(e)
            self.count('NaN armor')
        host = p.probe_mo_heap_at(self.cache_port, armor)
        self.write_both(armor, host, data[:asize].ljust(asize, b'\0'))
        # the armor's maximums as the locations' current is not above them (random: some full, some hurt)
        body = o.r32(a + 0xf8)
        for i in range(nb):
            mx = rng.randrange(0, 90)
            cur = f32(rng.choice((float(mx), 0.0, rng.uniform(0, mx + 1))))
            st = rng.choice((0, 0, 1, 2))
            if self.tidy:
                cur, st = (f32(rng.choice((0.0, mx * 0.5))), rng.choice((0, 2, 2))) if i in (4, 5) else (float(mx), 0)
            if self.net_rng.random() < 0.04:
                cur = float('nan')
                self.count('NaN structure')
            o.write(body + 0x14 * i + 0xc, struct.pack('<f', cur))
            o.write(body + 0x14 * i + 0x11, bytes([mx, st]))
            p.probe_rf_body_set(self.ports[a], i, cur, mx, st)
        if self.net_rng.random() < 0.05:
            self.mover_set(a, fields=[(0x14c, struct.pack('<f', float('nan')))])  # (the range it had: NaN counts as unchanged)
            self.count('NaN optimal range')
        # the weapons' data (calcOptimalRange sums each rating's figures over the working weapons: every weapon has it)
        inv = o.r32(a + 0x114)
        if inv:
            other, weapons = o.read(a + 0x118, 2)
            for i in range(other, other + weapons):
                da = o.r32(inv + 0x1c * i + 0x18)
                nums = [f32(rng.choice((1.0, 2.0, 3.0, rng.uniform(1, 30)))) for _ in range(62)]
                if self.net_rng.random() < 0.06:
                    pickn = self.net_rng.random()
                    if pickn < 0.4:
                        nums[self.net_rng.randrange(62)] = float('nan')
                    elif pickn < 0.7:  # (all of them: the first figures tie as NaN, then the second's, then the highest rating)
                        nums = [float('nan')] * 62
                    else:  # (every rating's first figure: the sums, their ties and the sort all see it)
                        nums[0::2] = [float('nan')] * 31
                    self.count('NaN range figure')
                figures = struct.pack('<62f', *nums)
                if da in self.weapon_data:
                    self.write_both(da, p.probe_mo_heap_at(self.cache_port, da), figures)
                else:  # (NumRangeRatings pairs of words: 31 of them; the data give_parts made is shorter)
                    da, dc = self.malloc(self.cache_orig, 0xf8)
                    self.write_both(da, dc, figures)
                    self.weapon_data.add(da)
                    o.u32(inv + 0x1c * i + 0x18, da)
                    _, words = self.port_words(a)
                    p.probe_mo_inventory_item(words[self.ptr_index[0x114]], i, o.read(inv + 0x1c * i, 1)[0], dc)
        # the ammo totals: master id, current, maximum (a known component)
        if not o.r32(a + 0x11c):
            blk, host = self.malloc(self.cache_orig, 12 * 5)
            self.write_both(blk, host, bytes(12 * 5))
            self.mover_set(a, ptrs=[(0x11c, blk, host)], fields=[(0x120, bytes([rng.randrange(0, 6)]))])
        n = o.read(a + 0x120, 1)[0]
        tot = o.r32(a + 0x11c)
        ents = []
        for _ in range(n):
            mx = rng.randrange(0, 200)
            ents.append(struct.pack('<3i', rng.randrange(0, 8), mx if self.tidy else rng.choice((mx, 0, rng.randrange(0, mx + 1))), mx))
        if n:
            self.write_both(tot, p.probe_mo_heap_at(self.cache_port, tot), b''.join(ents))

    def unit_state(self, rng, a, pilot_of=None):
        """A unit's fields at random, on both sides: its place, status, side, flags, parts and the class's own."""
        o = self.o
        kind = self.kinds[a]
        if kind in (MECH, VEHICLE, ELEMENTAL):
            self.mover_fields(rng, a, place=True)
            self.mover_set(a, fields=[
                (0x30, struct.pack('<i', rng.choice((0, 0, 0, 1, 2)))),
                (0x34, struct.pack('<i', rng.choice((-1, 0, 1, 1)))),
                (0x5c, bytes([rng.choice((5, 5, 0xd, 0xf, 1))])),
                (0x7c4, struct.pack('<i', rng.choice((0, 0, 1, 3)))),
                (0x1d8, struct.pack('<i', rng.choice((-1, -1, 0, 3))))],
                ptrs=[(0x6c, *(self.salvage_item() if rng.random() < 0.5 else (0, 0)))])
            self.parts(rng, a)
        else:
            fields = [(0x30, struct.pack('<i', rng.choice((0, 0, 0, 1, 2)))),
                      (0x34, struct.pack('<i', rng.choice((-1, 0, 1, 1)))),
                      (0x48, struct.pack('<f', f32(rng.choice((0.0, rng.uniform(0, 200)))))),
                      (0x5c, bytes([rng.choice((5, 5, 0xd, 0xf, 1))]))]
            ptrs = {0x6c: self.salvage_item()[0] if rng.random() < 0.5 else 0}
            if kind == TREE:
                t, tc = self.type_tree[a]
                dmg = rng.choice((0, 50, 100, rng.randrange(0, 400)))
                o.u32(t + 0x30, dmg)
                self.probe.probe_rf_type_tree(tc, dmg)
                ptrs[0x14] = t
            self.go_set(a, fields, ptrs)
        pilots = self.pilots
        pick = lambda: rng.choice(pilots + [None, None])
        if kind == MECH:
            self.tail_set(a, [(0x8a8, bytes([rng.choice((0, 0, 2, 3)), rng.choice((0, 1))])),
                              (0x940, struct.pack('<i', rng.choice((0, 1, 1))))])
        elif kind == VEHICLE:
            ptrs = []
            els = [x for x in self.mine if self.kinds.get(x) == ELEMENTAL]
            for i in range(10):
                x = rng.choice(els) if els and rng.random() < 0.3 else 0
                ptrs.append((0x8ec + 4 * i, x, self.ports[x] if x else 0))
            for i in range(4):
                x = pick()
                ptrs.append((0x914 + 4 * i, x or 0, self.o2p[x] if x else 0))
            self.tail_set(a, [(0x8c4, struct.pack('<i', rng.choice((0, 1)))), (0x8c8, struct.pack('<i', rng.choice((0, 1, 1)))),
                              (0x8cc, struct.pack('<i', rng.choice((0, 1)))), (0x8e8, struct.pack('<i', rng.choice((0, 1, 1)))),
                              (0x924, bytes([rng.choice((0, 1, 2, 3, 4))]))], ptrs)
        elif kind == ELEMENTAL:
            cars = [x for x in self.mine if self.kinds.get(x) == VEHICLE]
            x = rng.choice(cars) if cars and rng.random() < 0.5 else 0
            self.tail_set(a, ptrs=[(0x8d4, x, self.ports[x] if x else 0)])
        elif kind == BUILDING:
            ptrs = []
            for i in range(4):
                x = pick()
                ptrs.append((0xf0 + 4 * i, x or 0, self.o2p[x] if x else 0))
            self.tail_set(a, [(0xe0, struct.pack('<i', rng.choice((0, 1, 1)))), (0xe8, bytes([rng.randrange(256)]))], ptrs)
        elif kind == TREE:
            ptrs = []
            for i in range(4):
                x = pick()
                ptrs.append((0x11c + 4 * i, x or 0, self.o2p[x] if x else 0))
            units = [x for x in self.mine if self.kinds.get(x) in (MECH, VEHICLE)]
            x = rng.choice(units) if units and rng.random() < 0.3 else 0
            ptrs.append((0x134, x, self.ports[x] if x else 0))
            self.tail_set(a, [(0x110, struct.pack('<i', rng.choice((0, 1, 1)))), (0x114, bytes([rng.randrange(256)])),
                              (0x12c, struct.pack('<i', rng.choice((0, 1, 1)))), (0x130, struct.pack('<i', rng.choice((0, 1))))], ptrs)

    # A round.
    def compare_queue(self, what):
        """The hit chunks queued in a server's game: how many, and every word (the cause -5/-6, the location 4 or -1,
        the refit flag and the roster index of the giver, then the receiver)."""
        o = self.o
        words = (ctypes.c_uint32 * 0x400)()
        n = self.probe.probe_rf_queue(words)
        on = o.r32(self.mplayer + 0x438)
        self.check(f'{what}: queued chunks', on, n)
        for k in range(min(n, 0x400)):
            self.check(f'{what}: queued chunk {k}', o.r32(self.mplayer + 0x43c + 4 * k), words[k])
        if n:
            self.count(f'refit chunks queued: {n}')

    def carry_delay(self, rng, code, now):
        """The order's time for the carrier and refit orders' status, at the float edges the original's x87 shows: the
        sum (RefitTime or 5, plus the time) compared unrounded, its rounded float just above the clock; and a NaN, which
        counts as equal and as below. (Drawn apart from the world's rng: the other steps keep their draws.)"""
        if code not in (0x16, 0x17, 0x18, 0x19) or self.carry_fn != 'status':
            return None
        r = self.net_rng
        pick = r.random()
        if pick < 0.12 and not os.environ.get('NONAN'):
            return 0.0 if os.environ.get('ZERO') else float('nan')
        if pick < 0.5:
            return None
        add = struct.unpack('<f', self.o.read(GLOBALS[2], 4))[0] if code in (0x16, 0x17) else 5.0
        base = f32(now - add)
        bits = struct.unpack('<I', struct.pack('<f', base))[0]
        for d in (0, 1, -1, 2, -2, 3, -3):
            t = struct.unpack('<f', struct.pack('<I', (bits + d) & 0xffffffff))[0]
            if math.isnan(t):
                continue
            exact = add + t
            if f32(exact) == now and exact < now:
                self.count('float edge sum')
                return t
        return None

    def refit_step(self, rng, what):
        o, p = self.o, self.probe
        if rng.random() < 0.15:
            self.refit_globals(rng)
        code = rng.choice((0x15, 0x15, 0x16, 0x16, 0x17, 0x17, 0x18, 0x18, 0x19, 0x19, 0x10))
        fn = rng.choice(('execute', 'status'))
        role = {0x15: (VEHICLE,), 0x16: (VEHICLE,), 0x17: (MECH, VEHICLE), 0x18: (ELEMENTAL,), 0x19: (VEHICLE,),
                0x10: (MECH, VEHICLE, ELEMENTAL)}[code]
        units = [a for a in self.mine if a in self.kinds]
        movers = [a for a in units]
        fit = [a for a in units if self.kinds[a] in role]
        # (status reads the class's fields without a class test where the original does: only the class's own)
        strict = fn == 'status' and code in (0x16, 0x17, 0x18, 0x19)
        m = rng.choice(fit if fit and (strict or rng.random() < 0.85) else units)
        trees = [a for a in self.buildings if self.kinds[a] == TREE]
        vehicles = [a for a in units if self.kinds[a] == VEHICLE]
        if fn == 'status':
            pool = {0x15: units + self.buildings, 0x16: units, 0x17: trees, 0x18: vehicles, 0x19: units,
                    0x10: [a for a in units if self.kinds[a] == ELEMENTAL] * 2 + units + self.buildings}[code]
        else:
            pool = {0x15: units + self.buildings, 0x16: [a for a in units if self.kinds[a] == MECH] * 2 + units + self.buildings,
                    0x17: self.buildings + trees * 3, 0x18: vehicles * 2 + units + self.buildings,
                    0x19: units, 0x10: [a for a in units if self.kinds[a] == ELEMENTAL] * 2 + units + self.buildings}[code]
        pool = [a for a in pool if o.r32(a + 0x3c)]  # (the bridge test reads where the target stands: its record)
        targets = rng.sample(pool, min(len(pool), 4)) if pool else []
        involved = [m] + [t for t in targets if t != m]
        for a in dict.fromkeys(involved):
            self.unit_state(rng, a)
        # (every unit has a pilot, as in play: the group's members' and a target's are asked by the orders)
        for a in self.mine:
            if not o.r32(a + 0x124):
                x = rng.choice(self.pilots)
                self.mover_set(a, ptrs=[(0x124, x, self.o2p[x])])
        pilot = o.r32(m + 0x124)
        self.pilot_write_pointer(pilot, PILOT_VEHICLE, m, self.ports[m])
        for a in self.pilots:
            if not o.r32(a + PILOT_VEHICLE):
                self.pilot_write_pointer(a, PILOT_VEHICLE, m, self.ports[m])
        # sides: the pilot's, and the targets' (mostly another's, as a capture is)
        side = rng.choice((0, 1, 0xff, 2))
        self.pilot_write(pilot, PILOT_ALIGNMENT, bytes([side]))
        # a refit's partners, as the order's earlier calls leave them (status asks them to point at each other)
        w = f'{what}: unit {m:#x} ({self.kinds[m]}), {fn} code {code:#x}'
        # (carry_call only aims at what stands inside the map)
        self.carry_codes = (code,)
        self.carry_pool = [t for t in targets if t != m and self.inside(*self.mover_cell(t), 2)]
        self.carry_fn = fn
        self.carry_nonnull = code != 0x10 and not (code == 0x15 and fn == 'execute')
        if self.carry_nonnull and not self.carry_pool:
            return  # (the original reads through a null target: a port-only bounds test)
        beside = [t for t in self.carry_pool if self.kinds[t] != ELEMENTAL]  # (an elemental has no sensor: the original's call fails)
        if code == 0x15 and fn == 'status' and beside and rng.random() < 0.8:
            # (a capture takes the unit within 30 meters of its target: stand it beside one)
            t = rng.choice(beside)
            self.carry_pool = [t]
            x, y, z = struct.unpack('<3f', o.read(t + 0x18, 12))
            near = struct.pack('<3f', f32(x + rng.uniform(-8, 8)), f32(y + rng.uniform(-8, 8)), f32(z))
            if self.net_rng.random() < 0.15:
                near = struct.pack('<3f', f32(x), f32(y), float('nan'))
                self.count('capture at NaN')
            self.mover_set(m, fields=[(0x18, near)])
            self.count('capture beside its target')
        if code == 0x18 and fn == 'status' and self.carry_pool and rng.random() < 0.8:
            # (loading's first state asks whether the unit is within 200 meters of the carrier: stand it around that)
            t = rng.choice(self.carry_pool)
            self.carry_pool = [t]
            x, y, z = struct.unpack('<3f', o.read(t + 0x18, 12))
            away = rng.choice((rng.uniform(0, 90), rng.uniform(90, 110), rng.uniform(190, 210), rng.uniform(210, 300)))
            if self.net_rng.random() < 0.15:
                self.count('load at NaN')
                self.mover_set(m, fields=[(0x18, struct.pack('<3f', f32(x + away), f32(y), float('nan')))])
            else:
                self.mover_set(m, fields=[(0x18, struct.pack('<3f', f32(x + away), f32(y), f32(z)))])
            self.count('load at a distance')
        if code in (0x16, 0x17) and fn == 'status' and self.carry_pool:
            # (status asserts when both name a partner and not each other: a state play never reaches)
            t = rng.choice(self.carry_pool)
            self.carry_pool = [t]
            mode = rng.choice(('both', 'both', 'both', 'both', 'none', 'half'))
            bay = code == 0x17
            self.mover_set(m, ptrs=[(0x7cc, t, self.ports[t]) if mode != 'none' else (0x7cc, 0, 0)])
            if bay:
                self.tail_set(t, ptrs=[(0x134, m, self.ports[m]) if mode == 'both' else (0x134, 0, 0)])
            else:
                self.mover_set(t, ptrs=[(0x7cc, m, self.ports[m]) if mode == 'both' else (0x7cc, 0, 0)])
            self.count(f'link {mode}')
        for t in self.carry_pool:
            if self.kinds[t] in (BUILDING, TREE):
                # (a building under attack has attackers counted: ending an attack takes one off, and asserts when none)
                self.go_set(t, fields=[(0x80, struct.pack('<i', 2))])
        self.count(f'{self.carry_fn} {code:#x}')
        if os.environ.get('REFIT_TRACE'):
            print(w, [(hex(t), self.kinds[t]) for t in self.carry_pool], flush=True)
        # (DoRefit calls Mover::calcOptimalRange itself: the real one runs here, not the pilots' test's logging stand-in;
        # code 0x10's TacticalOrder::optimalRange is the hook, which the stand-in answers)
        real = o.stubs.pop(CALC_OPTIMAL_RANGE) if code != 0x10 else None
        # (the real AddSalvage runs too: the list starts empty, one entry, a listed object, or full)
        salv = o.stubs.pop(ADD_SALVAGE)
        placed = [t for t in list(self.mine) + list(self.buildings) if self.kinds.get(t) in (MECH, VEHICLE, TREE, BUILDING)]
        pick = rng.randrange(4)
        count = (0, 1, 3, 99, 100)[rng.randrange(5)] if pick else 0
        if os.environ.get('NOSALV'):
            count = 0
        if os.environ.get('FORCESALV'):
            count = int(os.environ['FORCESALV'])
        if os.environ.get('SMALLSALV'):
            count = min(count, 3)
        self.salvage_set(count, [rng.choice(placed) if placed else 0 for _ in range(count)])
        net = code in (0x16, 0x17) and self.net_rng.random() < 0.5
        if net:
            # A server's game (the units' roster indexes, five bits as a game has them): the refit's two hit chunks
            # (giver, then receiver) are queued by the original's own addWeaponHitChunk and by the port's.
            roster = {a: o.read(a + 0x1dc, 4) for a in self.mine}
            for a in self.mine:
                self.mover_set(a, fields=[(0x1dc, struct.pack('<i', self.net_rng.randrange(32)))])
            self.mplayer = self.net_block  # (a world's own block is smaller than the queue's room)
            self.set_network(1, 1, [self.net_rng.choice(self.mine + [0, 0]) for _ in range(24 + 8 * 12)])
            o.write(self.mplayer + 0x300, bytes(0x43c + 4 * 0x400 - 0x300))
            o.u32(self.mplayer + 0x2c, 32)  # (the roster's size)
            p.probe_rf_network(1)
            # (a refit's hit chunk may not fit its word, or the queue's check fails: both sides report it with Fatal and
            # go on, as the chunk test's stand-ins do; the game does not end here)
            ended = o.stubs[FATAL]
            o.stubs[FATAL] = (lambda o: self.orig_fatals.append(o.arg(0)), 0)
        try:
            self.carry_call(rng, m, pilot, w)
            if net:
                self.compare_queue(w)
            self.compare_everything(w)
            self.compare_salvage(w)
            self.compare_activated(w)
        except Fail as e:
            dump = []
            for base in ORDERS:
                t = o.r32(pilot + base + 0x11c)
                dump.append((hex(o.r32(pilot + base + 0x18)), hex(o.read(pilot + base + 0x128, 1)[0]), hex(t),
                             self.kinds.get(t), hex(o.r32(t + 0x7cc)) if t in self.kinds and self.kinds[t] < 3 else None,
                             hex(o.r32(t + 0x134)) if self.kinds.get(t) == TREE else None))
            tails = {hex(t): [hex(x) for x in self.tail_image(t)[1][:5]] for t in self.carry_pool if self.kinds[t] == TREE}
            raise Fail(f'{e} [last {[hex(x) for x in self.carry_last]}; pool {[(hex(x), self.kinds.get(x)) for x in self.carry_pool]}; '
                       f'm partner {o.r32(m + 0x7cc):#x}; orders {dump}; port tails {tails}]')
        except UcError as e:
            eip = o.uc.reg_read(UC_X86_REG_EIP)
            dump = [(hex(base), hex(o.r32(pilot + base + 0x18)), hex(o.read(pilot + base + 0x128, 1)[0]), hex(o.r32(pilot + base + 0x11c)))
                    for base in ORDERS]
            raise Fail(f'{w}: the original stopped at {eip:#x} ({e}); last {[hex(x) for x in self.carry_last]}; targets '
                       f'{[(hex(t), self.kinds[t]) for t in self.carry_pool]}; orders {dump}; unit vehicle {o.r32(pilot + 0x64):#x}')
        finally:
            if net:
                o.stubs[FATAL] = ended
                for a, v in roster.items():
                    self.mover_set(a, fields=[(0x1dc, v)])
                self.asserts.clear()  # (the chunks' own checks of a word: test_multiplayer_hits compares those)
                self.set_network(self.mp)
                self.mplayer = 0
                p.probe_rf_network(0)
            o.stubs[ADD_SALVAGE] = salv
            if real is not None:
                o.stubs[CALC_OPTIMAL_RANGE] = real

    ORDER_CALLS = {'orderRefit': (0x006aa4a0, 73), 'orderGetFixed': (0x006aa630, 74),
                   'orderLoadIntoCarrier': (0x006aa800, 75), 'orderDeployElementals': (0x006aa9a0, 76),
                   'orderCapture': (0x006aab20, 77)}

    def capture_lists(self, rng, units):
        o, p = self.o, self.probe
        self.weapon_bytes = {}
        chosen = rng.sample(units, rng.randrange(0, min(len(units), 4) + 1))
        halves = (chosen[:len(chosen) // 2], chosen[len(chosen) // 2:])
        for lst, members in zip((CLAN_LIST, IS_LIST), halves):
            for k, a in enumerate(members):
                nxt = members[k + 1] if k + 1 < len(members) else 0
                self.mover_set(a, ptrs=[(0x10, nxt, self.ports[nxt] if nxt else 0)])
                self.weapon_bytes[a] = o.read(a + 0x119, 1)
                self.mover_set(a, fields=[(0x119, bytes([rng.choice((0, 1, 1, 3))]))])
            o.u32(o.r32(lst) + 0xc, members[0] if members else 0)
        p.probe_go_mech_lists(*[self.ports[m[0]] if m else None for m in halves])
        rng_range = f32(rng.choice((0.0, 50.0, 400.0, rng.uniform(0, 600))))
        o.write(CAPTURE_RANGE, struct.pack('<f', rng_range))
        p.probe_go_range(rng_range)
        self.count('capture lists')
        return chosen

    def release_capture_lists(self, chosen):
        o, p = self.o, self.probe
        for lst in (CLAN_LIST, IS_LIST):
            o.u32(o.r32(lst) + 0xc, 0)
        p.probe_go_mech_lists(None, None)
        for a in chosen:
            self.mover_set(a, fields=[(0x119, self.weapon_bytes.pop(a))], ptrs=[(0x10, 0, 0)])

    def orders_step(self, rng, what):
        o = self.o
        name = rng.choice(sorted(self.ORDER_CALLS))
        addr, fn = self.ORDER_CALLS[name]
        units = [a for a in self.mine if a in self.kinds]
        role = {'orderRefit': VEHICLE, 'orderGetFixed': MECH, 'orderLoadIntoCarrier': ELEMENTAL,
                'orderDeployElementals': VEHICLE, 'orderCapture': VEHICLE}[name]
        fit = [a for a in units if self.kinds[a] == role]
        if name == 'orderGetFixed':
            fit += [a for a in units if self.kinds[a] == VEHICLE]
        m = rng.choice(fit if fit and rng.random() < 0.8 else units)
        pool = [a for a in units + self.buildings if a != m and o.r32(a + 0x3c)]
        target = rng.choice(pool + [0]) if name != 'orderDeployElementals' else 0
        for a in dict.fromkeys([m] + ([target] if target else [])):
            self.unit_state(rng, a)
        for a in self.mine:
            if not o.r32(a + 0x124):
                x = rng.choice(self.pilots)
                self.mover_set(a, ptrs=[(0x124, x, self.o2p[x])])
        pilot = o.r32(m + 0x124)
        self.pilot_write_pointer(pilot, PILOT_VEHICLE, m, self.ports[m])
        for a in self.pilots:
            if not o.r32(a + PILOT_VEHICLE):
                self.pilot_write_pointer(a, PILOT_VEHICLE, m, self.ports[m])
        self.pilot_write(pilot, PILOT_ALIGNMENT, bytes([rng.choice((0, 1, 0xff, 2))]))
        listed = self.capture_lists(rng, units) if name == "orderCapture" and rng.random() < 0.6 else []
        origin = rng.choice((0, 1, 1, 2, 3))
        flags = rng.choice((0, 1, 2, 3, rng.getrandbits(32)))
        w = f'{what}: {name} by {m:#x} ({self.kinds[m]}) on {target:#x} ({self.kinds.get(target)}), origin {origin}'
        if name == 'orderDeployElementals':
            a = self.call(addr, ecx=pilot, args=(origin, flags))
            words = (origin, flags)
        else:
            a = self.call(addr, ecx=pilot, args=(origin, target, flags))
            words = (origin, self.ports[target] if target else 0, flags)
        out = self.mw(pilot, fn, words)
        self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
        self.release_capture_lists(listed)
        self.carry_unset_order_bytes(pilot)
        self.compare_everything(w)
        self.count(f'{name} answers {s32(a & 0xffffffff)}')
        self.count(f'{name} origin {origin == 1}')

    def step(self, rng, what):
        if self.net_rng.random() < 0.4:
            self.orders_step(rng, what)
            for a in self.pilots_made:
                self.carry_unset_order_bytes(a)
            return
        self.refit_step(rng, what)
        for a in self.pilots_made:
            self.carry_unset_order_bytes(a)


def main():
    worlds = int(sys.argv[1]) if len(sys.argv) > 1 else 40
    rng = random.Random(10801)
    t = Refit()
    name = 'Achilles'
    try:
        if t.load(name) != 0:
            raise Fail(f'{name}: the map did not load')
        t.dump_stubs()  # (after the map is loaded: its own files are real)
        gm = t.o.r32(GAME_MAP)
        t.gm, t.height, t.width = gm, s32(t.o.r32(gm + 4)), s32(t.o.r32(gm + 8))
        t.anywhere, _ = t.points(rng, 40)
        t.map_name = name
        t.make_move_map(rng)
        for _ in range(worlds):
            t.world(rng, 60)
        t.drop_move_map()
        for a in (FILE_NEW, FILE_CTOR, FILE_WRITE_STRING, FILE_DTOR, FILE_DELETE):
            t.o.stubs.pop(a, None)  # (the map's own files let go for real)
        t.o.u32(TMAP_GLOBAL, 0)  # (the map's unload lets go of the tactical map: it is a stand-in here)
        t.unload(name)
        t.probe.probe_mo_unhook()
        t.probe.probe_tm_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e}')
    fns = ', '.join(f'{k}: {v}' for k, v in sorted(t.counts.items()))
    cover = ', '.join(f'{k} {v}' for k, v in sorted(t.covered.items()))
    missed = [n for n in COVER.values() if n not in t.covered and n not in DIRECT]
    answers = '; '.join(f'{fn} {c:#x}: {sorted(a)}' for (fn, c), a in sorted(t.carry_answers.items()) if c >= 0x10)
    finish(not missed and True, f'{"ok" if not missed else "NOT REACHED " + str(missed)}: {worlds} worlds ({fns}); '
                                f'reached {cover}; answers {answers}: as the original')


if __name__ == '__main__':
    main()
