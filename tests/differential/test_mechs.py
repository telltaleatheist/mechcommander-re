"""The BattleMechs, part 1 (docs/mechs.md, MC1-126): a BattleMech made from its type, given its control, its profile
and its pilot, and saved, against the original x86. On test_gvehicles.py's world (the elementals', the object map,
the mech lists, the profiles' path, real pilots).

    .venv/bin/python tests/differential/test_mechs.py [rounds]

Mechs made with createObject from every BattleMechType packet of OBJECT2.PAK (createInstance, init(), init(ObjectType)),
each given a pilot, a control (setControl: its kinds and its failures) and a profile through init(FitIniFile): each
disc profile (PM*.FIT) and profiles of the test's (parts of the table as the items, the critical spaces filled at
random, amounts as a long or a byte, the movement block's crash numbers, a wrong FileType, keys missing). Each saved
with write, its file compared byte for byte. Then `rounds` random calls on a random mech, its fields drawn first:
init(File), setControl, calcCV, destroy, damageLoadedComponents, getPositionFromHS, getIfaceName,
isCrippled, getWeaponHeat, canMove, canJump, canPowerUp, calcMaxTargetDamage, write and frame_of_ref::my_acos. After
each: the answer, the mech's 0x958 bytes (pointers by what they name, floats within a tolerance), its inventory, body
locations and critical spaces, armor, control and orders, appearance and pilot, the logs, the Fatal reports; the
heaps every 100 rounds and at the end.

Stood in for on both sides, logged and compared in order: BattleMech::hitInventoryItem (70; MC1-133), through the
original's vtable slot +0x308 and battleMechHooks. The heap's bytes nothing writes are the port's on both sides (write
saves some of them): the critical spaces' and armor plates' padding, the armor of a mech just made (init() writes
none of it), the block of a deleted pilot and of MechActor's shadow file (the port's objects beside their blocks).

Never asked (the original's crashes; tests/test_mechs_bounds.cpp): write and damageLoadedComponents on a mech whose
profile stopped before its body locations (no critical spaces), destroy with a status window (closeStatusWindow,
MC1-131), a profile with no Name (the original copies its stack's leftovers), a critical space naming an item past the
inventory.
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
from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_EIP, UC_X86_REG_ESP  # noqa: E402

import objtypes as ot  # noqa: E402
import test_effects as fx  # noqa: E402
from fastfiles import archives, s32  # noqa: E402
from original import finish  # noqa: E402
from terrain import Fail, bits, f32  # noqa: E402
from test_effects import I32, P, U32, U64, close, fl  # noqa: E402
from test_elementals import MOVER_POINTERS, u32  # noqa: E402
from test_gvehicles import GV, GVehicles, PACKET_KIND as GV_PACKET_KIND  # noqa: E402
from test_terrobjs import terrobj_world  # noqa: E402
from warrior import DELETE as PILOT_DELETE, DESTROY as PILOT_DESTROY  # noqa: E402

MECH = 15
SIZE = 0x958
fx.NAMES[MECH] = 'mech'
fx.SIZES[MECH] = SIZE
fx.DELETING_DTOR[MECH] = 0x00676970
PACKET_KIND = {**GV_PACKET_KIND, MECH: 2}
CREATE_RETURN = 0x0067682e  # createInstance, just past its operator new
FUNCTIONS = {0: 0x00676b60, 1: 0x00676c70, 2: 0x006770c0, 3: 0x00676eb0, 4: 0x00678530, 5: 0x00678830,
             6: 0x00683000, 7: 0x0067ad50, 8: 0x00676960, 9: 0x006768c0, 10: 0x006768e0, 11: 0x00676940,
             12: 0x00676950, 13: 0x00678820, 14: 0x00682ac0, 15: 0x00687430, 16: 0x00678220, 17: 0x00678230,
             18: 0x0067af50}
NAMES = {0: 'init()', 3: 'setControl', 4: 'calcCV', 5: 'destroy', 6: 'damageLoadedComponents',
         7: 'getPositionFromHS', 8: 'getIfaceName', 9: 'isCrippled', 10: 'getWeaponHeat', 11: 'canMove',
         12: 'canJump', 13: 'canPowerUp', 14: 'calcMaxTargetDamage', 16: 'init(File)', 17: 'write', 18: 'my_acos'}
VTABLE, HIT_SLOT = 0x0077ecb0, 0x308
TAIL_FLOATS = (0x8b0, 0x8c4, 0x8e0, 0x8e4, 0x8e8, 0x934)
STATUS_WINDOW, IFACE_STRING = 0x8f4, 0x938
SPACES = (6, 12, 12, 12, 12, 12, 6, 6)
LOCATIONS = ('Head', 'CenterTorso', 'LeftTorso', 'RightTorso', 'LeftArm', 'RightArm', 'LeftLeg', 'RightLeg')
PLATES = LOCATIONS + ('RearCenterTorso', 'RearLeftTorso', 'RearRightTorso')
MECH_ACTOR_SIZE = 0x1ac
SYSTEM_HEAP, HEAP_MALLOC, HEAP_FREE = 0x007aaf8c, 0x00648020, 0x00648230
PACKET_FILE_CTOR, MECH_ACTOR_INIT, MECH_ACTOR_INIT_END = 0x0064d110, 0x0063d110, 0x0063d400
# The appearance's words its init leaves (the block's) and those kept in its block (test_appearance_render.py's
# MECH_LEFT and MECH_HELD).
ACTOR_UNWRITTEN = (0xa4, 0xa8, 0xac, 0xb0, 0xc4, 0xd8, 0xe4, 0x100, 0x104, 0x108, 0x110, 0x1a4, 0x124, 0x128, 0x16c,
                   0x170)
# The File writers write calls (FILE_WRITE..FILE_WRITE_STRING), each stood in for on the original's side.
FILE_WRITE, FILE_WRITE_BYTE, FILE_WRITE_WORD, FILE_WRITE_SHORT = 0x006467a0, 0x006464a0, 0x00646520, 0x006465a0
FILE_WRITE_LONG, FILE_WRITE_FLOAT, FILE_WRITE_STRING = 0x006465b0, 0x00646630, 0x006466b0
PROFILES = tuple(sorted({n.decode() for n in re.findall(
    rb'data\\missions\\profiles\\P[Mm][0-9]+\.[fF][iI][tT]', open(str(archives()['MISSION.FST']), 'rb').read())}))

PU64 = ctypes.POINTER(U64)
SIGNATURES = {
    'probe_bm_kind': ([P], I32), 'probe_bm_tail': ([P, ctypes.c_char_p], None),
    'probe_bm_set_tail': ([P, ctypes.c_char_p], None), 'probe_bm_body': ([P, I32, ctypes.c_char_p], None),
    'probe_bm_set_body': ([P, I32, ctypes.c_char_p], None), 'probe_bm_spaces': ([P, I32], U32),
    'probe_bm_crit': ([P, I32, ctypes.c_char_p], I32), 'probe_bm_set_crit': ([P, I32, ctypes.c_char_p], None),
    'probe_bm_armor_bytes': ([P, ctypes.c_char_p], I32), 'probe_bm_set_armor_bytes': ([P, ctypes.c_char_p], None),
    'probe_bm_armor': ([P, I32, ctypes.c_float, I32], None), 'probe_bm_hooks': ([], None), 'probe_bm_hit_stand_in': ([P], None),
    'probe_bm_unhook': ([], None), 'probe_bm_log': ([PU64, I32], I32),
    'probe_bm_write': ([P, ctypes.c_char_p], I32), 'probe_bm_call': ([P, I32, PU64, PU64], I32),
}


class Mechs(GVehicles):
    def __init__(self, rng):
        super().__init__(rng)
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o = self.o
        self.mechs, self.mlog, self.written = [], [], bytearray()
        self.files = 0

        def fresh(uc, address, size, user_data):
            block = uc.reg_read(UC_X86_REG_EAX)
            if block:
                uc.mem_write(block, bytes(SIZE))
        o.uc.hook_add(UC_HOOK_CODE, fresh, begin=CREATE_RETURN, end=CREATE_RETURN)
        # hitInventoryItem: the vtable's slot to a logging stand-in (thiscall, 2 words).
        hit = o.code(b'\xc3')
        o.stub_function(hit, lambda o: self.mlog.append((70, o.ecx, o.arg(0), o.arg(1))) or 0, 8)
        o.u32(VTABLE + HIT_SLOT, hit)
        # The File writers: their bytes to self.written.
        w = self.written
        o.stub_function(FILE_WRITE, lambda o: w.extend(o.read(o.arg(0), s32(o.arg(1)))) or o.arg(1), 8)
        o.stub_function(FILE_WRITE_BYTE, lambda o: w.append(o.arg(0) & 0xff) or 1, 4)
        o.stub_function(FILE_WRITE_WORD, lambda o: w.extend(struct.pack('<H', o.arg(0) & 0xffff)) or 2, 4)
        o.stub_function(FILE_WRITE_SHORT, lambda o: w.extend(struct.pack('<H', o.arg(0) & 0xffff)) or 2, 4)
        o.stub_function(FILE_WRITE_LONG, lambda o: w.extend(struct.pack('<I', o.arg(0))) or 4, 4)
        o.stub_function(FILE_WRITE_FLOAT, lambda o: w.extend(struct.pack('<I', o.arg(0))) or 4, 4)

        def write_string(o):
            text = bytes(o.read(o.arg(0), 0x400)).split(b'\0')[0]
            w.extend(text)
            return len(text)
        o.stub_function(FILE_WRITE_STRING, write_string, 4)
        self.fake_file = o.alloc(0x60)
        o.write(self.fake_file, bytes(0x60))
        # MechActor::init's shadow file (a PacketFile in systemHeap, the port's a C++ object beside its block):
        # its block, freed by the same init, holds the original's fields where the port's holds what was there.
        self.shadow_files = []

        def shadow_file(uc, address, size, user_data):
            ret = o.r32(uc.reg_read(UC_X86_REG_ESP))
            if MECH_ACTOR_INIT <= ret < MECH_ACTOR_INIT_END:
                self.shadow_files.append(uc.reg_read(UC_X86_REG_ECX))
        o.uc.hook_add(UC_HOOK_CODE, shadow_file, begin=PACKET_FILE_CTOR, end=PACKET_FILE_CTOR)

    # The objects.
    def add_object(self, addr, port, what):
        if self.probe.probe_bm_kind(port) != MECH:
            return super().add_object(addr, port, what)
        self.pair(addr, port)
        self.kind[addr] = MECH
        self.settle_shadow_file()
        self.settle_padding(addr, whole_armor=True)
        return MECH

    def tail(self, c):
        if self.probe.probe_bm_kind(c) != MECH:
            return super().tail(c)
        tail = ctypes.create_string_buffer(0xb8)
        self.probe.probe_bm_tail(c, tail)
        return bytearray(tail.raw[:0xb8])

    def port_image(self, addr):
        """The mech in the original's layout, every pointer in the original's terms."""
        if self.kind[addr] != MECH:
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
        out[0x8a0:SIZE] = self.tail(c)
        return bytes(out), None

    def mfloats(self):
        if not hasattr(self, '_mfloats'):
            fs = set(fx.FLOATS) | set(TAIL_FLOATS)
            for off, size, kind in self.layout:
                if kind == 1:
                    fs.update(range(off, off + size, 4))
            self._mfloats = fs
        return self._mfloats

    def compare_object(self, addr, what, unset=()):
        if self.kind[addr] != MECH:
            return super().compare_object(addr, what, unset)
        orig = bytearray(self.o.read(addr, SIZE))
        img = self.port_image(addr)[0]
        cov, floats, pad = set(self.gcovered()), self.mfloats(), set(fx.PADDING)
        # (the status window: the port's word says whether it has one)
        struct.pack_into('<I', orig, STATUS_WINDOW, int(struct.unpack_from('<I', orig, STATUS_WINDOW)[0] != 0))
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
        if self.kind[addr] != MECH:
            return super().compare_parts(addr, what)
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
        for i in range(8 if body else 0):
            buf = ctypes.create_string_buffer(0x14)
            p.probe_bm_body(c, i, buf)
            a = bytearray(o.read(body + 0x14 * i, 0x14))
            spaces = struct.unpack_from('<I', a, 8)[0]
            self.check(f'{what}: body location {i}: its critical spaces\' block', hex(spaces),
                       hex(p.probe_bm_spaces(c, i)))
            struct.pack_into('<I', a, 8, int(spaces != 0))
            a[0x13] = 0
            if a != bytearray(buf.raw[:0x14]):
                raise Fail(f'{what}: body location {i}: original {bytes(a).hex()}, port {buf.raw[:0x14].hex()}')
            if spaces:
                crit = ctypes.create_string_buffer(8 * 12)
                p.probe_bm_crit(c, i, crit)
                n = 8 * SPACES[i]
                x, y = bytearray(o.read(spaces, n)), bytearray(crit.raw[:n])
                for j in range(SPACES[i]):  # (the padding, the heap's)
                    x[8 * j + 1:8 * j + 4] = y[8 * j + 1:8 * j + 4] = bytes(3)
                if x != y:
                    raise Fail(f'{what}: body location {i}\'s critical spaces: original {bytes(x).hex()}, port '
                               f'{bytes(y).hex()}')
        armor = o.r32(addr + 0x10c)
        if armor:
            buf = ctypes.create_string_buffer(0x58)
            p.probe_bm_armor_bytes(c, buf)
            x, y = bytearray(o.read(armor, 0x58)), bytearray(buf.raw[:0x58])
            for k in range(11):
                x[8 * k + 5:8 * k + 8] = y[8 * k + 5:8 * k + 8] = bytes(3)
            if x != y:
                raise Fail(f'{what}: its armor: original {bytes(x).hex()}, port {bytes(y).hex()}')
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
            a, b = bytearray(o.read(app, MECH_ACTOR_SIZE)), bytearray(buf.raw[:MECH_ACTOR_SIZE])
            if struct.unpack_from('<I', a, 0x10)[0] != addr or struct.unpack_from('<I', a, 0x38)[0] != addr:
                raise Fail(f'{what}: its appearance\'s object or mech')
            a[0:4], a[0x10:0x14], a[0x38:0x3c], b[0x38:0x3c] = bytes(4), bytes(4), bytes(4), bytes(4)
            for off in ACTOR_UNWRITTEN:
                a[off:off + 4] = b[off:off + 4] = bytes(4)
            if a != b:
                k = next(i for i in range(MECH_ACTOR_SIZE) if a[i] != b[i]) & ~3
                raise Fail(f'{what}: its appearance (class {cls}) at +{k:#x}: original {a[k:k + 4].hex()}, port '
                           f'{b[k:k + 4].hex()}')

    def settle_padding(self, addr, whole_armor=False):
        """The critical spaces' and armor plates' padding bytes (the heap's, nothing writes them), and with
        whole_armor the armor's every byte (a mech just made: init() writes none of it): the port's on the
        original's side, so write's file and the heaps compare whole."""
        o, p, c = self.o, self.probe, self.o2p[addr]
        armor = o.r32(addr + 0x10c)
        if armor:
            buf = ctypes.create_string_buffer(0x58)
            p.probe_bm_armor_bytes(c, buf)
            if whole_armor:
                o.write(armor, buf.raw[:0x58])
            for k in range(11):
                o.write(armor + 8 * k + 5, buf.raw[8 * k + 5:8 * k + 8])
        body = o.r32(addr + 0xf8)
        for i in range(8 if body else 0):
            spaces = o.r32(body + 0x14 * i + 8)
            if not spaces:
                continue
            crit = ctypes.create_string_buffer(8 * 12)
            p.probe_bm_crit(c, i, crit)
            for j in range(SPACES[i]):
                o.write(spaces + 8 * j + 1, crit.raw[8 * j + 1:8 * j + 4])
            self.settle_cache_slack(spaces, 8 * SPACES[i])
        if armor:
            self.settle_cache_slack(armor, 0x58)

    def settle_cache_slack(self, block, used):
        """An objectCache block's bytes past the `used` its owner writes (the heap's rounding): the port's."""
        o = self.o
        size = (o.r32(block - 8) & ~1) - 8
        if size <= used:
            return
        out = (U32 * 4)()
        heap = self.probe.probe_otm_object_heap()
        self.probe.probe_heapmanager_fields(heap, out)
        base = self.probe.probe_heapmanager_memory(heap)
        o.write(block + used, ctypes.string_at(base + (block + used - out[0]), size - used))

    def let_go(self, uc, address, size, data):
        """objtypes.py's, and the type's numUsers (+8, the original's: its delete reads it) put in the port's block
        too: the mechs' types are let go with their last mech, and the block's +8 is left behind in the heap."""
        super().let_go(uc, address, size, data)
        block = self.o.arg(0)
        if address != ot.TYPE_DELETE or not block or not self.o.r32(ot.TYPE_CACHE):
            return
        out = (U32 * 4)()
        heap = self.probe.probe_otm_type_heap()
        self.probe.probe_heapmanager_fields(heap, out)
        ctypes.memmove(self.probe.probe_heapmanager_memory(heap) + (block + 8 - out[0]), bytes(self.o.read(block + 8, 4)), 4)

    def settle_freed(self, block, what):
        """A freed systemHeap block where the original kept an object and the port kept its C++ object beside it
        (the shadow file, a pilot): past its free list's words (data +0, +4), the port's bytes on the original's
        side, so what reuses it compares whole."""
        o = self.o
        size = (o.r32(block - 8) & ~3) - 8
        if size <= 8:
            return
        out = (U32 * 4)()
        self.probe.probe_heapmanager_fields(self.sys_port, out)
        port = ctypes.string_at(self.probe.probe_heapmanager_memory(self.sys_port) + (block + 8 - out[0]), size - 8)
        o.write(block + 8, port)
        self.counts[f'{what} settled'] = self.counts.get(f'{what} settled', 0) + 1

    def settle_shadow_file(self):
        for block in self.shadow_files:
            self.settle_freed(block, 'shadow files')
        self.shadow_files = []

    def delete_pilot(self, a, what):
        """warrior.py's, the block's bytes the port's (its pilot kept beside it) before the original frees it."""
        p, c = self.probe, self.o2p[a]
        self.call(PILOT_DESTROY, ecx=a)
        p.probe_mw_call(c, 3, (U64 * 8)(), (U64 * 4)())
        self.compare_pilot(a, f'{what}: destroyed')
        block, size = self.pilot_block(a)
        out = (U32 * 4)()
        p.probe_heapmanager_fields(self.sys_port, out)
        self.o.write(block, ctypes.string_at(p.probe_heapmanager_memory(self.sys_port) + (block - out[0]), size))
        self.counts['pilots settled'] = self.counts.get('pilots settled', 0) + 1
        self.call(PILOT_DELETE, args=(a,))
        p.probe_mw_delete(c)
        self.pilots_made.remove(a)
        del self.p2o[c], self.o2p[a]

    def part_blocks(self):
        """The vehicles' and elementals', and the mechs' bodies (C++ arrays on the port's side)."""
        return super().part_blocks() + [b for a in self.mechs if a in self.kind for b in [self.o.r32(a + 0xf8)] if b]

    def slack(self, heap):
        """The vehicles', and the description's bytes past its text."""
        o, out = self.o, super().slack(heap)
        for a in self.mechs:
            if a not in self.kind:
                continue
            text = o.r32(a + IFACE_STRING)
            if text and self.taken(heap, [text]):
                asked = len(bytes(o.read(text, 0x100)).split(b'\0')[0]) + 1
                size = (o.r32(text - 8) & ~1) - 8
                if size > asked:
                    out.append((text + asked, size - asked))
        return out

    # Fields on both sides.
    def write_fields(self, addr, changes):
        if self.kind[addr] != MECH:
            return super().write_fields(addr, changes)
        o, p, c = self.o, self.probe, self.o2p[addr]
        img, ptrs = ctypes.create_string_buffer(0x8a0), (U64 * 64)()
        p.probe_mo_get(c, img, ptrs)
        body = bytearray(img.raw)
        tail = self.tail(c)
        for off, data in changes:
            o.write(addr + off, data)
            if off >= 0x8a0:
                tail[off - 0x8a0:off - 0x8a0 + len(data)] = data
            else:
                body[off:off + len(data)] = data
        p.probe_mo_set(c, bytes(body), ptrs)
        p.probe_bm_set_tail(c, bytes(tail))

    # Calls on both sides.
    def bm_call(self, addr, fn, *args, words=None):
        """fn on both sides: (the original's answer, the port's, the port's out words)."""
        a_words = (U64 * 12)(*(words if words is not None else [u32(x) for x in args]))
        out = (U64 * 8)()
        a = self.call(FUNCTIONS[fn], ecx=addr, args=args)
        c = self.probe.probe_bm_call(self.o2p[addr], fn, a_words, out)
        return a, c, list(out)

    def compare_mlog(self, what):
        out = (U64 * 4096)()
        n = self.probe.probe_bm_log(out, 4096)
        port = [tuple(out[i:i + 4]) for i in range(0, n, 4)]
        port = [(e[0], self.p2o.get(e[1], e[1]), e[2], e[3]) for e in port]
        orig, self.mlog = self.mlog, []
        if orig != port:
            raise Fail(f'{what}: hitInventoryItem\'s calls: original {orig[:8]}, port {port[:8]}')
        if orig:
            self.counts['items hit'] = self.counts.get('items hit', 0) + len(orig)

    def compare_mech(self, addr, what):
        self.compare_fatals(what)
        self.compare_log(what)
        self.compare_elog(what)
        self.compare_blog(what)
        self.compare_mlog(what)
        self.compare_object(addr, what)
        pilot = self.pilot_of.get(addr)
        if pilot:
            self.compare_pilot(pilot, f'{what}: its pilot')

    def compare_write(self, addr, what):
        """write on both sides: its answer and its file, byte for byte."""
        self.settle_padding(addr)
        self.written.clear()
        self.files += 1
        path = self.folder / f'mech{self.files}.bin'
        # (the port's File takes its name's block from systemHeap and frees it at close: the original's the same)
        heap = self.o.r32(SYSTEM_HEAP)
        name = self.call(HEAP_MALLOC, ecx=heap, args=(len(str(path).encode()) + 1,))
        a = s32(self.call(FUNCTIONS[17], ecx=addr, args=(self.fake_file,)))
        self.call(HEAP_FREE, ecx=heap, args=(name,))
        c = self.probe.probe_bm_write(self.o2p[addr], str(path).encode())
        mine = path.read_bytes()
        path.unlink()
        if a != c or bytes(self.written) != mine:
            k = next((i for i in range(min(len(mine), len(self.written))) if mine[i] != self.written[i]),
                     min(len(mine), len(self.written)))
            raise Fail(f'{what}: write: original {a}, {len(self.written)} bytes; port {c}, {len(mine)} bytes; first '
                       f'difference at {k:#x}: original {bytes(self.written[k:k + 16]).hex()}, port '
                       f'{mine[k:k + 16].hex()}')
        self.counts['written'] = self.counts.get('written', 0) + 1

    def make_mech(self, ident, what, rng):
        self.profiled = {x for x in self.profiled if x in self.kind}
        self.whole = {x for x in self.whole if x in self.kind}
        a = self.create(ident, what)
        if not a:
            return 0
        # (the port's mech takes the probe's stand-ins' vtable: each the real function until turned on)
        self.probe.probe_bm_hit_stand_in(self.o2p[a])
        self.compare_log(what)
        self.compare_elog(what)
        self.elementals.append(a)
        self.mechs.append(a)
        pilot = self.make_pilot(f'{what}: its pilot')
        self.pilot_write_pointer(pilot, 0x64, a, self.o2p[a])
        self.write_pointer(a, 0x124, pilot)
        self.pilot_of[a] = pilot
        team = rng.choice(self.teams)
        x, y, _ = self.bm_call(a, 15, team, words=[self.o2p[team]])
        self.check(f'{what}: setTeam', s32(x), y)
        self.set_mcontrol(a, rng.choice((1, 2, 2, 2, 3, 5)), rng.choice((2, 2, 2, 0xffffffff, 1, 3)), what)
        self.compare_mech(a, f'{what}: setControl')
        self.counts['mechs made'] = self.counts.get('mechs made', 0) + 1
        return a

    def set_mcontrol(self, a, kind, data, what):
        x, y, _ = self.bm_call(a, 3, kind, data)
        self.check(f'{what}: setControl({kind}, {data:#x})', s32(x), y)
        key = f'setControl {kind} {data:#x}: {s32(x)}'
        self.counts[key] = self.counts.get(key, 0) + 1
        control = self.o.r32(a + 0x1c8)
        if control and self.o.r32(control + 8) and self.o.r32(control + 8) not in self.orders:
            self.orders.append(self.o.r32(control + 8))

    # The profiles.
    def random_mprofile(self, rng, name):
        bf = self.by_form
        others_pool = [i for f in (0, 1, 3, 4, 5, 0xb, 0xc, 0xd, 0xe, 0xf, 0x10, 0x11, 0x12, 0x13) for i in
                       bf.get(f, [])]
        if self.free_sensors() > 6:
            others_pool += bf.get(2, [])[:4]
        weapons = [i for f in (6, 7, 8, 9) for i in bf.get(f, [])]
        ammo = bf.get(10, [])
        n_other, n_weapons, n_ammo = rng.choice((0, 1, 3, 8, 13)), rng.choice((0, 1, 2, 4, 6)), \
            rng.choice((0, 0, 1, 2, 4))
        lines = ['[Header]', 'st FileType = "%s"' % rng.choice(('MechProfile',) * 14 + ('GroundVehicleProfile',)),
                 '[General]']
        # (always a Name: with none the original copies its stack's leftovers; FIX (A), docs/mechs.md)
        lines.append('st Name = "%s"' % rng.choice(('COM-A', 'A long mech name here', 'x')))
        if rng.random() < 0.8:
            lines.append('l ChassisBR = %d' % rng.choice((0, 25, 100, 900, -5)))
        lines.append(f'f CurTonnage = {f32(rng.choice((20.0, 35.0, 55.0, 75.0, 100.0, rng.uniform(0, 110))))!r}')
        if rng.random() < 0.8:
            lines.append('l DescIndex = %d' % rng.choice((0, 5, 409, 100, -1)))
        lines += ['l NameIndex = %d' % rng.choice((0, 4, 90)), 'l NameVariant = %d' % rng.choice((0, 1, 2))]
        if rng.random() < 0.5:
            lines.append('l Pilot = %d' % rng.choice((-1, 0, 7, 300)))
        lines += ['st icon = "%s"' % rng.choice(('na.gif', 'mech1.tga', 'x' * 18))]
        if rng.random() < 0.7:
            lines.append('b NotMineYet = %s' % rng.choice(('TRUE', 'FALSE', '1', '0')))
        lines += ['[Engine]', f'f Tonnage = {f32(rng.uniform(-5, 20))!r}', f'ul Rating = {rng.choice((0, 150, 300))}',
                  f'uc MaxRunSpeed = {rng.choice((0, 3, 17, 27, 54, 200))}']
        if rng.random() < 0.6:
            lines.append('[MovementSystem]')
            for key in ('CrashAvoidSelf', 'CrashAvoidPath', 'CrashBlockSelf', 'CrashBlockPath'):
                if rng.random() < 0.7:
                    lines.append(f'l {key} = {rng.choice((0, 1, 2, 7, -3))}')
            if rng.random() < 0.7:
                lines.append(f'f CrashYieldTime = {f32(rng.uniform(0, 5))!r}')
        lines += ['[Armor]', f'uc Type = {rng.choice((0, 1, 3))}', f'f Tonnage = {f32(rng.uniform(0, 12))!r}']
        for block in ('MaxArmorPoints', 'CurArmorPoints'):
            lines.append(f'[{block}]')
            lines += [f'uc {k} = {rng.choice((0, 5, 13, 30, 255))}' for k in PLATES]
        lines += ['[InventoryInfo]', f'uc NumOther = {n_other}', f'uc NumWeapons = {n_weapons}',
                  f'uc NumAmmo = {n_ammo}']
        count = n_other + n_weapons + n_ammo
        # The critical spaces: each item in one space at most (a few in two), the rest empty.
        slots = [(i, j) for i in range(8) for j in range(SPACES[i])]
        rng.shuffle(slots)
        placed = {}
        for item in range(count):
            if rng.random() < 0.9 and slots:
                placed[slots.pop()] = item
            if rng.random() < 0.1 and slots:
                placed[slots.pop()] = item
        locations = []
        for i, block in enumerate(LOCATIONS):
            block_lines = [f'[{block}]', f'uc CASE = {rng.choice((0, 1, 1, 2))}',
                           f'uc CurInternalStructure = {rng.choice((0, 1, 3, 8, 20))}',
                           f'uc HotSpotNumber = {rng.choice((0, 1, 5, 9))}']
            for j in range(SPACES[i]):
                item = placed.get((i, j), 255)
                block_lines.append(f'uc[2] Component:{j} = {item},{rng.choice((0, 0, 0, 1, 2))}')
            locations.append(block_lines)
        items = []
        for i in range(n_other):
            pool = others_pool + (self.ams if rng.random() < 0.2 else [])
            items.append([f'[Item:{i}]', f'uc MasterID = {rng.choice(pool)}'])
        for i in range(n_other, n_other + n_weapons):
            items.append([f'[Item:{i}]', f'uc MasterID = {rng.choice(weapons + self.ams)}',
                          f'uc FacesForward = {rng.choice((0, 1))}'])
        for i in range(n_other + n_weapons, count):
            amount = rng.choice(('l Amount = -1', 'l Amount = 12', 'uc Amount = 7', 'l Amount = 70000', 'l Amount = 0'))
            items.append([f'[Item:{i}]', f'uc MasterID = {rng.choice(ammo)}', amount])
        for block in locations:
            lines += block
        start = len(lines)
        for item in items:
            lines += item
        self.stops[name] = (0, False)
        # A line dropped (the profile fails there or goes on).
        if rng.random() < 0.15:
            k = rng.choice([k for k in range(2, len(lines)) if not lines[k].startswith(('[', 'st Name'))])
            at = start
            for i, item in enumerate(items):
                if at <= k < at + len(item):
                    self.stops[name] = (i, k - at >= 2)
                at += len(item)
            del lines[k]
        self.write_fit(name, lines)
        return name

    def give_mprofile(self, addr, path, what):
        f, pf = self.open_fit(path, what)
        a, c, _ = self.bm_call(addr, 2, f, words=[pf])
        self.check(f'{what}: init(FitIniFile)', s32(a), c)
        self.close_fit(f, pf)
        stop, master_read = self.stops.get(path, (0, False))
        self.settle_items(addr, s32(a) != 0, stop, master_read)
        self.profiled.add(addr)
        if s32(a) == 0:
            self.whole.add(addr)
        self.compare_mech(addr, f'{what}: init(FitIniFile) {s32(a)}')
        self.settle_padding(addr)
        if s32(a) == 0:
            self.compare_write(addr, f'{what}: init(FitIniFile)')
        key = f'profile {s32(a)}' if path in PROFILES else f'profiles {s32(a)}'
        self.counts[key] = self.counts.get(key, 0) + 1
        return s32(a)

    # A random call.
    def random_mfields(self, rng, addr):
        ch, r = [], rng.random
        if r() < 0.3:
            ch.append((0x8a8, bytes([rng.choice((0, 0, 1, 2, 3))])))
        if r() < 0.2:
            ch.append((0x8af, bytes([rng.choice((0, 0, 1, 4))])))
        if r() < 0.3:
            for off in (0x8e0, 0x8e4, 0x8e8):
                ch.append((off, struct.pack('<f', rng.choice((0.0, 0.0, 30.0, -45.0, f32(rng.uniform(-180, 180)))))))
        if r() < 0.3:
            ch.append((0x8a4, struct.pack('<i', rng.choice((0, 25, 100, -7)))))
        if r() < 0.3:
            i, j, k = (f32(rng.uniform(-1, 1)) for _ in range(3))
            ch.append((0xa0, struct.pack('<3f', i, j, k)))
        if r() < 0.2:
            ch.append((0x18, struct.pack('<3f', *(f32(rng.uniform(-3000, 3000)) for _ in range(3)))))
        if ch:
            self.write_fields(addr, ch)
        o, p, c = self.o, self.probe, self.o2p[addr]
        inv = o.r32(addr + 0x114)
        n = sum(self.item_counts(addr))
        if inv and n and r() < 0.3:
            i = rng.randrange(n)
            buf = ctypes.create_string_buffer(0x1c)
            p.probe_el_item(c, i, buf)
            item = bytearray(buf.raw[:0x18])
            struct.pack_into('<i', item, 4, rng.choice((0, 0, 1, 2)))
            o.write(inv + 0x1c * i, bytes(item))
            p.probe_el_set_item(c, i, bytes(item))
        armor = o.r32(addr + 0x10c)
        if armor and r() < 0.3:
            k = rng.randrange(11)
            cur = f32(rng.choice((0.0, 3.0, 20.0, f32(rng.uniform(0, 60)))))
            mx = rng.choice((0, 0, 9, 30, 60))
            o.u32(armor + 8 * k, bits(cur))
            o.write(armor + 8 * k + 4, bytes([mx]))
            p.probe_bm_armor(c, k, cur, mx)
        body = o.r32(addr + 0xf8)
        if body and r() < 0.3:  # (a critical space's second number: damageLoadedComponents hits it)
            i = rng.randrange(8)
            spaces = o.r32(body + 0x14 * i + 8)
            if spaces:
                crit = ctypes.create_string_buffer(8 * 12)
                p.probe_bm_crit(c, i, crit)
                raw = bytearray(crit.raw[:8 * SPACES[i]])
                j = rng.randrange(SPACES[i])
                struct.pack_into('<i', raw, 8 * j + 4, rng.choice((0, 1, 2, -1)))
                o.write(spaces, bytes(raw))
                p.probe_bm_set_crit(c, i, bytes(raw))

    def has_spaces(self, addr):
        """Every body location has its critical spaces (a profile read through its locations): write and
        damageLoadedComponents read them unchecked."""
        body = self.o.r32(addr + 0xf8)
        return bool(body) and all(self.o.r32(body + 0x14 * i + 8) for i in range(8))

    def random_mcall(self, rng, addr, what):
        o = self.o
        fn = rng.choice((3, 4, 4, 5, 6, 6, 7, 7, 7, 8, 9, 10, 11, 12, 13, 14, 14, 16, 17, 17, 18))
        name = NAMES[fn]
        n_other, n_weapons, n_ammo = self.item_counts(addr)
        if fn == 3:
            self.set_mcontrol(addr, rng.choice((1, 2, 3, 3, 4)), rng.choice((1, 2, 0xffffffff, 3)), what)
        elif fn == 7:
            v = o.alloc(12)
            hs = rng.randrange(0, 12)
            self.call(FUNCTIONS[7], ecx=addr, args=(v, hs))
            out = (U64 * 8)()
            self.probe.probe_bm_call(self.o2p[addr], 7, (U64 * 12)(hs), out)
            for k in range(3):
                x, y = fl(o.r32(v + 4 * k)), fl(out[k])
                if not close(x, y):
                    raise Fail(f'{what}: getPositionFromHS({hs}): original {fl(o.r32(v))}, {fl(o.r32(v + 4))}, '
                               f'{fl(o.r32(v + 8))}; port {fl(out[0])}, {fl(out[1])}, {fl(out[2])}')
        elif fn == 8:
            a = self.call(FUNCTIONS[8], ecx=addr)
            c = self.probe.probe_bm_call(self.o2p[addr], 8, (U64 * 12)(), (U64 * 8)())
            self.check(f'{what}: getIfaceName is its description', int(a == o.r32(addr + IFACE_STRING)), c)
        elif fn in (10, 14):
            if fn == 10:
                if not n_weapons or not o.r32(addr + 0x114):
                    return
                args = (rng.randrange(n_other, n_other + n_weapons),)
            else:
                if not o.r32(addr + 0x114) and n_weapons:
                    return
                args = ()
            a, c, out = self.bm_call(addr, fn, *args)
            x, y = f32(float(o.st0())), fl(out[0])
            if not close(x, y):
                raise Fail(f'{what}: {name}: original {x!r}, port {y!r}')
        elif fn == 18:
            v = f32(rng.choice((-1.5, -1.0, -0.3, 0.0, 0.7, 1.0, 1.0000001, 2.0, float('nan'),
                                f32(rng.uniform(-1, 1)))))
            a, c, out = self.bm_call(addr, 18, bits(v))
            x, y = f32(float(o.st0())), fl(out[0])
            if not close(x, y):
                raise Fail(f'{what}: my_acos({v!r}): original {x!r}, port {y!r}')
        elif fn == 17:
            if not self.has_spaces(addr):
                return
            self.compare_write(addr, what)
        else:
            args = ()
            if fn == 4:
                args = (rng.choice((0, 1)),)
            elif fn == 16:
                args = (self.fake_file,)
            elif fn == 6 and not self.has_spaces(addr):
                return
            elif fn == 5 and o.r32(addr + STATUS_WINDOW):
                return
            a, c, _ = self.bm_call(addr, fn, *args)
            if fn in (4, 9, 11, 12, 13, 16):
                self.check(f'{what}: {name}', s32(a) if fn == 4 else a & 0xffffffff, c & 0xffffffff)
        self.counts[name] = self.counts.get(name, 0) + 1
        self.compare_mech(addr, f'{what}: {name}')

    def delete_mech(self, addr, what):
        pilot = self.pilot_of.pop(addr, None)
        if pilot:
            self.pilot_write_pointer(pilot, 0x64, 0, None)
        self.delete(addr)
        self.elementals = [a for a in self.elementals if a != addr]
        self.mechs = [a for a in self.mechs if a != addr]
        self.profiled.discard(addr)
        self.whole.discard(addr)
        self.compare_fatals(what)
        self.compare_elog(what)
        self.compare_mlog(what)
        if pilot:
            self.delete_pilot(pilot, what)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 1500
    start = time.time()
    rng = random.Random(1261)
    t = Mechs(rng)
    o, p = t.o, t.probe
    counts = t.counts
    t.ident_of = {}
    try:
        terrobj_world(t, rng, PACKET_KIND)
        t.make_sides()
        p.probe_bd_hooks()
        t.setup_elementals()
        p.probe_bm_hooks()
        t.compare_all('the sides made')
        t.marine_world(rng)
        t.compare_all('the world made')
        for ident in t.idents[MECH]:
            t.piece_world()
            a = t.make_mech(ident, f'mech {ident}', rng)
            if a:
                t.give_mprofile(a, rng.choice(PROFILES), f'mech {ident}')
                t.delete_mech(a, f'mech {ident}: deleted')
        for path in PROFILES:
            t.piece_world()
            a = t.make_mech(rng.choice(t.idents[MECH]), f'profile {path}', rng)
            if a:
                t.give_mprofile(a, path, f'profile {path}')
                t.delete_mech(a, f'profile {path}: deleted')
        t.compare_heaps('the disc\'s profiles')
        for k in range(80):
            t.piece_world()
            a = t.make_mech(rng.choice(t.idents[MECH]), f'profile {k}', rng)
            if a:
                t.give_mprofile(a, t.random_mprofile(rng, f'bm{k}.fit'), f'profile {k}')
                if rng.random() < 0.7:
                    t.delete_mech(a, f'profile {k}: deleted')
        t.compare_heaps('the test\'s profiles')
        for r in range(rounds):
            live = [a for a in t.mechs if a in t.kind]
            what = f'round {r}'
            if len(live) < 6 or rng.random() < 0.02:
                t.piece_world()
                a = t.make_mech(rng.choice(t.idents[MECH]), f'{what}: new', rng)
                if a:
                    path = rng.choice(PROFILES + (t.random_mprofile(rng, f'r{r}.fit'),) * 2)
                    t.give_mprofile(a, path, f'{what}: new')
                continue
            addr = rng.choice(live)
            if rng.random() < 0.03:
                t.delete_mech(addr, f'{what}: {addr:#x} deleted')
                continue
            if rng.random() < 0.7:
                t.random_mfields(rng, addr)
            t.random_mcall(rng, addr, f'{what}: {addr:#x}')
            if r % 100 == 99:
                t.compare_heaps(f'after {what}')
        # write and damageLoadedComponents with no critical spaces (FIX (A)): the port alone, the original reads
        # address 0 (0x6782be, 0x683028). Zeros in the spaces' place, nothing hit.
        t.piece_world()
        a = t.make_mech(rng.choice(t.idents[MECH]), 'a mech with no profile', rng)
        if a:
            path = t.folder / 'bare.bin'
            if p.probe_bm_write(t.o2p[a], str(path).encode()) != 0:
                raise Fail('a mech with no profile: write failed')
            data = path.read_bytes()
            path.unlink()
            # (BigGameObject's 21 bytes, no interface name, the icon's name, the type's 13 bytes, the head's CASE)
            spaces_at = 21 + len(bytes(o.read(a + 0xc8, 0x24)).split(b'\0')[0]) + 13 + 4
            if data[spaces_at:spaces_at + 8 * SPACES[0]] != bytes(8 * SPACES[0]):
                raise Fail(f'a mech with no profile: write\'s first critical spaces {data[spaces_at:spaces_at + 48].hex()}')
            p.probe_bm_call(t.o2p[a], 6, (U64 * 12)(), (U64 * 8)())
            out = (U64 * 16)()
            if p.probe_bm_log(out, 16):
                raise Fail('a mech with no profile: damageLoadedComponents hit an item')
            counts['port alone: no critical spaces'] = 1
        for a in [a for a in t.mechs if a in t.kind]:
            t.delete_mech(a, f'the end: {a:#x} deleted')
        t.compare_heaps('the end')
        p.probe_bm_unhook()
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
    finish(True, f'PASS: {len(t.idents[MECH])} mech packets, {len(PROFILES)} disc profiles, {rounds} rounds ({fns}); '
                 f'{time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
