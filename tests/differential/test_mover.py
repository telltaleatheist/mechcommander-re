"""Mover's core (docs/movers.md), against the original x86: Mover laid out as the original's (0x8a0 bytes), made in
objectCache on both sides, init, given its parts, called through its vtable, destroyed and let go.

    .venv/bin/python tests/differential/test_mover.py [worlds]

On a mission's map (Achilles, loaded on both sides as test_terrain.py loads it), each world: three teams (the real
Team, as test_teams.py's), a commander whose groups the movers join, real pilots (MechWarrior, made in systemHeap and
init'd on both sides, their sensor skill and current order at random; their parts 2 and 3 stood in for, warrior.py), a
network game or not. Its movers: blocks of 0x8a0 bytes in objectCache (the port's
Mover beside its block), the port's constructed image written into the original's, then init on both sides; then
their parts at random: the body's locations and their data, armor, the inventory and its items' data, the ammo
totals, the interface name (systemHeap), the appearance, Control and Dynamics (objectCache), a type, a sensor from the
real sensor manager, a contact from the real contact manager, a pilot; their fields at random (the frame, the
velocity, the slope, the ECM and jammer slots, the local id, the map-edge check...). Then random calls: the setters
(team, group, pilot, alignment, part ids, position, velocity, awake, selected, commander id), disable's branches
(the home team's or not, single player or a network game, a mech or not, causes 2 and 3 or others, the salvage roll
and CantBlowSalvage), shutDown and startUp, the facing and geometry, the lines of fire, sensor and sight on the real
scenario map and teams, the getters; getMoverFromPartId and getPoint. After each, compared: the answer, every mover's
fields (pointers by what they name, floats within a tolerance), the roster, the counts (numMovers, the sort list,
friendlyDestroyed, enemyDestroyed), the random seed, what each side asked of the pilots' parts 2 and 3, the tactical
map, the types and the appearances, in order; the teams, sensors and contacts as test_teams.py compares them; every
pilot's fields, numWarriors and LastMoveCalcErr;
objectCache, systemHeap and the type heap byte for byte (the blocks the port keeps its objects beside left out).
Last each mover destroyed, in a random order, its block let go, and everything compared again; then each pilot
destroyed and let go.

Not here (the original reads or writes past its memory; tests/test_mover_bounds.cpp): part ids below 0x200 (another
table's memory), a destroy with no team or sensor manager, isWithdrawing without a pilot, getVitalInfo without an
interface name, the ammo getters past the table, disable with no home team.
"""
import ctypes
from unicorn.x86_const import UC_X86_REG_EIP
import os
import random
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import s32, scratch  # noqa: E402
from original import exe_path, finish  # noqa: E402
from heaps import FREE as HEAP_FREE, MALLOC as HEAP_MALLOC, SIGNATURES as HEAP_SIGNATURES  # noqa: E402
from terrain import HEAP_CTOR, HEAP_INIT, Fail, bits, f32  # noqa: E402
from test_gameobj import CLAN_LIST, IS_LIST, MAP_LOF, MAP_LOS, OBJECT_MAP, SPEC, WUPM, close  # noqa: E402
from test_teams import (ALLIED_TEAM, GET_CHALLENGER, GROUP_ADD, GROUP_ADD_GUI, GROUP_DISBAND, GROUP_REMOVE, GROUP_SET_POINT, GET_LAST_TARGET, CMD_DELETE, SS_SET_TEAM, CMD_DESTROY, COMMANDER_SIZE, GET_MOVER, GROUP_SIZE, MAX_SENSORS,  # noqa: E402
                        RAND_SEED, REMOVE_ECM, REMOVE_JAMMER, TEAM_TABLE, Teams)
from test_cloadstring import LOADSTRINGA, table  # noqa: E402
from sides import compare_commander, new_commander, new_team  # noqa: E402
from warrior import ADD_RADIO_CHUNK, SORT_LIST as PILOT_SORT_LIST, Pilots  # noqa: E402

I32, U32, U64, F, P, S = ctypes.c_int32, ctypes.c_uint32, ctypes.c_uint64, ctypes.c_float, ctypes.c_void_p, \
    ctypes.c_char_p
PU64, PI32, PF = ctypes.POINTER(U64), ctypes.POINTER(I32), ctypes.POINTER(F)
SIGNATURES = {
    'probe_mo_new_cached': ([], P), 'probe_mo_drop_cached': ([P], None),
    'probe_mo_layout': ([PI32, PI32, PI32], I32), 'probe_mo_set': ([P, S, PU64], None),
    'probe_mo_get': ([P, ctypes.c_char_p, PU64], None), 'probe_mo_call': ([P, I32, PU64, PU64], I32),
    'probe_mo_get_point': ([P], P), 'probe_mo_set_last_valid': ([P, F, F, F], None),
    'probe_mo_from_part_id': ([I32], P), 'probe_mo_roster': ([I32], P), 'probe_mo_roster_clear': ([], None),
    'probe_mo_buffer': ([I32], P), 'probe_mo_buffer_free': ([P], None), 'probe_mo_group_set': ([P, I32, P], None),
    'probe_mo_heap_at': ([P, U32], P), 'probe_mo_heap_address': ([P, P], U32),
    'probe_mo_body_new': ([I32], P), 'probe_mo_inventory_new': ([I32], P), 'probe_mo_block': ([P], U32),
    'probe_mo_body_data': ([P, I32, P], None), 'probe_mo_inventory_item': ([P, I32, I32, P], None),
    'probe_mo_control_new': ([], P), 'probe_mo_dynamics_new': ([], P), 'probe_mo_appearance_new': ([], P),
    'probe_mo_type_new': ([I32, I32, F, I32], P), 'probe_mo_heaps': ([P, P], None),
    'probe_mo_world': ([I32, I32, F, I32, U32, PF, F], None), 'probe_mo_seed': ([], U32),
    'probe_mo_counts': ([PI32], None), 'probe_mo_set_counts': ([I32, I32, I32], None),
    'probe_mo_strings': ([S], I32), 'probe_mo_hooks': ([], None), 'probe_mo_unhook': ([], None),
    'probe_mo_chunks': ([P, I32, I32, P, I32], I32), 'probe_mo_summary': ([P, I32, P, I32, P, I32, P], I32),
    'probe_mo_set_challenger': ([P, P], None), 'probe_mo_get_challenger': ([P], P),
    'probe_mo_event': ([P, I32, I32, I32], I32), 'probe_mo_real_radio': ([], None), 'probe_mo_objpos_new': ([I32, I32], P),
    'probe_mo_objpos_free': ([P], None), 'probe_mo_item_amount': ([P, I32, I32], None), 'probe_mo_set_visible': ([I32, I32, I32], None),
    'probe_mo_group_op': ([P, I32, P, I32, I32, PF, PI32, PI32], P), 'probe_mo_visual_radius': ([F], None),
}

VT_MOVER, MOVER_SIZE = 0x0077d7ac, 0x8a0
TYPE_CACHE, TYPE_HEAP_SIZE = 0x007e3734, 0x10000
NUM_MOVERS, SORT_LIST, FRIENDLY, ENEMY, ROSTER = 0x007e36f4, 0x007e36f8, 0x00809464, 0x00809468, 0x007df6c0
FIRE_ARC, SALVAGE_CHANCE, CANT_BLOW, CONTACT_FREQUENCY = 0x007dfea4, 0x00790e3c, 0x007ab0f4, 0x007932c8
SET_LAST_VALID, GET_POINT = 0x0066dee0, 0x00687580
# MC1-189: the chunk lists' functions (clear, add, grab: weapon fire, critical hit, radio), the summaries and getters.
CHUNK_FUNCS = {0: 0x6875a0, 1: 0x687630, 2: 0x687710, 3: 0x687a30, 4: 0x687ab0, 5: 0x687b30, 6: 0x687b90,
               7: 0x687bb0, 8: 0x687c00, 9: 0x687c50}
SUMMARY_FUNCS = {0: 0x68b420, 1: 0x68b4f0, 2: 0x68b660, 3: 0x68c2b0, 4: 0x68c540, 5: 0x687df0, 6: 0x687ea0,
                 7: 0x687fa0, 8: 0x688040, 9: 0x68c150}
SET_CHALLENGER, GET_CHALLENGER_FN, HANDLE_EVENT = 0x688050, 0x688060, 0x686b10
HOME_TEAM, MAX_VISUAL_RADIUS = 0x007e4944, 0x008093fc
# MoverGroup's functions by the probe's op, and InterfaceObject's the groups call (stood in for, logged as 71 and 72).
GROUP_FUNCS = {0: 0x667720, 1: 0x667770, 2: 0x6677f0, 3: 0x667820, 4: 0x667870, 5: 0x6678c0, 6: 0x667960,
               7: 0x667980, 8: 0x6d3ff0, 9: 0x667a10, 10: 0x6686f0, 11: 0x668770, 12: 0x6688f0, 13: 0x668960,
               14: 0x6689d0, 15: 0x668a70, 16: 0x668af0, 17: 0x668ba0, 18: 0x668bc0}
INTERFACE_SET_POINT, INTERFACE_ADD_MECH = 0x006d3180, 0x006d0450
# The tactical map's functions the movers call (stood in for, logged as the port's hooks log them).
ADD_SALVAGE, REMOVE_SALVAGE = 0x00745b00, 0x00745be0
BASE_POINTERS = 7

# Mover's own slots past BigGameObject's (as SPEC: arguments, answer; 'o' a field's offset in the mover, 's' a text).
MOVER_SPEC = {
    0x1d0: ('iii', None), 0x1d4: ('', 'i'), 0x1d8: ('', 'f'), 0x1dc: ('', 'f'), 0x1e0: ('v', 'i'),
    0x1e4: ('prr', None), 0x1f0: ('', None), 0x1f4: ('', 'i'), 0x1fc: ('', 'i'), 0x200: ('i', None),
    0x204: ('', 'i'), 0x208: ('rr', None), 0x228: ('', 'i'), 0x230: ('', None), 0x234: ('', None),
    0x23c: ('p', 'i'), 0x240: ('p', None), 0x250: ('', 'o'), 0x254: ('', 'i'), 0x258: ('ii', 'i'),
    0x25c: ('', 'o'), 0x260: ('', 'i'), 0x264: ('i', 'i'), 0x268: ('i', 'i'), 0x270: ('', 'i'), 0x274: ('', 'f'),
    0x2e4: ('', 'i'), 0x2e8: ('i', 'i'), 0x2ec: ('i', 'i'), 0x2f0: ('i', 'i'), 0x304: ('pii', 'f'),
    0x308: ('ii', 'i'), 0x30c: ('i', None), 0x310: ('', None), 0x314: ('', None), 0x318: ('i', None),
    0x31c: ('i', None), 0x320: ('if', 'i'), 0x328: ('pfiiip', 'i'), 0x32c: ('ippifiiii', 'i'), 0x330: ('vv', 'f'),
    0x334: ('', 'i'), 0x338: ('', 'i'), 0x33c: ('', 'i'), 0x340: ('rr', 'f'), 0x344: ('p', 'i'), 0x348: ('', 'f'),
    0x34c: ('', 'f'), 0x350: ('', 'f'), 0x354: ('', 'f'), 0x358: ('firr', 'i'), 0x35c: ('', 'f'), 0x360: ('', 'i'),
    0x364: ('', 'f'), 0x368: ('', 's'),
}
# The stand-ins' slots any mover may be asked (no arguments, nothing of the world reached).
PLAIN = (0x1d4, 0x1d8, 0x1dc, 0x1f0, 0x1f4, 0x1fc, 0x204, 0x228, 0x230, 0x234, 0x250, 0x254, 0x25c, 0x260,
         0x270, 0x274, 0x2e4, 0x334, 0x338, 0x33c, 0x348, 0x34c, 0x350, 0x354, 0x35c, 0x360, 0x364)
# Pointer fields: how the port's pointer is named in the original's terms.
PAIRED = (0x124, 0x188, 0x1bc, 0x1c4, 0x7cc, 0x894)  # pilot, group, appearance, refit partner, calcAttackChance's target
BLOCKS = (0xf8, 0x114, 0x1c8, 0x1cc)  # body, inventory, control, dynamics (objects beside objectCache blocks)
CACHED = (0x10c, 0x11c)  # armor, ammoTypeTotals (objectCache's own memory)


class Movers(Teams, Pilots):
    mover_count = (1, 9)  # a world's movers: from, up to (a test built on this one asks for more)

    def __init__(self):
        super().__init__()
        for name, (args, res) in {**HEAP_SIGNATURES, **SIGNATURES}.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o, p = self.o, self.probe
        # The real getMoverFromPartId, scenario map lines (the port's are real) on the original's side.
        for addr in (GET_MOVER, MAP_LOS, MAP_LOF):
            o.stubs.pop(addr, None)
        p.probe_mo_roster_clear()
        # The mech lists (empty: lineOfSensor places their units on the map; the game always has them).
        for lst in (CLAN_LIST, IS_LIST):
            node = o.alloc(0x20)
            o.write(node, bytes(0x20))
            o.u32(lst, node)
        p.probe_go_mech_lists(None, None)
        # An empty object map (lineOfSensor counts the objects on each tile it crosses; the port has none: none).
        rows = o.alloc(4 * 0x4000)
        o.write(rows, bytes(4 * 0x4000))
        omap = o.alloc(0x20)
        o.write(omap, bytes(0x20))
        o.u32(omap + 0xc, rows)
        o.u32(OBJECT_MAP, omap)
        self.spec = {**SPEC, **MOVER_SPEC}
        self.slot_call = p.probe_mo_call
        n = 128
        offs, sizes, kinds = (I32 * n)(), (I32 * n)(), (I32 * n)()
        count = p.probe_mo_layout(offs, sizes, kinds)
        self.layout = [(offs[i], sizes[i], kinds[i]) for i in range(count)]
        self.field_size = {off: size for off, size, _ in self.layout}
        self.ptr_index = {0x14: 0, 0x3c: 1, 0x40: 2, 0x44: 3, 0x4c: 4, 0x6c: 5, 0x10: 6}
        k = BASE_POINTERS
        for off, _, kind in self.layout:
            if kind == 2:
                self.ptr_index[off] = k
                k += 1
        self.num_ptrs = k
        # objectTypeCache (the network player's name), after the other heaps.
        self.type_orig = o.alloc(0x40)
        self.call(HEAP_CTOR, ecx=self.type_orig)
        address = self.next_reserve
        a = self.call(HEAP_INIT, ecx=self.type_orig, args=(TYPE_HEAP_SIZE, 0))
        self.type_port = p.probe_heap_new()
        self.check('objectTypeCache init', a, p.probe_heap_init(self.type_port, address, TYPE_HEAP_SIZE, None))
        o.u32(TYPE_CACHE, self.type_orig)
        p.probe_mo_heaps(self.cache_port, self.type_port)
        p.probe_heap_next_address(self.next_reserve)
        self.after_setup = (self.next_reserve,)
        self.system_heaps = self.system_heap_fields()
        self.sort_nodes = set()
        # The exe's strings (the network player's name, string 0xb9).
        here = os.getcwd()
        folder = scratch('test_mover')
        strings = table(folder)
        os.chdir(here)
        shutil.rmtree(folder, ignore_errors=True)

        def load_string(o):
            sid, buf, size = o.arg(1), o.arg(2), o.arg(3)
            s = strings.get(sid & 0xffff, b'') if sid < 0x10000 else b''
            n = min(len(s), max(size - 1, 0))
            if size:
                o.write(buf, s[:n] + b'\0')
            return n
        o.stub_import(LOADSTRINGA, load_string, 16)
        if not p.probe_mo_strings(str(exe_path()).encode()):
            raise SystemExit('test_mover.py: the port could not read the exe\'s strings')
        p.probe_mo_hooks()
        # The pilots (real on both sides; their parts 2 and 3 logged) and the tactical map's salvage, logged.
        self.pilots_setup()
        # (the pilots' targets their own: Teams stands in for getLastTarget, the movers call the port's)
        del o.stubs[GET_LAST_TARGET]
        del o.stubs[GET_CHALLENGER]  # (the movers' own challenger, MC1-189)
        o.stubs.pop(ADD_RADIO_CHUNK, None)  # (and the units' own radio chunks)
        for at in (GROUP_ADD, GROUP_REMOVE, GROUP_DISBAND, GROUP_SET_POINT, GROUP_ADD_GUI):
            o.stubs.pop(at, None)  # (and the groups' own functions: their movers are real)
        p.probe_mo_real_radio()
        p.probe_tm_real_last_target()
        o.stub_function(ADD_SALVAGE, lambda o: self.log.append((37, o.arg(0))) or 1, 4)
        o.stub_function(INTERFACE_SET_POINT, lambda o: self.log.append((71, o.arg(0), o.arg(1))), 8)
        o.stub_function(INTERFACE_ADD_MECH, lambda o: self.log.append((72, o.arg(0), o.arg(1), o.arg(2), o.arg(3))) or 0, 16)
        o.stub_function(REMOVE_SALVAGE, lambda o: self.log.append((38, o.arg(0), o.arg(1))) or 1, 8)
        # A type's vtable (+0x14 handleDestruction) and an appearance's (+8 the deleting destructor).
        self.type_vt = o.alloc(0x40)
        at = o.code(b'\xc3')
        o.stub_function(at, lambda o: self.log.append((36, o.ecx, o.arg(0), o.arg(1))) or 1, 8)
        o.u32(self.type_vt + 0x14, at)
        self.app_vt = o.alloc(0x40)
        at = o.code(b'\xc3')
        o.stub_function(at, lambda o: self.log.append((39, o.ecx)) or o.ecx, 4)
        o.u32(self.app_vt + 8, at)
        self.sensor_orig = {c: a for a, c in self.sensors.items()}
        self.mine, self.ports, self.blocks, self.groups = [], {}, {}, []
        self.ratings_rng = random.Random(194)
        self.calls = self.destroyed = self.compared_heaps = 0
        self.ids = set()

    # Log entries: the port's pointers in the original's terms.
    def set_world(self):
        super().set_world()
        # A network game's MPlayer a block of the test's (Teams' stands at an unmapped address), the pilots' hooks
        # answering the same: the pilots' radio, alarms and orders read it.
        self.set_network(self.mp)

    def port_entry(self, a, c, what):
        k, c = c[0], list(c)
        m = 0xffffffff
        e = self.pilot_entry(c)
        if e is not None:
            return e
        if k in (37, 39, 40):
            return (k, self.name(c[1])) + tuple(x & m for x in c[2:])
        if k == 36:
            return (36, self.name(c[1]), self.name(c[2]), self.name(c[3]))
        if k == 38:
            return (38, self.name(c[1]), c[2] & m)
        return c

    # The mover's image.
    def port_words(self, addr):
        img = ctypes.create_string_buffer(MOVER_SIZE)
        words = (U64 * 64)()
        self.probe.probe_mo_get(self.ports[addr], img, words)
        return bytearray(img.raw), words

    def mover_set(self, addr, fields=(), ptrs=()):
        """Fields on both sides: `fields` (offset, bytes) in the original's layout, `ptrs` (offset, original,
        port)."""
        o = self.o
        raw, words = self.port_words(addr)
        for off, b in fields:
            raw[off:off + len(b)] = b
            o.write(addr + off, b)
        for off, a, c in ptrs:
            words[self.ptr_index[off]] = c or 0
            o.u32(addr + off, a)
        self.probe.probe_mo_set(self.ports[addr], bytes(raw), words)

    def name_pointer(self, addr, off, v):
        p = self.probe
        if v == 0:
            return 0
        if off in (0x12c, 0x130):  # the jammer's and ECM's trackers (systemHeap; their old addresses come again)
            return p.probe_tm_system_block(v)
        if off in PAIRED:
            return self.p2o.get(v, ('?', hex(v)))
        if off == 0x128:
            return self.sensor_orig.get(v, ('?', hex(v)))
        if off == 0xc4:
            return p.probe_mo_heap_address(self.sys_port, v)
        if off in BLOCKS:
            return p.probe_mo_block(v)
        if off in CACHED:
            return p.probe_mo_heap_address(self.cache_port, v)
        if off == 0x1d4:
            return p.probe_mo_heap_address(self.type_port, v)
        raise Fail(f'+{off:#x}: no name for the port\'s pointer')

    def compare_mover(self, addr, what):
        o = self.o
        self.compare_image(addr, what)
        raw, words = self.port_words(addr)
        orig = o.read(addr, MOVER_SIZE)
        for off, size, kind in self.layout:
            if kind == 2:
                a, c = o.r32(addr + off), self.name_pointer(addr, off, words[self.ptr_index[off]])
                if a != c:
                    raise Fail(f'{what}: +{off:#x} original {a:#x}, port names {c}')
            elif kind == 1:
                for j in range(off, off + size, 4):
                    fa, fc = struct.unpack_from('<f', orig, j)[0], struct.unpack_from('<f', raw, j)[0]
                    if not close(fa, fc, 1e-5):
                        raise Fail(f'{what}: +{j:#x} original {fa!r}, port {fc!r}')
            elif orig[off:off + size] != raw[off:off + size]:
                k = next(j for j in range(size) if orig[off + j] != raw[off + j])
                raise Fail(f'{what}: +{off + k:#x} (the field at +{off:#x}) original {orig[off:off + size].hex()}, '
                           f'port {raw[off:off + size].hex()}')

    def compare_counts(self, what):
        o, p = self.o, self.probe
        out = (I32 * 6)()
        p.probe_mo_counts(out)
        sl = o.r32(SORT_LIST)
        a = [s32(o.r32(NUM_MOVERS)), int(sl != 0), o.r32(sl) if sl else 0, s32(o.r32(sl + 4)) if sl else 0,
             s32(o.r32(FRIENDLY)), s32(o.r32(ENEMY))]
        self.check(f'{what}: numMovers, the sort list, its block and size, friendly and enemy destroyed', a,
                   [out[0], out[1], out[2] & 0xffffffff, out[3], out[4], out[5]])
        self.check(f'{what}: the random seed', o.r32(RAND_SEED), p.probe_mo_seed())
        for i in sorted(self.ids):
            self.check(f'{what}: the roster\'s {i:#x}', o.r32(ROSTER + 4 * i),
                       self.name(p.probe_mo_roster(i - 0x200) or 0))

    def compare_pilots(self, what):
        # Both: Teams' (what the teams' pilots last said) and Pilots' (every pilot whole, the globals), which Teams'
        # would otherwise hide.
        Teams.compare_pilots(self, what)
        Pilots.compare_pilots(self, what)

    def compare_everything(self, what):
        for m in self.mine:
            self.compare_mover(m, f'{what}: mover {m:#x}')
        self.compare_counts(what)
        self.compare_log(what)
        self.compare_pilots(what)
        self.compare_all(what)

    def compare_memory(self, what):
        masks = []
        for blocks in self.blocks.values():
            masks += blocks
        # The movers' sort lists' nodes: never written here (nothing sorts yet), what the heap held before. Each
        # world's stays when the last mover goes (SortList::destroy frees it to the wrong heap; docs/heaps.md).
        # The pilots' sort list the same (MechWarrior::sortList, made by the first pilot's init).
        for g in (SORT_LIST, PILOT_SORT_LIST):
            sl = self.o.r32(g)
            if sl and self.o.r32(sl):
                nodes = self.o.r32(sl)
                self.sort_nodes.add((nodes, (self.o.r32(nodes - 8) & ~3) - 8))  # (the whole block: its slack too)
        masks += sorted(self.sort_nodes)
        self.cache_masks = masks
        super().compare_memory(what)
        self.heap_memory(f'{what}: objectTypeCache', self.type_orig, self.type_port,
                         list(self.free_blocks(self.type_orig)))

    # Making.
    def malloc(self, heap, size):
        """A block on both sides (systemHeap, objectCache or objectTypeCache): (address, the port's pointer)."""
        port = {self.sys_orig: self.sys_port, self.cache_orig: self.cache_port, self.type_orig: self.type_port}[heap]
        a = self.call(HEAP_MALLOC, ecx=heap, args=(size,)) & 0xffffffff
        c = self.probe.probe_heap_malloc(port, size)
        self.check(f'malloc({size:#x})', a, c)
        host = self.probe.probe_mo_heap_at(port, c)
        self.write_both(a, host, bytes(size))  # (a block of an object's before: the sides' bytes differ)
        self.zero_slack(heap, a, size)
        return a, host

    def zero_slack(self, heap, a, size):
        """A block's bytes past `size` to its end (the heap hands out a whole block when the rest is too small to
        split) zeroed on both sides: what earlier worlds left there differs."""
        port = {self.sys_orig: self.sys_port, self.cache_orig: self.cache_port, self.type_orig: self.type_port}[heap]
        end = a - 8 + (self.o.r32(a - 8) & ~3)
        if end > a + size:
            self.write_both(a + size, self.probe.probe_mo_heap_at(port, a + size), bytes(end - a - size))

    def write_both(self, a, host, data):
        self.o.write(a, data)
        ctypes.memmove(host, data, len(data))

    def new_mover(self, rng, what):
        o, p = self.o, self.probe
        a = self.call(HEAP_MALLOC, ecx=self.cache_orig, args=(MOVER_SIZE,)) & 0xffffffff
        c = p.probe_mo_new_cached()
        self.check(f'{what}: its block', a, p.probe_mo_block(c))
        self.zero_slack(self.cache_orig, a, MOVER_SIZE)
        o.u32(a, VT_MOVER)
        self.pair(a, c)
        self.big[a] = True
        self.ports[a] = c
        self.blocks[a] = [(a, MOVER_SIZE)]
        self.mine.append(a)
        # The port's constructed fields (pointers none) in the original's.
        raw, words = self.port_words(a)
        o.write(a + 4, bytes(raw[4:]))
        for off, k in self.ptr_index.items():
            o.u32(a + off, self.p2o.get(words[k], 0) if words[k] else 0)
        self.vcall(a, 4, [], f'{what}: init')
        self.compare_everything(f'{what}: init')
        # Attackers to spare: the test sets pilots' targets directly, so a pilot letting one go (setLastTarget)
        # would otherwise count below none (decrementAttackers asserts, as the game never lets it).
        self.mover_set(a, fields=((0x80, struct.pack('<i', 100)),))
        return a

    def random_pilot(self, rng, what):
        """A real pilot, its sensor skill (+0x23) and current order's code (+0x964) at random."""
        a = self.make_pilot(what)
        self.pilot_write(a, 0x23, bytes([rng.randrange(256)]))
        self.pilot_write(a, 0x964, struct.pack('<i', rng.choice((0x13, 0x13, 0, 5, 0x12, 0x14))))
        self.compare_pilot(a, what)
        return a

    def body_count(self, rng):
        return rng.randrange(1, 9)

    def give_parts(self, rng, m, what):
        """Its parts at random, as the subclasses' inits give them."""
        o, p = self.o, self.probe
        fields, ptrs = [], []
        blocks = self.blocks[m]
        # The body's locations, their data.
        if rng.random() < 0.8:
            n = self.body_count(rng)
            a = self.call(HEAP_MALLOC, ecx=self.cache_orig, args=(0x14 * n,)) & 0xffffffff
            c = p.probe_mo_body_new(n)
            self.check(f'{what}: the body\'s block', a, p.probe_mo_block(c))
            o.write(a, bytes(0x14 * n))
            self.zero_slack(self.cache_orig, a, 0x14 * n)
            blocks.append((a, 0x14 * n))
            for i in range(n):
                if rng.random() < 0.7:
                    da, dc = self.malloc(self.cache_orig, rng.choice((0x10, 0x24, 0x40)))
                    o.u32(a + 0x14 * i + 8, da)
                    p.probe_mo_body_data(c, i, dc)
            fields.append((0xfc, bytes([n])))
            ptrs.append((0xf8, a, c))
        if rng.random() < 0.7:
            n = rng.randrange(1, 9)
            a, c = self.malloc(self.cache_orig, 0x10 * n)
            self.write_both(a, c, bytes(rng.randrange(256) for _ in range(0x10 * n)))
            fields.append((0x110, bytes([n])))
            ptrs.append((0x10c, a, c))
        # The inventory: other items, weapons, ammo; some items' data (only the weapons' let go).
        items = 0
        if rng.random() < 0.85:
            items = n = rng.randrange(1, 12)
            a = self.call(HEAP_MALLOC, ecx=self.cache_orig, args=(0x1c * n,)) & 0xffffffff
            c = p.probe_mo_inventory_new(n)
            self.check(f'{what}: the inventory\'s block', a, p.probe_mo_block(c))
            o.write(a, bytes(0x1c * n))
            self.zero_slack(self.cache_orig, a, 0x1c * n)
            blocks.append((a, 0x1c * n))
            other = rng.randrange(0, n + 1)
            weapons = rng.randrange(0, n - other + 1)
            ammos = rng.randrange(0, n - other - weapons + 1)
            for i in range(n):
                master = rng.choice((rng.randrange(64), 0x26, 0x2a))
                data, dc = 0, None
                lucky = (other <= i < other + weapons and rng.random() < 0.8) or rng.random() < 0.1  # (the draws as before)
                if other <= i < other + weapons:
                    # (NumRangeRatings (31) pairs of figures, as calcOptimalRange 0x68bc40 reads them: the same on both
                    # sides, drawn on their own, ties now and then)
                    data, dc = self.malloc(self.cache_orig, 0xf8)
                    nums = [f32(self.ratings_rng.choice((0.0, 1.0, 2.0, 3.0, self.ratings_rng.uniform(1, 30)))) for _ in range(62)]
                    self.write_both(data, dc, struct.pack('<62f', *nums))
                elif lucky:
                    data, dc = self.malloc(self.cache_orig, 0x20)
                o.write(a + 0x1c * i, bytes([master]))
                o.u32(a + 0x1c * i + 0x18, data)
                p.probe_mo_inventory_item(c, i, master, dc)
            fields.append((0x118, bytes([other, weapons, ammos])))
            ptrs.append((0x114, a, c))
            # The ECM's and jammer's slots (setTeam reads their master ids).
            fields.append((0x138, bytes([rng.choice((0xff, rng.randrange(n)))])))
            fields.append((0x13a, bytes([rng.choice((0xff, 0xff, rng.randrange(n)))])))
        if rng.random() < 0.7:
            n = rng.randrange(1, 6)
            a, c = self.malloc(self.cache_orig, 12 * n)
            self.write_both(a, c, struct.pack(f'<{3 * n}i', *[rng.randrange(-5, 300) for _ in range(3 * n)]))
            fields.append((0x120, struct.pack('<i', n)[:self.field_size[0x120]]))
            ptrs.append((0x11c, a, c))
        if rng.random() < 0.8:
            text = bytes(rng.choice(b'ABCDEFGHJKLMNPQRSTUVWXYZabcdefgh0123456789 -') for _ in range(rng.randrange(0, 20)))
            a, c = self.malloc(self.sys_orig, len(text) + 1)
            self.write_both(a, c, text + b'\0')
            ptrs.append((0xc4, a, c))
        name = bytes(rng.choice(b'ABCDEFGHJKLMNPQRSTUVWXYZ0123456789') for _ in range(rng.randrange(0, 30)))
        fields.append((0xc8, name.ljust(self.field_size[0xc8], b'\0')))
        if rng.random() < 0.7:
            a = o.alloc(0x10)
            o.u32(a, self.app_vt)
            self.pair(a, p.probe_mo_appearance_new())
            ptrs.append((0x1c4, a, self.o2p[a]))
        for off, new in ((0x1c8, p.probe_mo_control_new), (0x1cc, p.probe_mo_dynamics_new)):
            if rng.random() < 0.7:
                a = self.call(HEAP_MALLOC, ecx=self.cache_orig, args=(0xc,)) & 0xffffffff
                c = new()
                self.check(f'{what}: +{off:#x}\'s block', a, p.probe_mo_block(c))
                o.write(a, bytes(0xc))
                self.zero_slack(self.cache_orig, a, 0xc)
                blocks.append((a, 0xc))
                ptrs.append((off, a, c))
        # Its type (setPosition's handleDestruction).
        t = o.alloc(0x80)
        o.write(t, bytes(0x80))
        o.u32(t, self.type_vt)
        self.pair(t, p.probe_mo_type_new(-1, -1, 0.0, 0))
        ptrs.append((0x14, t, self.o2p[t]))
        if rng.random() < 0.6:
            pilot = rng.choice(self.pilots)
            ptrs.append((0x124, pilot, self.o2p[pilot]))
        self.mover_set(m, fields, ptrs)
        self.random_fields(rng, m)
        if rng.random() < 0.5 and len(self.handed) < MAX_SENSORS:
            self.hand_sensor(rng, what, m, False)
            s = self.handed[-1]
            self.mover_set(m, ptrs=[(0x128, s, self.sensors[s])])
        if rng.random() < 0.7:
            self.vcall(m, 0x80, [rng.choice((1, 1, 3))], f'{what}: setPotentialContact')
        self.compare_everything(f'{what}: its parts')

    def random_fields(self, rng, m):
        """The fields the calls read, at random."""
        x, y, z = rng.choice(self.on)
        fields = [
            (0x18, struct.pack('<3f', f32(x), f32(y), f32(z))),
            (0x30, struct.pack('<ii', rng.choice((0, 0, 0, 1, 2, 3, 4, 5)), rng.choice((-1, 0, 1, 1, 2)))),
            (0x4, struct.pack('<i', rng.choice((2, 2, 3, 4, 8)))),
            (0x88, struct.pack('<3f', *(f32(v) for v in self.unit(rng)))),
            (0x94, struct.pack('<3f', *(f32(rng.uniform(-30, 30)) for _ in range(3)))),
            (0xa0, struct.pack('<9f', *self.frame(rng))),
            (0x1d8, struct.pack('<i', rng.choice((-1, -1, 0, 3, 11)))),
            (0x79c, struct.pack('<i', rng.choice((0, 0, 1)))),
            (0x898, struct.pack('<i', rng.choice((-999, -999, 0, 1, 5)))),
        ]
        self.mover_set(m, fields)

    @staticmethod
    def unit(rng):
        v = [rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(0.2, 1)]
        n = sum(a * a for a in v) ** 0.5
        return [a / n for a in v]

    @staticmethod
    def frame(rng):
        import math
        a = rng.uniform(-math.pi, math.pi)
        c, s = math.cos(a), math.sin(a)
        return [f32(v) for v in (c, s, 0, -s, c, 0, 0, 0, 1)]

    # The world.
    def mover_world(self, rng):
        o, p = self.o, self.probe
        cant = rng.choice((0, 0, 1))
        chance = rng.choice((0, 1, 2, 50, 100))
        arcs = [f32(rng.uniform(30, 360)) for _ in range(3)]
        freq = f32(rng.uniform(0.5, 4))
        o.u32(CANT_BLOW, cant)
        o.u32(SALVAGE_CHANCE, chance)
        o.write(FIRE_ARC, struct.pack('<3f', *arcs))
        o.write(CONTACT_FREQUENCY, struct.pack('<f', freq))
        p.probe_mo_world(self.mp, cant, self.clock, chance, self.seed, (F * 3)(*arcs), freq)

    def world(self, rng, steps):
        o, p = self.o, self.probe
        self.world_no += 1
        w = f'world {self.world_no}'
        if self.world_mark is None:
            self.world_mark = o.heap_next
        o.heap_next = self.world_mark
        self.mplayer = 0  # (the network game's block, the world's own: set_network makes it)
        self.system_masks = []
        _, self.on = self.points(rng, 40)
        self.reset_contacts(w)
        self.teams = []
        for tid, alignment in ((0, 1), (1, -1), (2, 1)):
            self.teams.append(new_team(self, tid, alignment, rng.choice((8, 16, 30))))
        self.set_teams(rng.random() < 0.6)
        self.pilots = [self.random_pilot(rng, f'{w}: pilot {i}') for i in range(4)]
        self.commander = new_commander(self, f'{w}: the commander')
        a = self.commander[0]
        self.groups = [o.r32(a + 0xc + 4 * i) for i in range(4)]
        # (each whole block: the heap hands out a larger one when the rest is too small to split, and its slack
        # holds what each side left there; the pilots' too, the port's pilot beside its block)
        self.system_masks = [(b, (o.r32(b - 8) & ~3) - 8) for b in
                             [a] + [g for g in (o.r32(a + 0xc + 4 * i) for i in range(32)) if g]]
        self.system_masks += [self.pilot_block(x) for x in self.pilots]
        self.turn, self.clock = rng.randrange(0, 5), f32(rng.uniform(0, 10))
        self.mp = 1 if rng.random() < 0.25 else 0
        self.seed = rng.randrange(1 << 31)
        self.set_world()
        self.mover_world(rng)
        o.u32(NUM_MOVERS, 0)
        o.u32(FRIENDLY, 0)
        o.u32(ENEMY, 0)
        p.probe_mo_set_counts(0, 0, 0)
        self.mine, self.ids = [], set()
        count = rng.randrange(*self.mover_count)
        for i in range(count):
            m = self.new_mover(rng, f'{w}: mover {i}')
            self.give_parts(rng, m, f'{w}: mover {i}')
        # The groups' ids and points (getGroupId, getPoint).
        for g in self.groups:
            point = rng.choice(self.mine + [0])
            gid = rng.randrange(-1, 40)
            o.u32(g + 4, gid & 0xffffffff)
            o.u32(g + 0x3c, point)
            p.probe_mo_group_set(self.o2p[g], gid, self.o2p[point] or None)
        self.world_made(rng, w)
        self.compare_memory(f'{w}: made')
        for step in range(steps):
            self.step(rng, f'{w} step {step}')
            self.calls += 1
            if step % 10 == 9:
                self.compare_memory(f'{w} step {step}')
        self.world_ending(rng, w)
        # Each destroyed, its block let go.
        order = list(self.mine)
        rng.shuffle(order)
        for m in order:
            what = f'{w}: destroy {m:#x}'
            s = o.r32(m + 0x128)
            self.tidy_trackers(m)
            self.vcall(m, 8, [], what)
            if s:
                self.handed.remove(s)
            self.compare_everything(what)
            self.call(HEAP_FREE, ecx=self.cache_orig, args=(m,))
            p.probe_mo_drop_cached(self.ports[m])
            self.mine.remove(m)
            del self.blocks[m]
            self.destroyed += 1
            self.compare_memory(what)
        self.compare_counts(f'{w}: all destroyed')
        # The pilots destroyed and let go (the last takes the pilots' sort list with it).
        for x in self.pilots:
            self.delete_pilot(x, f'{w}: pilot {x:#x}')
            self.compare_log(f'{w}: pilot {x:#x} let go')
        # The commander let go, the teams destroyed, the roster cleared.
        a, c = self.commander
        o.call(CMD_DESTROY, ecx=a)
        p.probe_tm_cmd_call(c, 1, (U64 * 16)(), (U64 * 4)())
        self.call(CMD_DELETE, args=(a,))
        p.probe_tm_cmd_delete(c)
        self.system_masks = []
        # A destroyed mover's sensor goes back to the pool with its team (and stays on the team's list); a mission's
        # teams outlive its units, these don't: the team let go, on both sides, before the teams are destroyed.
        for s in self.sensors:
            if s not in self.handed and o.r32(s + 8):
                self.sensor_call(f'{w}: end: freed sensor {s:#x} setTeam(0)', s, 4, SS_SET_TEAM, (0,), (0,), ret=None)
        self.end_world(rng, w)
        o.write(ROSTER + 4 * 0x200, bytes(4 * 0xe00))  # (MoverRoster proper: ROSTER is id 0's place)
        p.probe_mo_roster_clear()
        self.compare_log(f'{w}: end')
        self.compare_tlog(f'{w}: end')

    # What a test built on this one adds to a world once its movers are made, and takes away before they go.
    def world_made(self, rng, w):
        pass

    def world_ending(self, rng, w):
        pass

    def tidy_trackers(self, m):
        """The ECMs and jammers an earlier setTeam left on a team's list, taken off the original's lists before its
        destroy, as the port's destroy takes them off first (FIX (A): the original's go on naming its freed block;
        docs/movers.md)."""
        o = self.o
        keep = (o.r32(m + 0x130), o.r32(m + 0x12c))
        for i in range(3):
            team = o.r32(TEAM_TABLE + 4 * i)
            if not team:
                continue
            for head, fn in ((0x810, REMOVE_ECM), (0x814, REMOVE_JAMMER)):
                at, stale = o.r32(team + head), []
                while at:
                    if o.r32(at) == m and at not in keep:
                        stale.append(at)
                    at = o.r32(at + 0x10)
                for at in stale:
                    self.call(fn, ecx=team, args=(at,))

    def on_map(self, m):
        """Whether the mover stands where the `on` points are (the lines' cells are the map's)."""
        h, mpv = self.half(), self.mpv()
        x, y = struct.unpack('<2f', self.o.read(m + 0x18, 8))
        return -h <= x < h - mpv * 1.01 and -h + mpv * 1.01 < y <= h * 0.9999

    # MC1-189's small functions.
    cover = {}

    def seen(self, *key):
        self.cover[key] = self.cover.get(key, 0) + 1

    def chunk_round(self, rng, m, w):
        """A chunk list's clear, add or grab on both sides, after the list and its count at random."""
        o, p = self.o, self.probe
        fam = rng.choice(('fire', 'crit', 'radio'))
        which = rng.randrange(2)
        n_off = {'fire': 0x268, 'crit': 0x670, 'radio': 0x778}[fam] + 4 * which
        list_off = {'fire': 0x270 + 0x200 * which, 'crit': 0x678 + 0x80 * which, 'radio': 0x780 + 7 * which}[fam]
        cap, width = {'fire': (0x80, 4), 'crit': (0x80, 1), 'radio': (7, 1)}[fam]
        base = {'fire': 0, 'crit': 3, 'radio': 6}[fam]
        if rng.random() < 0.75:
            count = rng.choice((0, 1, 2, rng.randrange(cap + 1), rng.randrange(cap + 1), cap, cap - 1))
            data = bytes(rng.randrange(256) for _ in range(count * width))
            self.mover_set(m, fields=((n_off, struct.pack('<i', count)), (list_off, data)))
        count = s32(o.r32(m + n_off))
        ops = ['clear', 'grab', 'add'] + (['add1'] if fam == 'radio' else [])
        op = rng.choice(ops)
        words = ()
        if op == 'clear':
            f, k, n = CHUNK_FUNCS[base], base, 0
            args = (which,)
        elif op == 'add1':
            f, k, n = CHUNK_FUNCS[7], 7, rng.randrange(256)
            args = (which, n)
        elif op == 'add':
            room = cap - 1 - count if fam != 'radio' else 4  # (a full list's Fatal ends the original's game: test_mover_bounds)
            if room < 0:
                return
            n = rng.randrange(0, min(5, room) + 1)
            if fam == 'fire':
                nw = o.read(m + 0x119, 1)[0]
                if nw == 0 or not o.r32(m + 0x114):
                    n = 0
                words = [(rng.getrandbits(32) & ~(0x1f << 2)) | (rng.randrange(max(nw, 1)) << 2) for _ in range(n)]
                blob = struct.pack(f'<{n}I', *words)
            else:
                blob = bytes(rng.randrange(256) for _ in range(n))
            buf = o.alloc(max(len(blob), 4))
            o.write(buf, blob)
            f, k = CHUNK_FUNCS[base + 1 if fam != 'radio' else 8], base + 1 if fam != 'radio' else 8
            args = (which, buf, n)
            host = ctypes.create_string_buffer(blob, max(len(blob), 4))
        else:
            size = 0x400 if fam == 'fire' else 0x80
            buf = o.alloc(size)
            o.write(buf, b'\xa5' * size)
            host = ctypes.create_string_buffer(b'\xa5' * size, size)
            if fam == 'fire':
                n = rng.choice((0, 1, 3, 0x40, 0x90, count, count + 1))
                f, k, args = CHUNK_FUNCS[2], 2, (which, buf, n)
            else:
                f, k, n = CHUNK_FUNCS[base + 2 if fam == 'crit' else 9], base + 2 if fam == 'crit' else 9, 0
                args = (which, buf)
        a = s32(self.call(f, ecx=m, args=args))
        port = p.probe_mo_chunks(self.ports[m], k, which, ctypes.cast(host, P) if op in ('add', 'grab') else None, n)
        self.check(f'{w}: {fam} {op} list {which} (count {count}, n {n})', a, port)
        self.seen('chunks', fam, op, n > 0 or count > 0)
        if op == 'grab':
            self.check(f'{w}: {fam} grab list {which} what it put', o.read(buf, len(host)), bytes(host.raw))
        self.compare_everything(w)

    def group_ops(self):
        """The group functions drawn from (the move and attack orders request paths: no path manager here)."""
        return [k for k in range(19) if k not in (10, 11, 14)]

    def group_round(self, rng, m, w):
        """One of MoverGroup's functions on one of the commander's groups, both sides (the interface's calls logged)."""
        o, p = self.o, self.probe
        g = rng.choice(self.groups)
        n = s32(o.r32(g + 8))
        if not 0 <= n <= 12:
            return
        if n < 4 and rng.random() < 0.7:  # (a group with movers to work on: some of them added first)
            for x in rng.sample(self.mine, min(len(self.mine), rng.randrange(1, 4))):
                if n < 11:
                    answer = I32()
                    self.call(GROUP_FUNCS[0], ecx=g, args=(x,))
                    p.probe_mo_group_op(self.o2p[g], 0, self.ports[x], 0, 0, (F * 3)(), (I32 * 9)(),
                                        ctypes.byref(answer))
                    n += 1
            compare_commander(self, self.commander[0], f'{w}: group {g:#x} filled')
            self.compare_everything(f'{w}: group {g:#x} filled')
        members = [o.r32(g + 0xc + 4 * i) for i in range(n)]
        op = rng.choice(self.group_ops())
        if op == 0 and n >= 12:
            op = 1  # (a group over full: the original's Fatal)
        if op == 8 and n == 0:
            return
        if op >= 10:
            for x in members:  # (the orders of a pilot with no vehicle read through address 0: test_warrior_bounds)
                pilot = o.r32(x + 0x124)
                if pilot and not o.r32(pilot + 0x64):
                    return
        other = rng.choice(self.mine)
        mover = rng.choice(members + [m, other]) if members else rng.choice((m, other))
        origin, now = rng.choice((0, 1, 2)), rng.choice((0, 1))
        x, y, z = (f32(v) for v in rng.choice(self.on))
        counts, host = o.alloc(36), (I32 * 9)()
        o.write(counts, bytes(36))
        cause = rng.randrange(0, 5)
        a = rng.randrange(0, max(n, 1)) if op == 8 else origin if op not in (9, 17, 18) else \
            rng.choice((0, 1)) if op == 9 else cause
        args = {0: (mover,), 1: (mover,), 2: (mover,), 3: (), 4: (mover,), 5: (rng.choice((0, 1)),), 6: (),
                7: (counts,), 8: (a,), 9: (a,), 10: (now, origin, bits(x), bits(y), bits(z), 0x10),
                11: (now, origin, mover, 0x20), 12: (origin,), 13: (origin,),
                14: (origin, mover, 1, 2, 3, 4, 0x30), 15: (origin, bits(x), bits(y), bits(z)), 16: (origin,),
                17: (cause,), 18: (cause,)}[op]
        try:
            eax = self.call(GROUP_FUNCS[op], ecx=g, args=args)
        except Exception as e:
            raise Fail(f'{w}: group op {op}{args}: the original stopped at {o.uc.reg_read(UC_X86_REG_EIP):#x}: '
                       f'{e}') from e
        pa = {5: args[0] if op == 5 else 0, 8: a, 9: a, 10: now, 11: now, 12: origin, 13: origin, 14: origin,
              15: origin, 16: origin, 17: cause, 18: cause}.get(op, 0)
        pb = origin if op in (10, 11) else 0x30 if op == 14 else 0
        vec = (F * 3)(x, y, z)
        answer = I32()
        got = p.probe_mo_group_op(self.o2p[g], op, self.ports[mover] if mover else None, pa, pb, vec, host,
                                  ctypes.byref(answer))
        w2 = f'{w} group {g:#x} op {op}'
        if op >= 10:  # (the orders kept: the bytes the original's stack left in them)
            for x in members:
                if o.r32(x + 0x124):
                    self.carry_unset_order_bytes(o.r32(x + 0x124))
        if op in (5, 8):
            self.check(f'{w2}: the mover', eax & 0xffffffff, self.name(got or 0))
        elif op == 6:
            self.check(f'{w2}: the point pilot', int(eax != 0), answer.value)
        elif op == 7:
            self.check(f'{w2}: counts', struct.unpack('<9i', o.read(counts, 36)), tuple(host))
        elif op not in (3, 9):
            self.check(f'{w2}: answer', s32(eax), answer.value)
        self.seen('group', op, n > 0)
        compare_commander(self, self.commander[0], w2)
        self.compare_everything(w2)

    def target_for(self, rng, m, pilot, w):
        """The pilot's last target another mover (or none), on both sides, often standing close."""
        others = [x for x in self.mine if x != m]
        t = rng.choice(others) if others and rng.random() < 0.85 else 0
        if t and rng.random() < 0.6:
            x, y, z = struct.unpack('<3f', self.o.read(m + 0x18, 12))
            self.vcall(t, 0x74, [(x + rng.uniform(-600, 600), y + rng.uniform(-600, 600), z)], w)
        self.set_last_target(pilot, t)

    def weapon_list(self, rng, m):
        """(count, the list's words): -1 for all the mover's weapons, or a list of its weapon indexes (and some not)."""
        o = self.o
        first, n = o.read(m + 0x118, 1)[0], o.read(m + 0x119, 1)[0]
        if rng.random() < 0.4 or n == 0:
            return -1, [0] * 16
        count = rng.randrange(1, min(n * 2, 12) + 1)
        return count, [rng.randrange(first, first + n) for _ in range(count)] + [0] * (16 - count)

    def summary_round(self, rng, m, w):
        o, p = self.o, self.probe
        pilot, inv = o.r32(m + 0x124), o.r32(m + 0x114)
        op = rng.choice((0, 0, 1, 2, 3, 5, 6, 7, 8, 9))
        if op <= 2 and not (pilot and inv):
            return
        if op in (3, 7, 8) and not inv:
            return
        if op == 9:  # (getFireRange(-2) reads the inventory at the longest-range weapon: test_mover_bounds)
            lr, n3 = o.read(m + 0x140, 1)[0], o.read(m + 0x118, 3)
            if lr != 0xff and not (inv and lr < sum(n3)):
                return
        spot = None
        if op == 5:
            if not o.r32(HOME_TEAM):
                return
            # A map place of the test's, taken off again after (the base's pointer compare names none of them).
            row, col = rng.randrange(0, 60), rng.randrange(0, 60)
            at = o.alloc(0x24)
            o.write(at, bytes(0x24))
            o.write(at + 4, struct.pack('<ii', row, col))
            spot = p.probe_mo_objpos_new(row, col)
            for which, addr in enumerate((0x809ef8, 0x809f00)):  # (some of the four cells seen, by either side)
                if o.r32(addr) and rng.random() < 0.4:
                    r, c = row + rng.randrange(2), col + rng.randrange(2)
                    self.call(0x644780, ecx=o.r32(addr), args=(r, c))
                    p.probe_mo_set_visible(which, r, c)
            self.mover_set(m, ptrs=[(0x3c, at, spot)])
        if op == 8:
            radius = rng.choice((0.0, 12.5, 400.0, 1234.5))
            o.write(MAX_VISUAL_RADIUS, struct.pack('<f', radius))
            p.probe_mo_visual_radius(radius)
        if op in (1, 2):
            self.target_for(rng, m, pilot, w)
        count, words = self.weapon_list(rng, m) if op <= 2 else (0, [0] * 16)
        arg = 0
        if op == 3:
            n = o.read(m + 0x118, 3)
            items = [o.read(inv + 0x1c * i, 1)[0] for i in range(n[0] + n[1] + n[2])]
            ammo = items[n[0] + n[1]:]
            for i in range(n[0] + n[1], n[0] + n[1] + n[2]):  # (the ammo items' amounts left)
                v = rng.choice((0, 1, 20, 250, 3000, -5))
                o.write(inv + 0x1c * i + 0xc, struct.pack('<h', v))
                p.probe_mo_item_amount(self.ports[m], i, v)
            arg = rng.choice((ammo * 3 if ammo else []) + items + [0, 5, 255]) if items else 5
        if op == 6:
            mx = rng.randrange(1, 1000)
            cur = rng.choice((mx, mx * 9 // 10, mx * 3 // 4, mx // 2, mx // 10, rng.randrange(0, mx + 1)))
            self.mover_set(m, fields=((0x70, struct.pack('<ii', mx, cur)),))
        lst = o.alloc(64)
        o.write(lst, struct.pack('<16i', *words))
        sec = o.alloc(8)
        o.write(sec, bytes(8))
        host = (I32 * 16)(*words)
        host2 = (I32 * 2)()
        fout = (F * 1)()
        try:
            a = self.call(SUMMARY_FUNCS[op], ecx=m, args=(sec, sec + 4) if op == 6 else (arg,) if op == 3 else
                          () if op >= 5 else (lst, count) if op != 2 else (lst, count, 0))
        except Exception as e:
            raise Fail(f'{w} summary {op}({count}, {words[:4]}): the original stopped at '
                       f'{o.uc.reg_read(UC_X86_REG_EIP):#x}: {e}') from e
        fa = float(o.st0()) if op in (7, 8, 9) else None
        port = p.probe_mo_summary(self.ports[m], op, host, count, host2, arg, fout)
        w2 = f'{w} summary {op}'
        if op in (7, 8, 9):
            if not close(f32(fa), fout[0]):
                raise Fail(f'{w2}: original {fa!r}, port {fout[0]!r}')
            self.seen('summary', op, fa != 0)
        elif op == 6:
            self.check(f'{w2}: class and destroyed', struct.unpack('<2i', o.read(sec, 8)), tuple(host2))
            self.seen('summary', 6, tuple(host2))
        else:
            self.check(f'{w2}: answer', s32(a), port)
            self.seen('summary', op, s32(a) if op <= 2 and s32(a) < 2 else 'many' if op <= 2 else s32(a) != 0)
            if op <= 2:
                self.check(f'{w2}: list', struct.unpack('<16i', o.read(lst, 64)), tuple(host))
        if spot is not None:
            self.mover_set(m, ptrs=[(0x3c, 0, 0)])
            p.probe_mo_objpos_free(spot)
        self.compare_everything(w2)

    def sort_round(self, rng, m, w):
        o, p = self.o, self.probe
        pilot, inv = o.r32(m + 0x124), o.r32(m + 0x114)
        if not (pilot and inv and self.on_map(m)):
            return
        self.target_for(rng, m, pilot, w)
        count, words = self.weapon_list(rng, m)
        if count > 0 and rng.random() < 0.5:
            words[rng.randrange(count)] = -1
        not_all = rng.choice((0, 0, 0, 1))
        lst, out = o.alloc(64), o.alloc(0xc8)
        o.write(lst, struct.pack('<16i', *words))
        o.write(out, b'\xa5' * 0xc8)
        host, host2 = (I32 * 16)(*words), (I32 * 50)(*([0xa5a5a5a5 - (1 << 32)] * 50))
        a = self.call(SUMMARY_FUNCS[4], ecx=m, args=(lst, out, count, not_all, 1))
        port = p.probe_mo_summary(self.ports[m], 4, host, count, host2, not_all, None)
        w2 = f'{w} sortWeapons({count}, {not_all})'
        self.check(f'{w2}: answer', s32(a), port)
        self.seen('sort', s32(a), count == -1)
        self.check(f'{w2}: list', struct.unpack('<16i', o.read(lst, 64)), tuple(host))
        self.check(f'{w2}: chances', struct.unpack('<50i', o.read(out, 0xc8)), tuple(host2))
        self.compare_everything(w2)

    # The calls.
    def step(self, rng, what):
        o, p = self.o, self.probe
        m = rng.choice(self.mine)
        pilot, inv, team = o.r32(m + 0x124), o.r32(m + 0x114), o.r32(m + 0x40)
        kind = rng.choice(('team', 'pilot', 'group', 'align', 'part', 'part3', 'position', 'velocity', 'awake',
                           'selected', 'commander', 'disable', 'shut', 'start', 'facing', 'geometry', 'lines',
                           'chunks', 'chunks', 'summary', 'summary', 'sort', 'event', 'challenger', 'groupop', 'groupop',
                           'getters', 'from_part', 'point', 'valid', 'fields', 'plain', 'withdraw', 'vital'))
        w = f'{what} {kind} {m:#x}'
        if kind == 'team':
            # (a team the sensors know: the third only when allied; the original's Fatal otherwise)
            t = rng.choice([t for k, t in enumerate(self.teams) if k < 2 or o.r32(ALLIED_TEAM) == t])
            s = o.r32(m + 0x128)
            if s and s32(o.r32(t + 0x80c)) >= s32(o.r32(t + 0x808)):
                return
            self.vcall(m, 0x1c4, [t], w)
        elif kind == 'pilot':
            if rng.random() < 0.3:
                self.vcall(m, 0x240, [rng.choice(self.pilots)], w)
            else:
                self.mover_set(m, ptrs=[(0x124, 0, 0)] if rng.random() < 0.3 else
                               [(0x124, (x := rng.choice(self.pilots)), self.o2p[x])])
        elif kind == 'group':
            self.vcall(m, 0x23c, [rng.choice(self.groups + [0])], w)
        elif kind == 'align':
            self.vcall(m, 0xc8, [rng.choice((-1, 0, 1, 2))], w)
        elif kind == 'part':
            i = rng.randrange(0x200, 0x1000)
            self.ids.add(i)
            self.vcall(m, 0x3c, [i], w)
        elif kind == 'part3':
            squad, group, mover = rng.randrange(0, 9), rng.randrange(0, 32), rng.randrange(0, 12)
            i = 0x200 + (squad * 32 + group) * 12 + mover
            if i >= 0x1000:
                return
            self.ids.add(i)
            self.vcall(m, 0x1d0, [squad, group, mover], w)
        elif kind == 'position':
            x, y, z = rng.choice(self.on) if rng.random() < 0.6 else rng.choice(self.anywhere)
            self.vcall(m, 0x74, [(f32(x), f32(y), f32(z))], w)
        elif kind == 'velocity':
            self.vcall(m, 0xa8, [tuple(f32(rng.uniform(-30, 30)) for _ in range(3))], w)
        elif kind == 'awake':
            if pilot and not o.r32(pilot + 0x64):
                return  # (orderPowerUp with no vehicle: the original reads through 0; test_warrior_bounds)
            self.vcall(m, 0x38, [rng.choice((0, 1, 2))], w)
            if pilot:
                self.carry_unset_order_bytes(pilot)  # (its power-up kept as the alarm order)
        elif kind == 'selected':
            self.vcall(m, 0xfc, [rng.choice((0, 0, 1))], w)
        elif kind == 'commander':
            self.vcall(m, 0xcc, [rng.randrange(-1, 8)], w)
        elif kind == 'disable':
            if pilot and not o.r32(pilot + 0x64):
                return  # (its pilot's handleAlarm with no vehicle: the original calls through 0; test_warrior_bounds)
            self.vcall(m, 0x30c, [rng.choice((0, 1, 2, 3, 3, 4, 7))], w)
        elif kind == 'shut':
            self.vcall(m, 0x310, [], w)
        elif kind == 'start':
            self.vcall(m, 0x314, [], w)
        elif kind == 'facing':
            g1 = tuple(f32(v) for v in rng.choice(self.on))
            g2 = tuple(f32(v) for v in rng.choice(self.on))
            pick = rng.randrange(3)
            if pick == 0:
                self.vcall(m, 0x330, [g1, g2], w)
            elif pick == 1:
                self.vcall(m, 0xe8, [g1, rng.randrange(-1, 3)], w)
            else:
                self.vcall(m, 0xec, [g1], w)
        elif kind == 'geometry':
            pick = rng.randrange(4)
            if pick == 0:
                self.vcall(m, 0x1d8, [], w)
            elif pick == 1:
                self.vcall(m, 0x1dc, [], w)
            elif pick == 2:
                self.vcall(m, 0x348, [], w)
            else:
                # The far end on the map: the walk reads the cells between it and the mover, and past the map's the
                # original reads what lies beyond its cells (the port's cellAt guards, FIX (A)).
                if not self.on_map(m):
                    return
                h, mpv = self.half(), self.mpv()
                x, y = struct.unpack('<2f', o.read(m + 0x18, 8))
                room = min(x + h, h - mpv * 1.01 - x, y + h - mpv * 1.01, h * 0.9999 - y) * 0.99
                wupm = struct.unpack('<f', o.read(WUPM, 4))[0]
                self.vcall(m, 0x70, [f32(rng.uniform(-360, 360)), f32(rng.uniform(0, min(600, room / wupm))),
                                     rng.choice((0, 1, 2, 3))], w)
        elif kind == 'lines':
            other = rng.choice(self.mine)
            if not (self.on_map(m) and self.on_map(other)):  # (off the map, the original reads past its cells)
                return
            pick = rng.randrange(5)
            if pick == 0:
                self.vcall(m, 0x1e0, [tuple(f32(v) for v in rng.choice(self.on))], w)
            elif pick == 1:
                self.vcall(m, 0xe4, [other], w)
            elif pick == 2:
                self.vcall(m, 0x1e4, [other, rng.randrange(-3, 3), rng.randrange(-3, 3)], w)
            elif team:
                if pick == 3:
                    self.vcall(m, 0xdc, [other], w)
                else:
                    self.vcall(m, 0xe0, [tuple(f32(v) for v in rng.choice(self.on))], w)
        elif kind == 'getters':
            pick = rng.randrange(6)
            n = s32(o.r32(m + 0x120)) if o.r32(m + 0x11c) else 0
            if pick < 3:
                if n > 0:
                    self.vcall(m, 0x2e8 + 4 * pick, [rng.randrange(n)], w)
            elif pick == 3:
                self.vcall(m, 0x340, [rng.randrange(-3, 9), rng.randrange(-3, 9)], w)
            elif pick == 4:
                self.vcall(m, 0x30, [], w)
            elif o.r32(m + 0xc4):
                self.vcall(m, 0x368, [], w)
        elif kind == 'from_part':
            i = rng.choice(sorted(self.ids) + [0, -1, -0x200, 0x1000, 0x2000]) if self.ids else 0
            if 0 < i < 0x200:
                return
            a = self.call(GET_MOVER, args=(i & 0xffffffff,)) & 0xffffffff
            self.check(f'{w}: getMoverFromPartId({i:#x})', a, self.name(p.probe_mo_from_part_id(i) or 0))
        elif kind == 'point':
            a = o.call(GET_POINT, ecx=m) & 0xffffffff
            self.check(f'{w}: getPoint', a, self.name(p.probe_mo_get_point(self.ports[m]) or 0))
        elif kind == 'valid':
            v = [f32(rng.uniform(-3000, 3000)) for _ in range(3)]
            o.call(SET_LAST_VALID, ecx=m, stack_args=tuple(bits(x) for x in v))
            p.probe_mo_set_last_valid(self.ports[m], *v)
        elif kind == 'fields':
            self.random_fields(rng, m)
        elif kind == 'plain':
            self.vcall(m, rng.choice(PLAIN), [], w)
        elif kind == 'withdraw':
            if pilot:
                self.vcall(m, 0x104, [], w)
        elif kind == 'vital':
            if o.r32(m + 0xc4):
                self.vcall(m, 0x1cc, [0], w)
        elif kind == 'chunks':
            self.chunk_round(rng, m, w)
        elif kind == 'groupop':
            self.group_round(rng, m, w)
        elif kind == 'summary':
            self.summary_round(rng, m, w)
        elif kind == 'sort':
            self.sort_round(rng, m, w)
        elif kind == 'event':
            ev = o.alloc(0x58)
            t = rng.choice((0, 0, 1, 2))  # (the bad codes and types Fatal: test_mover_bounds)
            v = rng.choice({0: (0x1c, 0x1d, 0x1e, 0x1f, 0, 5, 0x1b), 1: (6, 7), 2: (0, 3, 8)}[t])
            f54 = rng.randrange(-1, 12)
            o.write(ev, bytes(0x58))
            o.write(ev, struct.pack('<i', t))
            o.write(ev + 0xc, struct.pack('<i', v))
            o.write(ev + 0x54, struct.pack('<i', f54))
            a = self.call(HANDLE_EVENT, ecx=m, args=(ev,))
            self.check(f'{w}: handleEvent({t}, {v})', s32(a), p.probe_mo_event(self.ports[m], t, v, f54))
            self.seen('event', t, v)
        elif kind == 'challenger':
            other = rng.choice(self.mine + [0, 0])
            if rng.random() < 0.6:
                self.call(SET_CHALLENGER, ecx=m, args=(other,))
                p.probe_mo_set_challenger(self.ports[m], self.ports[other] if other else None)
            a = self.call(GET_CHALLENGER_FN, ecx=m) & 0xffffffff
            self.check(f'{w}: getChallenger', a, self.name(p.probe_mo_get_challenger(self.ports[m]) or 0))
            self.seen('challenger', other != 0, a != 0)
        self.compare_everything(w)


def main():
    worlds = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    rng = random.Random(8701)
    t = Movers()
    name = 'Achilles'
    try:
        if t.load(name) != 0:
            raise Fail(f'{name}: the map did not load')
        t.anywhere, _ = t.points(rng, 40)
        for _ in range(worlds):
            t.world(rng, 60)
        t.unload(name)
        t.probe.probe_mo_unhook()
        t.pilots_unhook()
        t.probe.probe_tm_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e}')
    for key in sorted(t.cover, key=str):
        print('  covered', key, t.cover[key])
    finish(True, f'ok: {worlds} worlds, {t.calls} calls, {t.destroyed} movers destroyed, {t.compared_heaps} heap '
                 f'comparisons: as the original')


if __name__ == '__main__':
    main()
