"""The pilots on both sides (MechWarrior, docs/pilots.md), for the tests that give units real pilots: made in
systemHeap and init'd on both sides, set and compared in the original's layout (0x1e5c bytes, the port's pointers
named in the original's terms), destroyed and let go. What the pilot reaches past its ported parts (orderPowerUp,
TacticalOrder::execute, the unit's radio chunk, the long-range map's calls) is stood in for on the original's side
and logged as the port's hooks log it (tests/probe_warrior.cpp); a single-player game (MPlayer none) with no sound
(useSound 0), so a radio's playMessage answers at once."""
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
    'probe_mw_hooks': ([], None), 'probe_mw_unhook': ([], None),
    'probe_mw_answers': ([I32, I32, ctypes.POINTER(P), I32], None),
    'probe_mw_queue': ([I32, I32, ctypes.c_char_p, ctypes.c_char_p], None), 'probe_mw_radio': ([P, I32], P),
    'probe_mw_order_new': ([], P), 'probe_mw_order_delete': ([P], None), 'probe_mw_order_block': ([P], U32),
    'probe_mw_manager': ([P, I32, I32, P], U64), 'probe_mw_unit': ([I32, P], None),
    'probe_mw_status_window': ([P, I32], None),
    'probe_mw_system_address': ([P], U32), 'probe_mw_long_range': ([PI32], None),
    'probe_mw_cur': ([PU64, PU64], None), 'probe_mw_object_list': ([I32], None), 'probe_mw_kill_skill': ([ctypes.POINTER(F)], None),
}

SIZE = 0x1e5c
NEW, DELETE, INIT, DESTROY = 0x006a17d0, 0x006a17f0, 0x006a1850, 0x006a2450
NUM_WARRIORS, SORT_LIST = 0x007f04e4, 0x007f04ec
LAST_MOVE_CALC_ERR = 0x007f04f0
PILOT_TEAM, PILOT_PATHS = 0x60, 0x1dac  # (team, path[2])
TAC_ORDER_QUEUE, TAC_ORDER_QUEUE_POS, IN_COMBAT = 0x007e4960, 0x007f04f4, 0x007f04e8
MPLAYER, USE_SOUND = 0x007a9e2c, 0x007a5460
PILOT_QUEUE, PILOT_QUEUED, PILOT_LAST_TARGET, PILOT_RADIO = 0xd84, 0xd80, 0x1e28, 0x1e4c
NUM_GLOBALS = 22  # probe_mw_globals' ints
# Stood in for: Mover::addRadioChunk (57), Mover::calcOptimalRange (60: the unit and the target; Mover's weapons,
# not ported), the CRT's __assert (said nothing: the port's goes to stderr). TacticalOrder's execute and status run
# for real on both sides (MC1-100).
ADD_RADIO_CHUNK, CALC_OPTIMAL_RANGE, ASSERT = 0x00687bb0, 0x0068bc40, 0x00761671
# InterfaceObject::ObjectAttacked (theInterface, a part id), MultiPlayer::addPilotKillStat (the unit, its kill class).
OBJECT_ATTACKED, ADD_KILL_STAT = 0x006d0ea0, 0x00605e70
EXECUTE, STATUS, PLAY_MESSAGE = 0x006c6030, 0x006c6b80, 0x00687d20
ORDER_CODE, ORDER_SIZE = 0x18, 0x138  # a TacticalOrder's code; its size
# The log entries whose second word is a pilot or a unit (the rest are numbers).
PILOT_ENTRIES = (57, 62, 63, 64)
# The bytes of an order the orders leave unset (init(origin, code, unitOrder) doesn't write them: the original's stack's
# old bytes): way points 1 to 14 and the run flags after the first (a way path's order, codes 6 and 7, has them),
# the pad at +0x12a, pack's two words.
UNSET_ORDER_BYTES = ((0x30, 0xa8), (0xd9, 0xf), (0x12a, 2), (0x130, 8))


def unset_order_bytes(code):
    """The ranges of an order of that code its maker leaves unset."""
    return UNSET_ORDER_BYTES[2:] if code in (6, 7) else UNSET_ORDER_BYTES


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
        self.pilots_made = []
        p.probe_mw_hooks()
        def stub(addr, entry, pop, answer=None):
            # (self.log looked up at each call: the test swaps in a fresh list after each comparison)
            o.stub_function(addr, lambda o: self.log.append(entry(o)) or (answer(o) if answer else 0), pop)

        stub(CALC_OPTIMAL_RANGE, lambda o: (60, o.ecx, o.arg(0)), 4)
        stub(ADD_RADIO_CHUNK, lambda o: (57, o.ecx, o.arg(1)), 8)
        stub(OBJECT_ATTACKED, lambda o: (61, o.arg(0)), 4)
        stub(ADD_KILL_STAT, lambda o: (62, o.arg(0), o.arg(1)), 8)
        o.stub_function(ASSERT, lambda o: 0, 0)
        o.u32(MPLAYER, 0)
        o.u32(USE_SOUND, 0)
        # The queue from its start and no one fighting, on both sides.
        o.u32(TAC_ORDER_QUEUE_POS, 0)
        o.u32(IN_COMBAT, 0)
        self.set_pilot_globals({8: 0, 9: 0, 18: 0})

    def set_network(self, on, server=0, slots=()):
        """A network game (on) or none: the original's MPlayer a block of the test's (its +0x2e8 the server flag,
        its mover tables from +0x64: the roster's by index, the commanders' from +0xc4, 12 each) or none; the
        port's hooks answer the same. slots: the original's movers from +0x64 (0 none)."""
        o = self.o
        self.network = (on, server, tuple(slots))
        if on:
            if not getattr(self, 'mplayer', 0):
                self.mplayer = o.alloc(0x300)
            o.write(self.mplayer, bytes(0x300))
            o.u32(self.mplayer + 0x2e8, server)
            for i, m in enumerate(slots):
                o.u32(self.mplayer + 0x64 + 4 * i, m)
        o.u32(MPLAYER, self.mplayer if on else 0)
        self.send_answers()

    def send_answers(self):
        on, server, slots = getattr(self, 'network', (0, 0, ()))
        ports = (P * max(len(slots), 1))(*[self.o2p.get(m) or None if m else None for m in slots])
        self.probe.probe_mw_answers(on, server, ports, len(slots))

    def pilot_globals(self):
        g = (I32 * NUM_GLOBALS)()
        self.probe.probe_mw_globals(g)
        return g

    def set_pilot_globals(self, values):
        """The port's globals (probe_mw_globals' order) by index."""
        g = self.pilot_globals()
        for k, v in values.items():
            g[k] = v
        self.probe.probe_mw_set_globals(g)

    def set_queued(self, a, answer, entry=None):
        """The pilot's queue, as peekQueuedTacOrder will find it: none (1: no queue), empty (2), or the entry
        (0x18 bytes: id, point, the packed words) first in it (0), on both sides."""
        o = self.o
        if answer == 1:
            self.pilot_write_pointer(a, PILOT_QUEUE, 0, None)
            return
        q = o.r32(a + PILOT_QUEUE)
        if answer == 0 and q:
            i = (q - TAC_ORDER_QUEUE) // 0x18
            o.write(q, entry)
            self.probe.probe_mw_queue(i, 1, entry, None)
        self.pilot_write(a, PILOT_QUEUED, struct.pack('<i', 1 if answer == 0 else 0))

    def pilots_unhook(self):
        self.probe.probe_mw_unhook()

    def pilot_entry(self, c):
        """A port's log entry in the original's terms, or None when it isn't the pilots'."""
        k, m = c[0], 0xffffffff
        if k in PILOT_ENTRIES:
            return (k, self.name(c[1])) + tuple(x & m for x in c[2:])
        if k == 60:
            return (60, self.name(c[1]), self.name(c[2]))
        if k == 59:
            return (59,)
        if k == 61:
            return (61, c[1] & m)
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

    def carry_unset_order_bytes(self, a):
        """The bytes the original's general and alarm orders hold from its stack (unset_order_bytes) written to the
        port's, after an order is kept (FIX (A): the port's are zeros). Written only when they differ."""
        img, ptrs = self.pilot_image(a)
        changed = False
        for base in (0x46c, 0x6dc):  # tacOrder[0], tacOrder[2]
            code = struct.unpack('<i', self.o.read(a + base + ORDER_CODE, 4))[0]
            for at, n in unset_order_bytes(code):
                data = self.o.read(a + base + at, n)
                if img[base + at:base + at + n] != data:
                    img[base + at:base + at + n] = data
                    changed = True
        if changed:
            self.probe.probe_mw_set(self.o2p[a], bytes(img), ptrs)

    def carry_order_bytes(self, a, base, ranges):
        """The original's bytes at ranges of the order at base (its stack's, kept by the order) written to the
        port's (FIX (A): the port's are zeros), when they differ."""
        img, ptrs = self.pilot_image(a)
        changed = False
        for at, n in ranges:
            data = self.o.read(a + base + at, n)
            if img[base + at:base + at + n] != data:
                img[base + at:base + at + n] = data
                changed = True
        if changed:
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
        g = self.pilot_globals()
        m = 0xffffffff
        self.check(f'{what}: numWarriors, LastMoveCalcErr, TacOrderQueuePos, numWarriorsInCombat',
                   tuple(self.o.r32(x) for x in (NUM_WARRIORS, LAST_MOVE_CALC_ERR, TAC_ORDER_QUEUE_POS, IN_COMBAT)),
                   (g[0] & m, g[1] & m, g[8] & m, g[9] & m))
        n = g[8]
        if 0 < n <= 2000:
            out = ctypes.create_string_buffer(n * 0x18)
            self.probe.probe_mw_queue(0, n, None, out)
            self.check(f'{what}: TacOrderQueue', self.o.read(TAC_ORDER_QUEUE, n * 0x18).hex(), out.raw.hex())

    def delete_pilot(self, a, what):
        """destroy, then the block let go, on both sides."""
        p, c = self.probe, self.o2p[a]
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
        """The pilot's last target (+0x1e28), on both sides."""
        self.pilot_write_pointer(a, PILOT_LAST_TARGET, target, self.o2p.get(target) if target else None)

    def give_radio(self, a):
        """A radio for the pilot (Radio, 0x10 bytes: no .PAK, owned by the pilot, enabled), on both sides."""
        r = self.o.alloc(0x10)
        self.o.write(r, struct.pack('<4I', 0, a, 0, 1))
        self.pair(r, self.probe.probe_mw_radio(self.o2p[a], 1))
        self.o.u32(a + PILOT_RADIO, r)
