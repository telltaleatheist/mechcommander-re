"""The BattleMechs, part 4 (docs/mechs.md "Network games", MC1-129): a mech another machine moves keeps to the path
and the body state its chunks send, and its status, move and critical-hit chunks are built and handled, against the
original x86. BattleMech::netUpdateMovePath, netUpdateMovement, buildStatusChunk, handleStatusChunk, buildMoveChunk,
handleMoveChunk and updateCriticalHitChunks, on test_mechmove.py's world (its walkers, their paths, orders, actors and
pilots, the state each round draws).

    .venv/bin/python tests/differential/test_mechnet.py [rounds]

Each round draws one walker's state as test_mechmove.py does (netUpdateMovePath's rounds as its updateMovePath's,
the rest as its updateMovement's), then the network's: the status chunk's body state (+0x1e4) and the ejected flag
(+0x790); for buildStatusChunk the pilot's last target standing as one of the switch's classes (its part and roster
place drawn); for the move chunks the pilot's two paths' steps on the map's cells, each by the one before (a chunk
packs its cells' moves); for updateCriticalHitChunks the critical-hit chunks of one of the two lists. The chunk
words handled are the ones built before (now and then a bit changed, or random); the status chunk's rounds are in a
network game (MPlayer's roster of the walkers, its size drawn), the others now and then. Then the function on both
sides, compared: the answer, the out words, the whole mech (its status and move chunks byte for byte) with its
actor, pilot, orders and paths, the logs and the Fatal reports. Each chunk built is then handled by another walker
on both sides (the word a machine sends, the one the other gets), and compared again.

Stood in for on both sides, logged and compared in order (MC1-133's): BattleMech::handleCriticalHit (0x0067f080, 81)
and handleEjection (0x0067e6a0, 82); DebugStatusChunk (0x006848a0, 83 to 86) is logged as it is called. Fatal is
counted, not ended, on both sides (a bad target class, a chunk that doesn't round-trip).

Never asked (tests/test_mechmove_bounds.cpp, its mechnet_ tests): no pilot, orders, actor, sound system or dynamics;
a path step past the list; a critical-hit count past its list.
"""
import ctypes
import random
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402

from fastfiles import s32  # noqa: E402
from original import finish  # noqa: E402
from terrain import Fail, bits, f32  # noqa: E402
from test_effects import U64  # noqa: E402
from test_elementals import u32  # noqa: E402
from test_marines import RAND_SEED  # noqa: E402
from test_mechmove import MechMove, s8, f_of  # noqa: E402
from test_mechs import MECH, PACKET_KIND, PROFILES  # noqa: E402
from test_artlry import QUEUE_ADD_NODE  # noqa: E402
from test_mechmove import OBJECT_LIST  # noqa: E402
from test_move import PATH_SIZE  # noqa: E402
from test_teams import FATAL  # noqa: E402
from test_terrobjs import terrobj_world  # noqa: E402
from warrior import MPLAYER, PILOT_PATHS  # noqa: E402

SIGNATURES = {
    'probe_bm_net_hooks': ([], None), 'probe_bm_net_unhook': ([], None), 'probe_bm_roster': ([ctypes.c_int32], None),
    'probe_gn_cell_diagonal': ([ctypes.c_float], None),
}
ORIG = {43: 0x0067a440, 44: 0x0067a990, 45: 0x0067f150, 46: 0x0067f430, 47: 0x0067f540, 48: 0x0067f6f0,
        49: 0x0067f0d0}
NAME = {43: 'netUpdateMovePath', 44: 'netUpdateMovement', 45: 'buildStatusChunk', 46: 'handleStatusChunk',
        47: 'buildMoveChunk', 48: 'handleMoveChunk', 49: 'updateCriticalHitChunks'}
WEIGHTS = [43] * 10 + [44] * 8 + [45] * 6 + [46] * 6 + [47] * 4 + [48] * 4 + [49] * 3
HANDLE_CRITICAL, HANDLE_EJECTION, DEBUG_STATUS = 0x0067f080, 0x0067e6a0, 0x006848a0
STATUS_CHUNK_VT = 0x0077db18
MAP_CELL_DIAGONAL = 0x00807ff4
ROSTER_COUNT = 0x2c  # MPlayer's roster size
# The classes a target of buildStatusChunk stands as (its switch: the parts, the movers, 0x1c, 0x1d, a bad one).
TARGET_CLASSES = (2, 3, 4, 2, 3, 1, 0x10, 0x13, 0x15, 0x19, 0x1b, 0x1e, 0x20, 0x1c, 0x1d, 0x1c, 0x1d, 0x11, 9)
# Each function's basic blocks (a jump's target, its tables' cases, the instruction after a conditional one).
BLOCKS = {
    'netUpdateMovePath': (
        0x67a440, 0x67a474, 0x67a485, 0x67a48c, 0x67a4a8, 0x67a4ac, 0x67a4b4, 0x67a4bf, 0x67a4c6, 0x67a4d9, 0x67a540,
        0x67a548, 0x67a55a, 0x67a57a, 0x67a58f, 0x67a5a3, 0x67a5b5, 0x67a5ed, 0x67a5f5, 0x67a5fe, 0x67a60f, 0x67a61f,
        0x67a633, 0x67a63a, 0x67a64b, 0x67a654, 0x67a664, 0x67a678, 0x67a6a0, 0x67a6a7, 0x67a6b8, 0x67a6bc, 0x67a6c3,
        0x67a6dc, 0x67a6ea, 0x67a6ef, 0x67a6f3, 0x67a6fa, 0x67a6ff, 0x67a704, 0x67a70c, 0x67a711, 0x67a72d, 0x67a732,
        0x67a74c, 0x67a751, 0x67a76b, 0x67a770, 0x67a78a, 0x67a7a4, 0x67a7ad, 0x67a7b2, 0x67a7cc, 0x67a7d5, 0x67a7f1,
        0x67a806, 0x67a81b, 0x67a830, 0x67a84a, 0x67a858, 0x67a86f, 0x67a88a, 0x67a898, 0x67a8ad, 0x67a8b1, 0x67a8b8,
        0x67a8cd, 0x67a8d2, 0x67a8e4, 0x67a8e9, 0x67a903, 0x67a908, 0x67a922, 0x67a93c, 0x67a945, 0x67a94e, 0x67a953,
        0x67a958, 0x67a972, 0x67a97b),
    'netUpdateMovement': (
        0x67a990, 0x67aa06, 0x67aa0a, 0x67aa14, 0x67aa23, 0x67aa34, 0x67aa4e, 0x67aa55, 0x67aa5e, 0x67aa88, 0x67aa91,
        0x67aabb, 0x67aac3, 0x67aaff, 0x67ab04, 0x67ab08, 0x67ab1a, 0x67ab42, 0x67ab44, 0x67ab4e, 0x67ab6b, 0x67ab72,
        0x67ab7a, 0x67ab7f, 0x67ab8f, 0x67abad, 0x67abbd, 0x67abc7, 0x67abda, 0x67abe1, 0x67abf4, 0x67abfb, 0x67ac0b,
        0x67ac15, 0x67ac28, 0x67ac2f, 0x67ac42, 0x67ac45, 0x67ac55, 0x67ac61, 0x67ac6a, 0x67ac73, 0x67ac85, 0x67ac9c,
        0x67acab, 0x67acb6, 0x67acf9, 0x67ad05, 0x67ad2f),
    'buildStatusChunk': (
        0x67f150, 0x67f1a4, 0x67f1a8, 0x67f1ad, 0x67f1b4, 0x67f1c0, 0x67f1cc, 0x67f1d8, 0x67f1e0, 0x67f1e6, 0x67f1f4,
        0x67f1fc, 0x67f23e, 0x67f24b, 0x67f25d, 0x67f26c, 0x67f284, 0x67f2e0, 0x67f320, 0x67f347, 0x67f34a, 0x67f359,
        0x67f3b8, 0x67f3c7),
    'handleStatusChunk': (
        0x67f430, 0x67f480, 0x67f488, 0x67f495, 0x67f49f, 0x67f4a3, 0x67f4a5, 0x67f4a9, 0x67f4b4, 0x67f4ca, 0x67f4d5,
        0x67f4da, 0x67f4df, 0x67f4ea, 0x67f4f4, 0x67f506, 0x67f50d, 0x67f515, 0x67f51d, 0x67f531),
    'buildMoveChunk': (0x67f540, 0x67f591, 0x67f5ec, 0x67f642, 0x67f6b3, 0x67f6cd, 0x67f6de, 0x67f6e8),
    'handleMoveChunk': (0x67f6f0, 0x67f75c, 0x67f763, 0x67f795, 0x67f7aa, 0x67f7b3, 0x67f7b9, 0x67f7e8, 0x67f7ea,
                        0x67f7ec, 0x67f7f5, 0x67f804),
    'updateCriticalHitChunks': (0x67f0d0, 0x67f0e7, 0x67f0f6, 0x67f127, 0x67f13d),
}
# Blocks the rounds don't reach, each with why.
NOT_REACHED = {
    0x67f642: 'MoveChunk::unpack reporting an error on the word buildMoveChunk packed: it has none to report (its step '
              'count is 1 to 4 and its moves 0 to 7 by their bits: the port of 0x006bc710 sets no error then)',
    0x67f75c: 'MoveChunk::unpack reporting an error on a handled word: the same',
}
COVER = {a: f'{name} {a:#x}' for name, addresses in BLOCKS.items() for a in addresses if a not in NOT_REACHED}


class MechNet(MechMove):
    def __init__(self, rng):
        super().__init__(rng)
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o = self.o
        self.words = {45: [0], 47: [0]}
        self.net_reached = {}
        self.on_tblk = False

        def hit(uc, address, size, name):
            self.net_reached[name] = self.net_reached.get(name, 0) + 1
        for address, name in COVER.items():
            o.uc.hook_add(UC_HOOK_CODE, hit, name, begin=address, end=address)

    def net_world(self):
        """The network's stand-ins on both sides."""
        o = self.o

        def log(*entries):
            self.mlog.extend(entries)
        o.stub_function(HANDLE_CRITICAL, lambda o: log((81, o.ecx, o.arg(0), o.arg(1))) or 0, 8)
        o.stub_function(HANDLE_EJECTION, lambda o: log((82, o.ecx, 0, 0)) or 0, 0)

        def debug_status(o):
            for first, chunk in ((83, o.arg(1)), (85, o.arg(2))):
                a1a, a1c = struct.unpack('<HH', o.read(chunk + 0x1a, 4))
                log((first, o.r32(chunk + 4), o.read(chunk + 8, 1)[0], o.r32(chunk + 0xc)),
                    (first + 1, a1a << 16 | a1c, o.r32(chunk + 0x20), o.r32(chunk + 0x24)))
        o.stub_function(DEBUG_STATUS, debug_status)
        self.probe.probe_bm_net_hooks()
        for a in self.walkers:
            if o.r32(a + 0x1e0) != STATUS_CHUNK_VT:
                raise Fail(f'walker {a:#x}: its status chunk\'s vtable is {o.r32(a + 0x1e0):#x} (test bug)')

    # The network game: MPlayer's roster of walkers, its size drawn.
    def net_on(self, rng):
        slots = [rng.choice(self.walkers) for _ in range(24)]
        self.set_network(1, rng.choice((0, 1)), slots)
        n = rng.choice((0, 3, 24, 24, rng.randrange(25), rng.randrange(25)))
        self.o.u32(self.o.r32(MPLAYER) + ROSTER_COUNT, n)
        self.probe.probe_bm_roster(n)
        self.count(f'network game, roster {"full" if n == 24 else "empty" if n == 0 else "part"}')

    def word_for(self, rng, kind):
        w = rng.choice(self.words[kind])
        roll = rng.random()
        if roll < 0.2:
            w = rng.getrandbits(32)
        elif roll < 0.4:
            w ^= 1 << rng.randrange(32)
        if kind == 47:
            # (a cell four in from the map's edge: the three moves a chunk packs stay on it; a cell off it is the
            # pathfinder's bug, MoveChunk::unpack's tables read past)
            col, row = (w >> 12) & 0x3ff, w >> 22
            w = (w & 0xfff) | (4 + col % (3 * self.width - 8)) << 12 | (4 + row % (3 * self.height - 8)) << 22
        return w

    def valid_steps(self, rng, a):
        """The pilot's two paths' steps on the map's cells: the first path's from its current step on, the first by
        the mech's own cell and each next by the one before, the second's from its start, by the first's last."""
        o = self.o
        ports = dict(self.paths[a])
        rec = o.r32(a + 0x3c)
        tr, tc, cr, cc = struct.unpack('<4i', o.read(rec + 4, 16))
        here = (tr * 3 + cr, tc * 3 + cc)
        pilot = self.pilot_of[a]
        first, second = (o.r32(pilot + PILOT_PATHS + 4 * j) for j in range(2))
        if not o.r32(first + 0x1c):  # (getMovePath swaps a finished path out)
            first, second = second, first
        cells = {}
        x, y, z = self.position(a)

        def walk(pa, indexes, start):
            r, c = start
            for i in indexes:
                dr, dc = rng.choice([(u, v) for u in (-1, 0, 1) for v in (-1, 0, 1) if (u, v) != (0, 0)
                                     and 3 <= r + u <= self.height * 3 - 4 and 3 <= c + v <= self.width * 3 - 4])
                r, c = r + dr, c + dc
                cells[pa, i] = (r, c)
                reach = rng.choice((10.0, 100.0, 400.0))
                at = struct.pack('<3f', f32(x + rng.uniform(-reach, reach)), f32(y + rng.uniform(-reach, reach)), z)
                step = struct.pack('<4h', r // 3, c // 3, r % 3, c % 3)
                for off, data in ((0x28, step), (0x40, bytes([rng.randrange(8)])), (0x34, at)):
                    o.write(pa + off + 0x1c * i, data)
                    ctypes.memmove(ports[pa] + off + 0x1c * i, data, len(data))
        cur, total = s32(o.r32(first + 0x20)), s32(o.r32(first + 0x18))
        walk(first, range(max(cur, 0), min(max(cur, 0) + 6, 200)), here)
        walk(second, range(0, 6), cells.get((first, total - 1), here))

    def target(self, rng, a):
        """The pilot's last target: another walker standing as one of buildStatusChunk's classes, its part and roster
        place drawn. Answers what to put back."""
        o = self.o
        t = rng.choice([m for m in self.walkers if m != a])
        saved = (t, bytes(o.read(t + 4, 4)), bytes(o.read(t + 0xc, 4)), bytes(o.read(t + 0x1dc, 4)))
        cls = rng.choice(TARGET_CLASSES)
        part = rng.choice((rng.randrange(32), rng.randrange(0x1000, 0x1000 + 0xc80 * 250),
                           rng.randrange(0x802c8, 0x803c8), rng.randrange(0x7d000, 0x7d000 + 100 * 256)))
        if cls not in (2, 3, 4) and rng.random() < 0.5:  # (a part on its own block's TBlk list: one a word can name)
            out = (ctypes.c_int32 * 2)()
            self.probe.probe_bm_block(self.o2p[t], out)
            part = 0x1000 + out[0] * 0xc80 + rng.randrange(400) * 8 + rng.randrange(8)
            self.on_list(t, out[0])
        self.write_fields(t, [(4, struct.pack('<i', cls)), (0xc, struct.pack('<i', part)),
                              (0x1dc, struct.pack('<i', rng.randrange(32)))])
        self.set_last_target(self.pilot_of[a], t)
        self.count(f'target class {cls:#x}')
        return saved

    def on_list(self, t, block):
        """The walker on its block's TBlk list, both sides (taken off at the round's end)."""
        o, p = self.o, self.probe
        name = f'TBlk{block}'.encode()
        node = o.r32(o.r32(OBJECT_LIST))
        while node and bytes(o.read(node, 8)).rstrip(b'\0') != name:
            node = o.r32(node + 8)
        pn = p.probe_bm_find_list(name)
        if not node or not pn:
            raise Fail(f'no list {name} on one side (test bug)')
        self.listed = (node, pn, [(t, bytes(o.read(t + 4, 4)), bytes(o.read(t + 0x24, 4)))])
        self.call(QUEUE_ADD_NODE, ecx=node, args=(t,))
        p.probe_art_list_add(pn, self.o2p[t])
        self.on_tblk = True
        self.count('target on its TBlk list')

    def criticals(self, rng, a):
        which = rng.choice((0, 1))
        n = rng.choice((0, 1, 2, 3, 6, 0x80) + ((0x100,) if which == 0 else ()))
        counts = [s32(self.o.r32(a + 0x670 + 4 * k)) for k in range(2)]
        counts[which] = n
        self.write_fields(a, [(0x670, struct.pack('<2i', *counts)), (0x678, rng.randbytes(0x100))])
        self.count(f'critical-hit chunks {n}')
        return which

    def fatals_logged(self):
        """Fatal counted, not ended: both sides go on past one."""
        self.fatal_stub = self.o.stubs[FATAL]
        self.o.stubs[FATAL] = (lambda o: self.orig_fatals.append(o.arg(0)), 0)

    def fatals_ended(self):
        self.o.stubs[FATAL] = self.fatal_stub

    def net_call(self, rng, a, fn, what, word=None):
        o, p = self.o, self.probe
        out = (U64 * 8)()
        cells = o.alloc(0x20)
        o.write(cells, bytes(0x20))
        args, v = (), []
        if fn == 43:
            v = [rng.choice((0, 0, rng.randrange(-64, 64))), rng.choice((-1, -1, 0, 100, 50, rng.randrange(-100, 101))),
                 bits(rng.choice((0.0, 12.5, -3.0))), rng.choice((-1, -1, 1, 2, 3, 4, 5, 6, 0, 9)),
                 rng.choice((-1, -1, 2, 35, -100)), rng.choice((35, 35, -100, 20, 100)), rng.choice((100, 100, 60, 20))]
            o.write(cells, struct.pack('<bbxx', v[0], v[1]) + struct.pack('<I4i', *v[2:]))
            args = tuple(cells + k for k in (0, 1, 4, 8, 0xc, 0x10, 0x14))
        elif fn == 46:
            v = [rng.choice((0, 1, -1, 5)), self.word_for(rng, 45) if word is None else word]
            args = tuple(v)
        elif fn == 48:
            v = [self.word_for(rng, 47) if word is None else word]
            args = tuple(v)
        elif fn == 49:
            v = [self.criticals(rng, a)]
            args = tuple(v)
        words = (U64 * 12)(*[u32(x) for x in v])
        self.fatals_logged()
        try:
            ans = self.call(ORIG[fn], ecx=a, args=args)
            c = p.probe_bm_call(self.o2p[a], fn, words, out)
        finally:
            self.fatals_ended()
        if fn != 44:
            self.check(f'{what}: its answer', s32(ans), c)
        if fn == 43:
            raw = bytes(o.read(cells, 0x20))
            got = (s8(raw[0]), s8(raw[1]), f_of(struct.unpack_from('<I', raw, 4)[0])) + struct.unpack_from('<4i', raw, 8)
            port = (s8(out[0]), s8(out[1]), f_of(out[2])) + tuple(s32(u32(out[k])) for k in range(3, 7))
            if got[2] != port[2] and abs(got[2] - port[2]) <= 1e-5 * max(1.0, abs(got[2])):
                port = port[:2] + got[2:3] + port[3:]
                self.count('turn within tolerance')
            self.check(f'{what}: its out words', got, port)
            self.count(f'netUpdateMovePath answers {c}, gesture {port[3]}, newMode {port[4]}')
        if fn == 45:
            self.words[45].append(o.r32(a + 0x208))
        if fn == 47:
            self.words[47].append(o.r32(a + 0x264))
        if fn == 46:
            self.count(f'status word{" built" if v[1] in self.words[45] else ""} handled')
        if fn == 48:
            self.count(f'move word{" built" if v[0] in self.words[47] else ""} handled')

    def draw_net(self, rng, a, fn):
        self.draw(rng, a, 22 if fn == 43 else 26)
        if fn == 43:  # (its legs, and every move mode and goal pair its branches take)
            self.write_fields(a, [(0x8a8, bytes([rng.choice((0, 0, 0, 1, 2, 2, 3))]))])
            pair = rng.choice(((1, 1), (1, 1), (1, 1), (1, 2), (1, 3), (1, 4), (1, 0), (2, 1), (2, 2), (2, 2), (2, 2),
                               (2, 3), (2, 4), (2, 5), (3, 1), (3, 2), (3, 3), (3, 4), (3, 0), (0, 0)))
            self.pilot_write(self.pilot_of[a], 0x1db8, struct.pack('<2i', *pair))
        if fn == 44:  # (the disable, shut down and start up asks, each now and then)
            self.write_fields(a, [(off, struct.pack('<i', 1 if rng.random() < 0.2 else 0))
                                  for off in (0x17c, 0x180, 0x184)])
        self.write_fields(a, [(0x1e4, struct.pack('<i', rng.choice((0, 1, 2, 3, 4, 5)))),
                              (0x790, struct.pack('<i', rng.choice((0, 0, 1))))])
        if fn in (45, 46) or rng.random() < 0.3:
            self.net_on(rng)
        else:
            self.set_network(0)
        if fn in (47, 48):
            self.valid_steps(rng, a)
        if fn == 48:  # (how near a step must be for the walk back along the path to stop at it)
            reach = f32(rng.choice((18.065557, 400.0, 3000.0, 20000.0, 1.0e6)))
            self.o.write(MAP_CELL_DIAGONAL, struct.pack('<f', reach))
            self.probe.probe_gn_cell_diagonal(reach)
        seed = rng.randrange(1 << 32)
        self.o.u32(RAND_SEED, seed)
        self.probe.probe_mr_seed(1, seed)

    def compare_other(self, b, what):
        """Another walker after it handled a chunk: the mech, its pilot and its paths (its orders and actor are
        test_mechmove.py's draw's, which this round did not make)."""
        o = self.o
        self.compare_mech(b, what)
        for k, (pa, pc) in enumerate(self.paths[b]):
            x, y = bytes(o.read(pa, PATH_SIZE)), ctypes.string_at(pc, PATH_SIZE)
            if x != y:
                i = next(i for i in range(PATH_SIZE) if x[i] != y[i]) & ~3
                raise Fail(f'{what}: its path {k} at +{i:#x}: original {x[i:i + 4].hex()}, port {y[i:i + 4].hex()}')

    def round(self, rng, r):
        a = rng.choice(self.walkers)
        fn = rng.choice(WEIGHTS)
        what = f'round {r}: mech {a:#x}: {NAME[fn]}'
        self.count(NAME[fn])
        self.draw_net(rng, a, fn)
        saved = self.target(rng, a) if fn == 45 else None
        try:
            self.compare_state(a, f'{what}: drawn')
            self.net_call(rng, a, fn, what)
            self.compare_state(a, what)
            if fn in (45, 47):  # (the word sent, handled by another walker: the other machine's)
                b = rng.choice([m for m in self.walkers if m != a])
                word = self.o.r32(a + (0x208 if fn == 45 else 0x264))
                self.count(f'{NAME[fn]} handled by another')
                if fn == 47:
                    self.valid_steps(rng, b)
                self.net_call(rng, b, fn + 1, f'{what}: handled by mech {b:#x}', word)
                self.compare_other(b, f'{what}: handled by mech {b:#x}')
        finally:
            if self.on_tblk:
                self.empty_block_list()
                self.on_tblk = False
            if saved:
                t, cls, part, place = saved
                self.write_fields(t, [(4, cls), (0xc, part), (0x1dc, place)])
        self.set_network(0)
        self.compare_pilots(what)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 3000
    start = time.time()
    rng = random.Random(1291)
    t = MechNet(rng)
    o, p = t.o, t.probe
    counts = t.counts
    t.ident_of = {}
    done = 0
    try:
        terrobj_world(t, rng, PACKET_KIND)
        t.make_sides()
        p.probe_bd_hooks()
        t.setup_elementals()
        p.probe_bm_hooks()
        t.compare_all('the sides made')
        t.marine_world(rng)
        t.compare_all('the world made')
        for k in range(8):
            t.piece_world()
            a = t.make_mech(rng.choice(t.idents[MECH]), f'walker {k}', rng)
            if a:
                t.give_mprofile(a, rng.choice(PROFILES), f'walker {k}')
        t.set_network(0)
        t.prepare(rng)
        t.net_world()
        for r in range(rounds):
            t.round(rng, r)
            done += 1
        t.set_network(0)
        p.probe_bm_net_unhook()
        p.probe_bm_world(f32(0.016), 0.0, 5.0, 10.0, 0.0, 0)
        p.probe_bm_jump_unhook()
        p.probe_bm_unhook()
        p.probe_mr_unhook()
        p.probe_el_unhook()
        p.probe_bd_unhook()
        p.probe_to_unhook()
        p.probe_tr_unhook()
        p.probe_fx_unhook()
        t.pilots_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e} (after {done} rounds: {counts})')
    except UcError as e:
        eip = o.uc.reg_read(UC_X86_REG_EIP)
        finish(False, f'FAIL: the original stopped at {eip:#x} ({e}), after {done} rounds: {counts}')
    for (bite, obj), n in t.samples.items():
        counts[f'sample {bite:#x} asked{" by a walker" if obj in t.walkers else ""}'] = n
    fns = ', '.join(f'{k}: {v}' for k, v in sorted(counts.items(), key=str))
    missed = [n for n in COVER.values() if n not in t.net_reached]
    blocks = ', '.join(f'{n} {sum(1 for a in addresses if COVER.get(a) in t.net_reached)}/{len(addresses)}'
                       for n, addresses in BLOCKS.items())
    finish(not missed, f'{"PASS" if not missed else "FAIL: never reached " + str(missed)}: {done} of {rounds} rounds '
                       f'({fns}); blocks reached {blocks}; {time.time() - start:.0f}s')


if __name__ == '__main__':
    main()
