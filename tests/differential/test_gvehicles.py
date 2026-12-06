"""The ground vehicles, part 1 (docs/vehicles.md, MC1-118): a GroundVehicle made from its type, given its control, its
profile and its crew, against the original x86. On test_marines.py's world (the elementals', the object map, the mech
lists, the profiles' path, real pilots).

    .venv/bin/python tests/differential/test_gvehicles.py [rounds]

Vehicles made with createObject from every GroundVehicleType packet of OBJECT2.PAK (createInstance, init(ObjectType)),
each given a pilot, a control (setControl: its kinds and its failures) and a profile through init(FitIniFile): each
disc profile (PV*.FIT) and profiles of the test's (parts of the table as the items, amounts as a long or a byte, a
wrong FileType, blocks and keys missing). Then `rounds` random calls on a random vehicle, its fields drawn first: init(),
calcCV, getTotalEffectiveness, disable, destroy, createVehiclePilot, getPositionFromHS, getIfaceName and setControl.
After each: the answer, the vehicle's 0x948 bytes (pointers by what they name, floats within a tolerance), its
inventory, control and orders, its appearance, its pilot, the marine it made, the logs, the Fatal reports; the heaps
every 100 rounds and at the end.

Never asked (the original's crashes; tests/test_gvehicles_bounds.cpp): destroy with a status window (it calls
GroundVehicle::closeStatusWindow, 0x006724b0, which closes the pilot's and the vehicle's own window objects), getTotalEffectiveness with a pilot whose wounds
are past the table. A vehicle with no pilot is asked createVehiclePilot on the port alone, at the end.
"""
import ctypes
import random
import re
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from unicorn import UcError  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_EIP  # noqa: E402

import test_buildings as tb  # noqa: E402
import test_effects as fx  # noqa: E402
from fastfiles import archives, s32  # noqa: E402
from original import finish  # noqa: E402
from terrain import Fail, bits, f32  # noqa: E402
from test_effects import I32, P, U64, close, fl  # noqa: E402
from test_elementals import (ACTOR_SIZE, ELEMENTAL, MOVER_POINTERS, PACKET_KIND as EL_PACKET_KIND,  # noqa: E402
                             Elementals, ITEM_UNSET, u32)
from test_marines import Marines, NUM_MARINES  # noqa: E402
from test_terrobjs import terrobj_world  # noqa: E402

GV = 14
SIZE = 0x948
fx.NAMES[GV] = 'ground vehicle'
fx.SIZES[GV] = SIZE
fx.DELETING_DTOR[GV] = 0x0066a3f0
PACKET_KIND = {**EL_PACKET_KIND, GV: 3}
CREATE_RETURN = 0x0066a22e  # createInstance, just past its operator new
FUNCTIONS = {0: 0x0066a5b0, 1: 0x0066a6b0, 2: 0x0066ab80, 3: 0x0066a970, 4: 0x0066b710, 5: 0x00672520,
             6: 0x0066d830, 7: 0x0066b8b0, 8: 0x0066dc40, 9: 0x0066d650, 10: 0x0066a380, 11: 0x00687430}
NAMES = {0: 'init()', 3: 'setControl', 4: 'calcCV', 5: 'getTotalEffectiveness', 6: 'disable', 7: 'destroy',
         8: 'createVehiclePilot', 9: 'getPositionFromHS', 10: 'getIfaceName'}
TAIL_FLOATS = (0x8ac, 0x8d4)
# The tail's pointers by offset: the probe's pointer slot.
TAIL_POINTERS = {0x8c0: 0, **{0x8ec + 4 * i: 1 + i for i in range(10)}, **{0x914 + 4 * i: 11 + i for i in range(4)},
                 0x930: 15}
PILOT_WOUNDS = 0x2c
STRING_TAG = 0x434d5253
GV_SIZES = {5: 0x98, 9: 0x78}  # the appearances' sizes by class
# The appearance's words nothing writes, its block's fill (the original's), by class.
ACTOR_UNWRITTEN = {5: (0x54, 0x58, 0x7c, 0x84), 9: ()}
PROFILES = tuple(sorted({n.decode() for n in re.findall(
    rb'data\\missions\\profiles\\P[Vv][0-9]+\.[fF][iI][tT]', open(str(archives()['MISSION.FST']), 'rb').read())}))

PU64 = ctypes.POINTER(U64)
SIGNATURES = {
    'probe_gv_kind': ([P], I32), 'probe_gv_tail': ([P, ctypes.c_char_p, PU64], None),
    'probe_gv_set_tail': ([P, ctypes.c_char_p, PU64], None),
    'probe_gv_body': ([P, I32, ctypes.c_char_p], None), 'probe_gv_armor': ([P, I32, ctypes.c_float, I32], None), 'probe_gv_call': ([P, I32, PU64, PU64], I32),
}


class GVehicles(Marines):
    def __init__(self, rng):
        super().__init__(rng)
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.vehicles = []
        self.profiled, self.whole = set(), set()

        # createInstance's fresh block: what the heap held, where the port's constructor zeroes (as the elementals').
        def fresh(uc, address, size, user_data):
            block = uc.reg_read(UC_X86_REG_EAX)
            if block:
                uc.mem_write(block, bytes(SIZE))
        self.o.uc.hook_add(UC_HOOK_CODE, fresh, begin=CREATE_RETURN, end=CREATE_RETURN)

    # The objects.
    def add_object(self, addr, port, what):
        if self.probe.probe_gv_kind(port) != GV:
            return super().add_object(addr, port, what)
        self.pair(addr, port)
        self.kind[addr] = GV
        return GV

    def tail(self, c):
        tail, ptrs = ctypes.create_string_buffer(0xa8), (U64 * 16)()
        self.probe.probe_gv_tail(c, tail, ptrs)
        return bytearray(tail.raw[:0xa8]), ptrs

    def port_image(self, addr):
        """The vehicle in the original's layout, every pointer in the original's terms."""
        if self.kind[addr] != GV:
            return super().port_image(addr)
        p, c = self.probe, self.o2p[addr]
        img, ptrs = ctypes.create_string_buffer(0x8a0), (U64 * 64)()
        p.probe_mo_get(c, img, ptrs)
        out = bytearray(img.raw) + bytearray(SIZE - 0x8a0)
        names = {}
        for off, k in fx.POINTERS.items():
            v = ptrs[k]
            names[off] = (p.probe_ot_block(v) if v else 0) if k == 0 else self.name_port(v, f'+{off:#x}')
        k = 7
        for off, _, kind in self.layout:
            if kind != 2:
                continue
            v = ptrs[k]
            k += 1
            how = MOVER_POINTERS.get(off)
            if how is None:
                raise Fail(f'+{off:#x}: a pointer the test doesn\'t name (test bug)')
            names[off] = p.probe_el_block(how, v) if how else self.name_port(v, f'+{off:#x}')
        for off, v in names.items():
            struct.pack_into('<I', out, off, v)
        tail, tp = self.tail(c)
        out[0x8a0:SIZE] = tail
        for off, k in TAIL_POINTERS.items():
            struct.pack_into('<I', out, off, self.name_port(tp[k], f'+{off:#x}'))
        return bytes(out), None

    def gcovered(self):
        if not hasattr(self, '_gcov'):
            cov = set(range(4, 0x84))
            for off, size, _ in self.layout:
                cov.update(range(off, off + size))
            cov.update(range(0x8a0, SIZE))
            self._gcov = cov
        return self._gcov

    def gfloats(self):
        if not hasattr(self, '_gfloats'):
            fs = set(fx.FLOATS) | set(TAIL_FLOATS)
            for off, size, kind in self.layout:
                if kind == 1:
                    fs.update(range(off, off + size, 4))
            self._gfloats = fs
        return self._gfloats

    def compare_object(self, addr, what, unset=()):
        if self.kind[addr] != GV:
            return super().compare_object(addr, what, unset)
        orig = bytes(self.o.read(addr, SIZE))
        img = self.port_image(addr)[0]
        cov, floats, pad = self.gcovered(), self.gfloats(), set(fx.PADDING)
        bad = []
        for off in range(4, SIZE, 4):
            if any(s <= off < s + n for s, n in unset):
                continue
            if off in floats:
                a, c = fl(struct.unpack_from('<I', orig, off)[0]), fl(struct.unpack_from('<I', img, off)[0])
                if not close(a, c):
                    bad.append(f'+{off:#x}: original {a!r}, port {c!r}')
                continue
            if any(b in cov and b not in pad and orig[b] != img[b] for b in range(off, off + 4)):
                bad.append(f'+{off:#x}: original {orig[off:off + 4].hex()}, port {img[off:off + 4].hex()}')
        if bad:
            raise Fail(f'{what}: ' + '; '.join(bad[:16]) + (f' ({len(bad)} words)' if len(bad) > 16 else ''))
        self.compare_parts(addr, what)

    def compare_parts(self, addr, what):
        if self.kind[addr] != GV:
            return super().compare_parts(addr, what)
        # The inventory, control and orders as the elementals' (their appearance's size aside), then its appearance.
        o, p, c = self.o, self.probe, self.o2p[addr]
        inv = o.r32(addr + 0x114)
        if inv:
            for i in range(sum(self.item_counts(addr))):
                buf = ctypes.create_string_buffer(0x1c)
                p.probe_el_item(c, i, buf)
                a = bytes(o.read(inv + 0x1c * i, 0x1c))
                if a != buf.raw[:0x1c]:
                    raise Fail(f'{what}: item {i}: original {a.hex()}, port {buf.raw[:0x1c].hex()}')
        body = o.r32(addr + 0xf8)
        if body:
            for i in range(5):
                buf = ctypes.create_string_buffer(0x14)
                p.probe_gv_body(c, i, buf)
                a = bytearray(o.read(body + 0x14 * i, 0x14))
                a[4:8], a[0x10], a[0x13] = bytes(4), 0, 0
                if addr not in self.profiled:  # (the structure left: init(FitIniFile)'s; before it, the heap's block's)
                    a[0xc:0x10] = bytes(4)
                    buf.raw = buf.raw[:0xc] + bytes(4) + buf.raw[0x10:]
                if struct.unpack_from('<I', a, 8)[0]:
                    struct.pack_into('<I', a, 8, 1)
                if a != bytearray(buf.raw[:0x14]):
                    raise Fail(f'{what}: body location {i}: original {bytes(a).hex()}, port {buf.raw[:0x14].hex()}')
        control = o.r32(addr + 0x1c8)
        if control:
            vt = o.r32(control)
            if o.r32(control + 4) != addr:
                raise Fail(f'{what}: its control\'s mover: {o.r32(control + 4):#x}')
            self.counts[f'control {vt:#x}'] = self.counts.get(f'control {vt:#x}', 0) + 1
        app = o.r32(addr + 0x1c4)
        if app:
            ptrs = (U64 * 64)()
            img = ctypes.create_string_buffer(0x8a0)
            p.probe_mo_get(c, img, ptrs)
            k, port_app = 7, None
            for off, _, kind in self.layout:
                if kind == 2:
                    if off == 0x1c4:
                        port_app = ptrs[k]
                    k += 1
            buf = ctypes.create_string_buffer(0x200)
            cls = p.probe_ar_image(port_app, buf)
            size = GV_SIZES.get(cls)
            if size is None:
                raise Fail(f'{what}: its appearance\'s class {cls}')
            a, b = bytearray(o.read(app, size)), bytearray(buf.raw[:size])
            if struct.unpack_from('<I', a, 0x10)[0] != addr:
                raise Fail(f'{what}: its appearance\'s object')
            a[0:4], a[0x10:0x14] = bytes(4), bytes(4)
            for off in ACTOR_UNWRITTEN[cls]:
                a[off:off + 4] = b[off:off + 4] = bytes(4)
            if a != b:
                k = next(i for i in range(size) if a[i] != b[i]) & ~3
                raise Fail(f'{what}: its appearance (class {cls}) at +{k:#x}: original {a[k:k + 4].hex()}, port '
                           f'{b[k:k + 4].hex()}')
            self.counts[f'appearance class {cls}'] = self.counts.get(f'appearance class {cls}', 0) + 1

    def part_blocks(self):
        """As the elementals', and the vehicles' bodies (C++ arrays on the port's side, compared field by field)."""
        return super().part_blocks() + [b for a in self.vehicles if a in self.kind for b in [self.o.r32(a + 0xf8)] if b]

    def heap_memory(self, what, oh, ph, masks=()):
        """As the elementals', less the marines' records on the object map (a block the heap gave again holds the
        word its previous owner left: test_marines.py frees none)."""
        if oh == self.sys_orig:
            # (and the string table's cached entries, cLoadString's: tagged 'SRMC', the port's blocks unwritten)
            strings = [b for b in self.in_use(oh) if self.o.r32(b) == STRING_TAG]
            masks = list(masks) + self.taken(oh, [self.o.r32(m + 0x3c) for m in self.marines if m in self.kind]
                                             + strings)
        elif oh == self.o.r32(fx.OBJECT_CACHE):
            # The armor blocks: each plate's three padding bytes are the heap's, and the whole block is until a
            # profile has read every plate.
            for a in self.vehicles:
                armor = self.o.r32(a + 0x10c) if a in self.kind else 0
                if not armor or not self.taken(oh, [armor]):
                    continue
                if a not in self.whole:
                    masks.append((armor, 0x28))
                else:
                    masks += [(armor + 8 * k + 5, 3) for k in range(5)]
        super().heap_memory(what, oh, ph, masks)

    def slack(self, heap):
        """The elementals' (names, ammo totals, ratings), and the crew's name's bytes past its text."""
        o, out = self.o, super().slack(heap)
        for a in self.vehicles:
            if a not in self.kind:
                continue
            crew, armor = o.r32(a + 0x928), o.r32(a + 0x10c)
            if crew and self.taken(heap, [crew]):
                asked = len(bytes(o.read(crew, 0x100)).split(b'\0')[0]) + 1
                size = (o.r32(crew - 8) & ~1) - 8
                if size > asked:
                    out.append((crew + asked, size - asked))
            if armor and self.taken(heap, [armor]) and (o.r32(armor - 8) & ~1) - 8 > 0x28:
                out.append((armor + 0x28, (o.r32(armor - 8) & ~1) - 8 - 0x28))
        return out

    # Fields on both sides.
    def write_fields(self, addr, changes):
        if self.kind[addr] != GV:
            return super().write_fields(addr, changes)
        o, p, c = self.o, self.probe, self.o2p[addr]
        img, ptrs = ctypes.create_string_buffer(0x8a0), (U64 * 64)()
        p.probe_mo_get(c, img, ptrs)
        body = bytearray(img.raw)
        tail, tp = self.tail(c)
        for off, data in changes:
            o.write(addr + off, data)
            if off in TAIL_POINTERS:
                tp[TAIL_POINTERS[off]] = self.o2p.get(struct.unpack('<I', data)[0]) or 0
            elif off >= 0x8a0:
                tail[off - 0x8a0:off - 0x8a0 + len(data)] = data
            else:
                body[off:off + len(data)] = data
        p.probe_mo_set(c, bytes(body), ptrs)
        p.probe_gv_set_tail(c, bytes(tail), tp)

    # Calls on both sides.
    def gv_call(self, addr, fn, *args, words=None):
        """fn on both sides: (the original's answer, the port's, the port's out words)."""
        a_words = (U64 * 12)(*(words if words is not None else [u32(x) for x in args]))
        out = (U64 * 8)()
        a = self.call(FUNCTIONS[fn], ecx=addr, args=args)
        c = self.probe.probe_gv_call(self.o2p[addr], fn, a_words, out)
        return a, c, list(out)

    def compare_vehicle(self, addr, what):
        self.compare_fatals(what)
        self.compare_log(what)
        self.compare_elog(what)
        self.compare_blog(what)
        self.compare_object(addr, what)
        pilot = self.pilot_of.get(addr)
        if pilot:
            self.compare_pilot(pilot, f'{what}: its pilot')

    def make_vehicle(self, ident, what, rng):
        self.profiled = {x for x in self.profiled if x in self.kind}  # (an address reused is a new vehicle's)
        self.whole = {x for x in self.whole if x in self.kind}
        a = self.create(ident, what)
        if not a:
            return 0
        self.compare_log(what)
        self.compare_elog(what)
        self.elementals.append(a)
        self.vehicles.append(a)
        pilot = self.make_pilot(f'{what}: its pilot')
        self.pilot_write_pointer(pilot, 0x64, a, self.o2p[a])
        self.write_pointer(a, 0x124, pilot)
        self.pilot_of[a] = pilot
        team = rng.choice(self.teams)  # (the mission's loader's: createVehiclePilot hands it on to the marine)
        x, y, _ = self.gv_call(a, 11, team, words=[self.o2p[team]])
        self.check(f'{what}: setTeam', s32(x), y)
        self.set_vcontrol(a, rng.choice((1, 2, 2, 2, 3, 5)), rng.choice((2, 2, 2, 0xffffffff, 3)), what)
        self.compare_vehicle(a, f'{what}: setControl')
        self.counts['vehicles made'] = self.counts.get('vehicles made', 0) + 1
        return a

    def set_vcontrol(self, a, kind, data, what):
        x, y, _ = self.gv_call(a, 3, kind, data)
        self.check(f'{what}: setControl({kind}, {data:#x})', s32(x), y)
        key = f'setControl {kind} {data:#x}: {s32(x)}'
        self.counts[key] = self.counts.get(key, 0) + 1
        control = self.o.r32(a + 0x1c8)
        if control and self.o.r32(control + 8) and self.o.r32(control + 8) not in self.orders:
            self.orders.append(self.o.r32(control + 8))

    # The profiles.
    def random_profile(self, rng, name):
        bf = self.by_form
        others_pool = [i for f in (0, 1, 3, 4, 5, 0xb, 0xc, 0xd, 0xe, 0xf, 0x10, 0x11, 0x12, 0x13) for i in
                       bf.get(f, [])]
        if self.free_sensors() > 6:
            others_pool += bf.get(2, [])[:4]
        weapons = [i for f in (6, 7, 8, 9) for i in bf.get(f, [])]
        ammo = bf.get(10, [])
        n_other, n_weapons, n_ammo = rng.choice((0, 0, 1, 2, 3, 5)), rng.choice((0, 1, 1, 2, 3, 4)), \
            rng.choice((0, 0, 1, 2, 3))
        lines = ['[Header]', 'st FileType = "%s"' % rng.choice(('GroundVehicleProfile',) * 12 + ('ElementalProfile',)),
                 '[General]']
        # (always a Crew: with none the original copies its stack's leftovers; FIX (A), docs/vehicles.md)
        lines.append('st Crew = "%s"' % rng.choice(('Marine', 'A long crew name', 'x')))
        if rng.random() < 0.8:
            lines.append('b NotMineYet = %s' % rng.choice(('TRUE', 'FALSE', '1', '0')))
        if rng.random() < 0.8:
            lines.append('l DescIndex = %d' % rng.choice((0, 5, 40, 100, -1)))
        lines += ['l NameIndex = %d' % rng.choice((0, 3, 90)), f'f CurTonnage = {f32(rng.uniform(0, 80))!r}',
                  'c Status = %d' % rng.choice((0, 1, 2, 5)),
                  'st icon = "%s"' % rng.choice(('na.gif', 'vh1.tga', 'x' * 18))]
        if rng.random() < 0.6:
            lines.append('l BattleRating = %d' % rng.choice((-1, 0, 120, 7000)))
        lines += ['[Engine]', f'f Tonnage = {f32(rng.uniform(0, 20))!r}', f'ul Rating = {rng.choice((0, 60, 300))}',
                  f'uc MaxMoveSpeed = {rng.choice((0, 3, 6, 12, 17, 18, 26, 30, 200))}']
        if rng.random() < 0.7:
            lines.append('[MovementSystem]')
            for key in ('CrashAvoidSelf', 'CrashAvoidPath', 'CrashBlockSelf', 'CrashBlockPath'):
                if rng.random() < 0.7:
                    lines.append(f'l {key} = {rng.choice((0, 1, 2, 7))}')
            if rng.random() < 0.7:
                lines.append(f'f CrashYieldTime = {f32(rng.uniform(0, 5))!r}')
        lines += ['[Armor]', f'uc Type = {rng.choice((0, 1, 3))}', f'f Tonnage = {f32(rng.uniform(0, 9))!r}',
                  '[InventoryInfo]', f'uc NumOther = {n_other}', f'uc NumWeapons = {n_weapons}', f'uc NumAmmo = {n_ammo}']
        items = []
        for i in range(n_other):
            pool = others_pool + (self.ams if rng.random() < 0.2 else [])
            items.append([f'[Item:{i}]', f'uc MasterID = {rng.choice(pool)}'])
        for i in range(n_other, n_other + n_weapons):
            items.append([f'[Item:{i}]', f'uc MasterID = {rng.choice(weapons + self.ams)}',
                          f'uc FacesForward = {rng.choice((0, 1))}'])
        for i in range(n_other + n_weapons, n_other + n_weapons + n_ammo):
            amount = rng.choice(('l Amount = -1', 'l Amount = 12', 'uc Amount = 7', 'l Amount = 70000', 'l Amount = 0'))
            items.append([f'[Item:{i}]', f'uc MasterID = {rng.choice(ammo)}', amount])
        for item in items:
            lines += item
        for block in ('Front', 'Left', 'Right', 'Rear', 'Turret'):
            lines += [f'[{block}]', f'uc CurInternalStructure = {rng.choice((0, 1, 5, 12, 40))}',
                      f'uc MaxArmorPoints = {rng.choice((0, 9, 30, 50))}',
                      f'uc CurArmorPoints = {rng.choice((0, 3, 30, 50))}']
        self.stops[name] = (0, False)
        # A line dropped (the profile fails there or goes on), as the elementals'.
        if rng.random() < 0.2:
            k = rng.choice([k for k in range(2, len(lines)) if not lines[k].startswith(('[', 'st Crew'))])
            start = lines.index(f'[Item:0]') if '[Item:0]' in lines else len(lines)
            at = start
            for i, item in enumerate(items):
                if at <= k < at + len(item):
                    self.stops[name] = (i, k - at >= 2)
                at += len(item)
            del lines[k]
        self.write_fit(name, lines)
        return name

    def give_vprofile(self, addr, path, what):
        f, pf = self.open_fit(path, what)
        a, c, _ = self.gv_call(addr, 2, f, words=[pf])
        self.check(f'{what}: init(FitIniFile)', s32(a), c)
        self.close_fit(f, pf)
        stop, master_read = self.stops.get(path, (0, False))
        if s32(a) != 0 and (stop or master_read):
            self.counts['profiles failed in an item'] = self.counts.get('profiles failed in an item', 0) + 1
        self.settle_items(addr, s32(a) != 0, stop, master_read)
        self.profiled.add(addr)
        if s32(a) == 0:
            self.whole.add(addr)
        if s32(a) != 0:  # (the locations it never reached: the original's bytes there are the heap's, the port's zero)
            body = self.o.r32(addr + 0xf8)
            for i in range(5 if body else 0):
                buf = ctypes.create_string_buffer(0x14)
                self.probe.probe_gv_body(self.o2p[addr], i, buf)
                self.o.write(body + 0x14 * i + 0xc, buf.raw[0xc:0x10])
        self.compare_vehicle(addr, f'{what}: init(FitIniFile) {s32(a)}')
        key = f'profile {path.split(chr(92))[-1]} {s32(a)}' if path in PROFILES else f'profiles {s32(a)}'
        self.counts[key] = self.counts.get(key, 0) + 1
        return s32(a)

    # A random call.
    def random_fields(self, rng, addr):
        ch, r = [], rng.random
        if r() < 0.3:
            ch.append((0x938, struct.pack('<i', rng.choice((-1, -1, 0, 80, 2500)))))
        if r() < 0.3:
            ch.append((0x178, struct.pack('<f', rng.choice((0.0, 3.0, 6.0, 18.0, 27.0, 999.0, f32(rng.uniform(0, 60)),
                                                            float('nan'))))))
        if r() < 0.2:
            ch.append((0xe4, struct.pack('<f', rng.choice((0.0, 1.5, f32(rng.uniform(-100, 100)))))))
        if r() < 0.3:
            ch.append((0x144, struct.pack('<f', rng.choice((0.0, 0.0, 10.0, f32(rng.uniform(0, 90)))))))
            ch.append((0x148, struct.pack('<f', rng.choice((0.0, 5.0, f32(rng.uniform(0, 90)))))))
        if r() < 0.2:
            ch.append((0x30, struct.pack('<i', rng.choice((0, 0, 1, 2, 5)))))
        if ch:
            self.write_fields(addr, ch)
        inv = self.o.r32(addr + 0x114)
        n = sum(self.item_counts(addr))
        if inv and n and r() < 0.3:
            i = rng.randrange(n)
            buf = ctypes.create_string_buffer(0x1c)
            self.probe.probe_el_item(self.o2p[addr], i, buf)
            item = bytearray(buf.raw[:0x18])
            struct.pack_into('<i', item, 4, rng.choice((0, 0, 1)))
            self.o.write(inv + 0x1c * i, bytes(item))
            self.probe.probe_el_set_item(self.o2p[addr], i, bytes(item))
        # (armor words, a plate's current and maximum points)
        armor = self.o.r32(addr + 0x10c)
        if armor and r() < 0.4:
            k = rng.randrange(5)
            cur = f32(rng.choice((0.0, 3.0, 20.0, f32(rng.uniform(0, 60)))))
            mx = rng.choice((0, 0, 9, 30, 60))
            self.o.u32(armor + 8 * k, bits(cur))
            self.o.write(armor + 8 * k + 4, bytes([mx]))
            self.set_port_armor(addr, k, cur, mx)
        pilot = self.pilot_of.get(addr)
        if pilot and r() < 0.5:
            self.pilot_write(pilot, PILOT_WOUNDS, struct.pack('<f', rng.choice((0.0, 0.0, 1.0, 2.5, 4.0, 6.0))))

    def set_port_armor(self, addr, k, cur, mx):
        self.probe.probe_gv_armor(self.o2p[addr], k, cur, mx)

    def random_call(self, rng, addr, what):
        o = self.o
        fn = rng.choice((3, 4, 4, 5, 5, 5, 6, 7, 8, 9, 9, 10, 10))
        name = NAMES[fn]
        if fn == 3:
            self.set_vcontrol(addr, rng.choice((1, 2, 3, 3, 4)), rng.choice((2, 0xffffffff, 3)), what)
        elif fn == 6 and o.r32(addr + 0x8c0):
            return  # (the vehicle's smoke is let go by the object lists: one disable each)
        elif fn == 8:
            if o.r32(addr + 0x930) or not self.pilot_of.get(addr) or self.marine_room() < 2:
                return
            before = {w: self.mech_list(w) for w in (1, -1)}
            self.gv_call(addr, 8)
            self.compare_fatals(what)
            self.adopt_marines(before, what)
        elif fn == 9:
            v = o.alloc(12)
            hs = rng.randrange(0, 5)
            self.call(FUNCTIONS[9], ecx=addr, args=(v, hs))
            out = (U64 * 8)()
            self.probe.probe_gv_call(self.o2p[addr], 9, (U64 * 12)(hs), out)
            self.check(f'{what}: getPositionFromHS', bytes(o.read(v, 12)).hex(),
                       struct.pack('<3I', out[0], out[1], out[2]).hex())
        elif fn == 10:
            a = self.call(FUNCTIONS[10], ecx=addr)
            c = self.probe.probe_gv_call(self.o2p[addr], 10, (U64 * 12)(), (U64 * 8)())
            self.check(f'{what}: getIfaceName is its name', int(a == o.r32(addr + 0xc4)), c)
        elif fn == 5:
            a, c, out = self.gv_call(addr, 5)
            x, y = f32(float(o.st0())), fl(out[0])
            if not close(x, y):
                raise Fail(f'{what}: getTotalEffectiveness: original {x!r}, port {y!r}')
        else:
            args = ()
            if fn == 4:
                args = (rng.choice((0, 1)),)
            elif fn == 6:
                args = (rng.choice((0, 1, 2, 3)),)
            a, c, _ = self.gv_call(addr, fn, *args)
            if fn == 6:
                smoke, port_smoke = o.r32(addr + 0x8c0), self.tail(self.o2p[addr])[1][0]
                self.check(f'{what}: disable\'s smoke', int(smoke != 0), int(port_smoke != 0))
                if smoke:
                    self.add_object(smoke, port_smoke, what)
            if fn == 4:
                self.check(f'{what}: calcCV', s32(a), c)
        self.counts[name] = self.counts.get(name, 0) + 1
        self.compare_vehicle(addr, f'{what}: {name}')

    def delete_vehicle(self, addr, what):
        pilot = self.pilot_of.pop(addr, None)
        if pilot:
            self.pilot_write_pointer(pilot, 0x64, 0, None)
        self.delete(addr)
        self.elementals = [a for a in self.elementals if a != addr]
        self.vehicles = [a for a in self.vehicles if a != addr]
        self.profiled.discard(addr)
        self.whole.discard(addr)
        self.compare_fatals(what)
        self.compare_elog(what)
        if pilot:
            self.delete_pilot(pilot, what)

    def marine_room(self):
        return 100

    def adopt_marines(self, before, what):
        for w in (1, -1):
            orig, port = self.mech_list(w)
            old_orig, old_port = before[w]
            new_orig, new_port = orig[len(old_orig):], port[len(old_port):]
            if len(new_orig) != len(new_port):
                raise Fail(f'{what}: list {w}: the original added {len(new_orig)}, the port {len(new_port)}')
            for a, c in zip(new_orig, new_port):
                self.add_marine(a, c, what)
                self.compare_elemental(a, f'{what}: its marine')


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 1200
    start = time.time()
    rng = random.Random(1181)
    t = GVehicles(rng)
    o, p = t.o, t.probe
    counts = t.counts
    t.ident_of = {}
    try:
        terrobj_world(t, rng, PACKET_KIND)
        t.make_sides()
        p.probe_bd_hooks()
        t.setup_elementals()
        t.compare_all('the sides made')
        t.marine_world(rng)
        t.compare_all('the world made')
        for ident in t.idents[GV]:
            for path in PROFILES[:6]:
                t.piece_world()
                a = t.make_vehicle(ident, f'vehicle {ident}', rng)
                if a:
                    t.give_vprofile(a, path, f'vehicle {ident} {path}')
                    t.delete_vehicle(a, f'vehicle {ident}: deleted')
        for path in PROFILES:
            t.piece_world()
            a = t.make_vehicle(rng.choice(t.idents[GV]), f'profile {path}', rng)
            if a:
                t.give_vprofile(a, path, f'profile {path}')
                t.delete_vehicle(a, f'profile {path}: deleted')
        t.compare_heaps('the disc\'s profiles')
        for k in range(60):
            t.piece_world()
            a = t.make_vehicle(rng.choice(t.idents[GV]), f'profile {k}', rng)
            if a:
                t.give_vprofile(a, t.random_profile(rng, f'gv{k}.fit'), f'profile {k}')
                if rng.random() < 0.7:
                    t.delete_vehicle(a, f'profile {k}: deleted')
        t.compare_heaps('the test\'s profiles')
        for r in range(rounds):
            live = [a for a in t.vehicles if a in t.kind]
            what = f'round {r}'
            if len(live) < 6 or rng.random() < 0.02:
                t.piece_world()
                a = t.make_vehicle(rng.choice(t.idents[GV]), f'{what}: new', rng)
                if a:
                    path = rng.choice(PROFILES + (t.random_profile(rng, f'r{r}.fit'),) * 2)
                    t.give_vprofile(a, path, f'{what}: new')
                continue
            addr = rng.choice(live)
            if rng.random() < 0.03 and not o.r32(addr + 0x930):
                t.delete_vehicle(addr, f'{what}: {addr:#x} deleted')
                continue
            if rng.random() < 0.7:
                t.random_fields(rng, addr)
            t.random_call(rng, addr, f'{what}: {addr:#x}')
            if r % 100 == 99:
                t.compare_heaps(f'after {what}')
        t.compare_heaps('the end')
        # createVehiclePilot with no pilot (FIX (A)): the port alone, the original crashes at 0x66dd04.
        ident = rng.choice(t.idents[GV])
        a = t.create(ident, 'a vehicle with no pilot')
        team = rng.choice(t.teams)
        for fn in (11,):
            x, y, _ = t.gv_call(a, fn, team, words=[t.o2p[team]])
        t.probe.probe_gv_call(t.o2p[a], 8, (U64 * 12)(), (U64 * 8)())
        if not t.tail(t.o2p[a])[1][15]:
            raise Fail('a vehicle with no pilot: createVehiclePilot made no marine')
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
    finish(True, f'PASS: {len(t.idents[GV])} vehicle packets, {rounds} rounds ({fns}); {time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
