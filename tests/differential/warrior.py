"""The pilots on both sides (MechWarrior, docs/pilots.md), for the tests that give units real pilots: made in
systemHeap and init'd on both sides, set and compared in the original's layout (0x1e5c bytes, the port's pointers
named in the original's terms), destroyed and let go. The pilot's parts 2 and 3 (its orders, alarms, the radio) and
the long-range map's calls (MC1-72's) are stood in for on the original's side and logged as the port's hooks log
them (tests/probe_warrior.cpp)."""
import ctypes
import struct

from terrain import Fail

I32, U32, U64, F, P = ctypes.c_int32, ctypes.c_uint32, ctypes.c_uint64, ctypes.c_float, ctypes.c_void_p
PU64, PI32 = ctypes.POINTER(U64), ctypes.POINTER(I32)

SIGNATURES = {
    'probe_mw_new': ([], P), 'probe_mw_delete': ([P], None), 'probe_mw_block': ([P], U32),
    'probe_mw_size': ([], I32), 'probe_mw_layout': ([PI32, PI32, PI32], I32),
    'probe_mw_set': ([P, ctypes.c_char_p, PU64], None), 'probe_mw_get': ([P, ctypes.c_char_p, PU64], None),
    'probe_mw_call': ([P, I32, PU64, PU64], None), 'probe_mw_order': ([P, I32, I32, PU64, PU64], None),
    'probe_mw_vector_offset': ([ctypes.POINTER(F), ctypes.POINTER(F), I32, ctypes.POINTER(F)], None),
    'probe_mw_globals': ([PI32], None), 'probe_mw_set_globals': ([PI32], None),
    'probe_mw_sort_list': ([], P), 'probe_mw_set_sort_list': ([P], None),
    'probe_mw_hooks': ([], None), 'probe_mw_unhook': ([], None), 'probe_mw_last_target': ([P, P], None),
    'probe_mw_queued': ([P, I32, I32, F, F, F], None), 'probe_mw_manager': ([P, I32, I32, P], U64), 'probe_mw_route': ([ctypes.c_char_p, I32, I32], None),
    'probe_mw_areas': ([PI32, PI32, I32], None), 'probe_mw_doors': ([PI32, I32], None),
    'probe_mw_door_point': ([F, F, F], None), 'probe_mw_step_path': ([I32, F, F, F, I32, I32], None),
    'probe_mw_system_address': ([P], U32), 'probe_mw_long_range': ([PI32], None),
}

SIZE = 0x1e5c
NEW, DELETE, INIT, DESTROY = 0x006a17d0, 0x006a17f0, 0x006a1850, 0x006a2450
NUM_WARRIORS, SORT_LIST = 0x007f04e4, 0x007f04ec
LAST_MOVE_CALC_ERR = 0x007f04f0
PILOT_TEAM, PILOT_PATHS = 0x60, 0x1dac  # (team, path[2])
# Parts 2 and 3, stood in for: (address, log id, the bytes its arguments take).
ORDER_POWER_UP, CLEAR_TAC_ORDER, HANDLE_ALARM, TRIGGER_ALARM = 0x006a9610, 0x006a66e0, 0x006a7310, 0x006a72c0
ENABLE_QUEUE, CLEAR_ALARM, CALC_RANK, ATTACK_INIT = 0x006a25a0, 0x006a7440, 0x006ab190, 0x006a2250
GET_LAST_TARGET, PEEK_QUEUED, SET_ALARM_ORDER, RADIO = 0x006a3180, 0x006a27f0, 0x006a7160, 0x006a2280
ORDER_CODE, ORDER_WAY_POINTS, ORDER_SIZE = 0x18, 0x24, 0x138  # a TacticalOrder's code, way points; its size
# The log entries whose second word is a pilot (the rest are numbers).
PILOT_ENTRIES = (29, 31, 33, 50, 51, 52, 53, 54, 55, 56, 57)


class Pilots:
    """Mixed into a test with o (the original), probe, call, pair, p2o, o2p and a log."""

    def pilots_setup(self):
        o, p = self.o, self.probe
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        n = 64
        offs, lens, ptrs = (I32 * n)(), (I32 * n)(), (I32 * n)()
        count = p.probe_mw_layout(offs, lens, ptrs)
        self.pilot_runs = [(offs[i], lens[i], ptrs[i]) for i in range(count)]
        self.pilot_ptrs = [off for off, _, ptr in self.pilot_runs if ptr]
        self.pilots_made, self.last_targets, self.queued = [], {}, {}
        p.probe_mw_hooks()
        def stub(addr, entry, pop, answer=None):
            # (self.log looked up at each call: the test swaps in a fresh list after each comparison)
            o.stub_function(addr, lambda o: self.log.append(entry(o)) or (answer(o) if answer else 0), pop)

        stub(ORDER_POWER_UP, lambda o: (29, o.ecx), 8)
        stub(CLEAR_TAC_ORDER, lambda o: (31, o.ecx, o.arg(0), o.arg(1)), 8)
        stub(HANDLE_ALARM, lambda o: (33, o.ecx, o.arg(0), o.arg(1)), 8)
        stub(TRIGGER_ALARM, lambda o: (50, o.ecx, o.arg(0), o.arg(1)), 8)
        stub(ENABLE_QUEUE, lambda o: (51, o.ecx), 0)
        stub(CLEAR_ALARM, lambda o: (52, o.ecx, o.arg(0)), 4)
        stub(CALC_RANK, lambda o: (53, o.ecx), 0)
        stub(ATTACK_INIT, lambda o: (54, (o.ecx - 0x1dd4) & 0xffffffff), 0)  # (called on the pilot's +0x1dd4)
        o.stub_function(GET_LAST_TARGET, lambda o: self.last_targets.get(o.ecx, 0), 0)
        stub(PEEK_QUEUED, lambda o: (55, o.ecx), 4, self.peek_queued)
        # (the order by value, 0x138 bytes on the stack, then the priority; its destroy does nothing)
        stub(SET_ALARM_ORDER, lambda o: (56, o.ecx, o.arg(ORDER_CODE // 4), o.arg(ORDER_SIZE // 4)), ORDER_SIZE + 4)
        stub(RADIO, lambda o: (57, o.ecx, o.arg(0), o.arg(1)), 8)

    def peek_queued(self, o):
        # (answer, code, point): when one is queued (0), the order handed in gets its code and first way point
        answer, code, point = self.queued.get(o.ecx, (1, 0, (0.0, 0.0, 0.0)))
        if answer == 0:
            o.u32(o.arg(0) + ORDER_CODE, code & 0xffffffff)
            o.write(o.arg(0) + ORDER_WAY_POINTS, struct.pack('<3f', *point))
        return answer

    def set_queued(self, a, answer, code=0, point=(0.0, 0.0, 0.0)):
        self.queued[a] = (answer, code, point)
        self.probe.probe_mw_queued(self.o2p[a], answer, code, *point)

    def pilots_unhook(self):
        self.probe.probe_mw_unhook()

    def pilot_entry(self, c):
        """A port's log entry in the original's terms, or None when it isn't the pilots'."""
        k, m = c[0], 0xffffffff
        if k in PILOT_ENTRIES:
            return (k, self.name(c[1])) + tuple(x & m for x in c[2:])
        if k in (58, 59):
            return tuple(x & m for x in c)
        if k == 60:
            return (60, self.name(c[1]), self.pilot_pointer(c[2])) + tuple(x & m for x in c[3:])
        return None

    def pilot_pointer(self, v):
        """A port's pointer from the pilot in the original's terms: a paired object, else systemHeap's block."""
        if v == 0:
            return 0
        if v in self.p2o:
            return self.p2o[v]
        a = self.probe.probe_mw_system_address(v)
        return a if a else ('?', hex(v))

    def make_pilot(self, what):
        """A pilot made and init'd on both sides: its address (paired with the port's)."""
        o, p = self.o, self.probe
        a = self.call(NEW, args=(SIZE,)) & 0xffffffff
        c = p.probe_mw_new()
        self.check(f'{what}: the pilot\'s block', a, p.probe_mw_block(c) if c else 0)
        if a == 0:
            raise Fail(f'{what}: systemHeap is full')
        self.pair(a, c)
        self.pilots_made.append(a)
        # init leaves some fields as the heap had them (+0x1c, the paint scheme, which init(file) sets): the
        # original's block zeroed first, as the port's object starts.
        o.write(a, bytes(SIZE))
        self.call(INIT, ecx=a)
        p.probe_mw_call(c, 1, (U64 * 8)(), (U64 * 4)())
        return a

    def pilot_image(self, a):
        img = ctypes.create_string_buffer(SIZE)
        ptrs = (U64 * 32)()
        self.probe.probe_mw_get(self.o2p[a], img, ptrs)
        return bytearray(img.raw), ptrs

    def pilot_write(self, a, off, data):
        """Bytes of the pilot's plain data (not a pointer) written on both sides."""
        img, ptrs = self.pilot_image(a)
        img[off:off + len(data)] = data
        self.o.write(a + off, bytes(data))
        self.probe.probe_mw_set(self.o2p[a], bytes(img), ptrs)

    def pilot_write_pointer(self, a, off, orig, port):
        img, ptrs = self.pilot_image(a)
        ptrs[self.pilot_ptrs.index(off)] = port or 0
        self.o.u32(a + off, orig)
        self.probe.probe_mw_set(self.o2p[a], bytes(img), ptrs)

    def compare_pilot(self, a, what, floats=()):
        """Every field: pointers by what they name, the floats at `floats` (offsets) within a tolerance."""
        o = self.o
        orig = o.read(a, SIZE)
        img, ptrs = self.pilot_image(a)
        k = 0
        for off, size, ptr in self.pilot_runs:
            if ptr:
                x, y = o.r32(a + off), self.pilot_pointer(ptrs[k])
                k += 1
                if x != y:
                    raise Fail(f'{what}: pilot {a:#x} +{off:#x}: original {x:#x}, port names {y}')
                continue
            if orig[off:off + size] == img[off:off + size]:
                continue
            for j in range(off, off + size):
                if orig[j] == img[j]:
                    continue
                f = j - (j - off) % 4
                if f in floats:
                    x, y = struct.unpack_from('<f', orig, f)[0], struct.unpack_from('<f', img, f)[0]
                    if abs(x - y) <= 1e-4 * max(1.0, abs(x)):
                        continue
                raise Fail(f'{what}: pilot {a:#x} +{j:#x}: original {orig[f:f + 4].hex()}, port '
                           f'{bytes(img[f:f + 4]).hex()}')

    def compare_pilots(self, what):
        for a in self.pilots_made:
            self.compare_pilot(a, what)
        out = (I32 * 8)()
        self.probe.probe_mw_globals(out)
        self.check(f'{what}: numWarriors, LastMoveCalcErr', (self.o.r32(NUM_WARRIORS), self.o.r32(LAST_MOVE_CALC_ERR)),
                   (out[0] & 0xffffffff, out[1] & 0xffffffff))

    def delete_pilot(self, a, what):
        """destroy, then the block let go, on both sides."""
        p, c = self.probe, self.o2p[a]
        if self.queued.pop(a, None):
            p.probe_mw_queued(c, 1, 0, 0.0, 0.0, 0.0)  # (none: the next pilot made here starts with none)
        self.call(DESTROY, ecx=a)
        p.probe_mw_call(c, 3, (U64 * 8)(), (U64 * 4)())
        self.compare_pilot(a, f'{what}: destroyed')
        self.call(DELETE, args=(a,))
        p.probe_mw_delete(c)
        self.pilots_made.remove(a)
        del self.p2o[c], self.o2p[a]

    def pilot_block(self, a):
        """The pilot's whole block in systemHeap (address, size): the port keeps its pilot beside it."""
        return a, (self.o.r32(a - 8) & ~3) - 8

    def set_last_target(self, a, target):
        self.last_targets[a] = target
        self.probe.probe_mw_last_target(self.o2p[a], self.o2p.get(target) if target else None)
