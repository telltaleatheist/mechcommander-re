"""ABL's debugger's lists (abl\\Abldbug's WatchManager and BreakPointManager, MC1-55) against the original x86:
random operations on both sides, each result compared, and after each the managers, their lists and the watched
nodes byte for byte (every ABL global and the three heaps every 25 operations and at the end). docs/abl.md,
"The debugger".

    .venv/bin/python tests/differential/test_abl_debugger.py [sessions]

Each session is test_abl.py's ABLi_init on both sides; then eight symbol nodes in the symbol table heap (each a
kind a watch takes or not), a WatchManager and a BreakPointManager from the stack heap with small lists, so they
fill, and 300 operations: add, remove (a node with no watch, and none), removeAll, setStore and setFetch on and off
with and without a stop, the getters and print; a breakpoint's add, remove, removeAll, isBreakPoint and print on
lines -1 to 9. The original's quirks come up on their own (the watch list's shift that loses the last watch, the
breakpoint list's that smears one, the count taken down for a line or watch not there). One path is left out: a
watch added while the count is below 0 (after removeAll, a lost watch removed), which the original writes before
its list and the port refuses (FIX (A), tests/test_abl_debugger.cpp); there the test does a removeAll instead.
Then destroy and operator delete for both, and ABLi_close.
"""
import ctypes
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import finish  # noqa: E402
from test_abl import I32, U32, Abl, Fail, s32  # noqa: E402

SYM_HEAP = 0x007d6a58
HEAP_MALLOC = 0x00648020  # UserHeap::malloc (thiscall: size)
NODE_SIZE, NODE_INFO, NODE_KEY = 0x4c, 0x14, 0x18
KEYS = (1, 3, 4, 5, 1, 3, 2, 6)  # const, var, valparam, refparam (a watch's), type and module (not)
# op: (the original's function, its arguments, whether it returns something, thiscall). As the probe numbers them.
OPS = {
    0: (0x0061f430, 1, True, False),   # WatchManager::operator new
    1: (0x0061f450, 1, False, False),  # WatchManager::operator delete
    2: (0x0061f470, 1, True, True),    # WatchManager::init
    3: (0x0061f4b0, 0, False, True),   # WatchManager::destroy
    4: (0x0061f4e0, 1, True, True),    # WatchManager::add
    5: (0x0061f570, 1, True, True),    # WatchManager::remove
    6: (0x0061f610, 0, True, True),    # WatchManager::removeAll
    7: (0x0061f650, 3, True, True),    # WatchManager::setStore
    8: (0x0061f6d0, 3, True, True),    # WatchManager::setFetch
    9: (0x0061f750, 1, True, True),    # WatchManager::getStore
    10: (0x0061f770, 1, True, True),   # WatchManager::getFetch
    11: (0x0061f790, 0, False, True),  # WatchManager::print
    20: (0x0061f7a0, 1, True, False),  # BreakPointManager::operator new
    21: (0x0061f7c0, 1, False, False),  # BreakPointManager::operator delete
    22: (0x0061f7e0, 1, True, True),   # BreakPointManager::init
    23: (0x0061f810, 0, False, True),  # BreakPointManager::destroy
    24: (0x0061f840, 1, True, True),   # BreakPointManager::add
    25: (0x0061f8c0, 1, True, True),   # BreakPointManager::remove
    26: (0x0061f910, 0, True, True),   # BreakPointManager::removeAll
    27: (0x0061f920, 1, True, True),   # BreakPointManager::isBreakPoint
    28: (0x0061f960, 0, False, True),  # BreakPointManager::print
}
SIGNATURES = {
    'probe_abl_malloc': ([I32, U32], U32),
    'probe_abl_write': ([U32, ctypes.c_char_p, U32], None),
    'probe_abl_read': ([U32, ctypes.c_char_p, U32], None),
    'probe_abl_debug_list': ([I32, U32, I32, I32, I32], I32),
}
OPERATIONS = 300


class Lists(Abl):
    def __init__(self):
        super().__init__()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res

    def op(self, what, op, manager, *args):
        address, count, returns, thiscall = OPS[op]
        assert len(args) == count
        if thiscall:
            orig = s32(self.call(address, ecx=manager, args=tuple(a & 0xffffffff for a in args)))
            port = self.probe.probe_abl_debug_list(op, manager, *(list(args) + [0] * (3 - count)))
        else:
            orig = s32(self.call(address, args=tuple(a & 0xffffffff for a in args)))
            port = self.probe.probe_abl_debug_list(op, args[0] if op in (1, 21) else 0, args[0], 0, 0)
        if returns:
            self.check(f'{what}: result', orig, port)
        return orig

    def memory(self, what, address, size):
        buf = ctypes.create_string_buffer(size)
        self.probe.probe_abl_read(address, buf, size)
        self.bytes(what, address, self.o.read(address, size), buf.raw)

    def write(self, address, data):
        self.o.write(address, data)
        self.probe.probe_abl_write(address, data, len(data))

    def session(self, number):
        o, p = self.o, self.probe
        rng = random.Random(number)
        self.init()
        heap = o.r32(SYM_HEAP)
        nodes = []
        for k, key in enumerate(KEYS):
            a, c = s32(self.call(HEAP_MALLOC, ecx=heap, args=(NODE_SIZE,))), s32(p.probe_abl_malloc(0, NODE_SIZE))
            self.check(f'session {number}: node {k}', a, c)
            node = bytearray(NODE_SIZE)
            node[NODE_KEY:NODE_KEY + 4] = key.to_bytes(4, 'little')
            self.write(a, bytes(node))
            nodes.append(a)
        max_watches, max_breaks = rng.choice((1, 3, 4, 6)), rng.choice((1, 3, 5))
        wm = self.op(f'session {number}: WatchManager new', 0, 0, 0xc)
        bpm = self.op(f'session {number}: BreakPointManager new', 20, 0, 0xc)
        self.op(f'session {number}: WatchManager init', 2, wm, max_watches)
        self.op(f'session {number}: BreakPointManager init', 22, bpm, max_breaks)
        watches = o.r32(wm + 8)
        lists = o.r32(bpm + 8)

        def check_all(what):
            self.memory(f'{what}: the WatchManager', wm, 0xc)
            self.memory(f'{what}: the BreakPointManager', bpm, 0xc)
            self.memory(f'{what}: the watches', watches, max_watches * 0x14)
            self.memory(f'{what}: the breakpoints', lists, max_breaks * 4)
            for k, node in enumerate(nodes):
                self.memory(f'{what}: node {k}', node, NODE_SIZE)

        stats = {'shifted': 0, 'below zero': 0, 'avoided': 0}
        for i in range(OPERATIONS):
            what = f'session {number}, operation {i}'
            count = s32(o.r32(wm + 4))
            node = rng.choice(nodes)
            info, key = o.r32(node + NODE_INFO), o.r32(node + NODE_KEY)
            adds = info == 0 and key in (1, 3, 4, 5)
            r = rng.random()
            if r < 0.5:
                kind = rng.choice(('add', 'remove', 'remove', 'removeAll', 'store', 'fetch', 'get', 'print'))
                state, stop = rng.randint(0, 1), rng.randint(0, 1)
                if count < 0 and adds and (kind == 'add' or (kind in ('store', 'fetch') and state)):
                    stats['avoided'] += 1
                    kind = 'removeAll'  # (the guarded path: FIX (A))
                if kind == 'add':
                    self.op(f'{what}: add', 4, wm, node)
                elif kind == 'remove':
                    target = 0 if rng.random() < 0.1 else node
                    if target and info and count > 1 and info != watches + 0x14 * (count - 1):
                        stats['shifted'] += 1
                    self.op(f'{what}: remove', 5, wm, target)
                elif kind == 'removeAll':
                    self.op(f'{what}: removeAll', 6, wm)
                elif kind == 'store':
                    self.op(f'{what}: setStore({state}, {stop})', 7, wm, node, state, stop)
                elif kind == 'fetch':
                    self.op(f'{what}: setFetch({state}, {stop})', 8, wm, node, state, stop)
                elif kind == 'get':
                    self.op(f'{what}: getStore', 9, wm, node)
                    self.op(f'{what}: getFetch', 10, wm, node)
                else:
                    self.op(f'{what}: print', 11, wm)
            else:
                kind = rng.choice(('add', 'add', 'remove', 'removeAll', 'is', 'print'))
                line = rng.randint(-1, 9)
                if kind == 'add':
                    self.op(f'{what}: add breakpoint {line}', 24, bpm, line)
                elif kind == 'remove':
                    self.op(f'{what}: remove breakpoint {line}', 25, bpm, line)
                elif kind == 'removeAll':
                    self.op(f'{what}: removeAll breakpoints', 26, bpm)
                elif kind == 'is':
                    self.op(f'{what}: isBreakPoint {line}', 27, bpm, line)
                else:
                    self.op(f'{what}: print breakpoints', 28, bpm)
            if s32(o.r32(wm + 4)) < 0 or s32(o.r32(bpm + 4)) < 0:
                stats['below zero'] += 1
            check_all(what)
            if i % 25 == 24:
                self.compare(what)
        self.op(f'session {number}: WatchManager destroy', 3, wm)
        self.op(f'session {number}: WatchManager delete', 1, 0, wm)
        self.op(f'session {number}: BreakPointManager destroy', 23, bpm)
        self.op(f'session {number}: BreakPointManager delete', 21, 0, bpm)
        self.compare(f'session {number}: after the managers are gone')
        self.close()
        return stats


def main():
    sessions = int(sys.argv[1]) if len(sys.argv) > 1 else 8
    t = Lists()
    totals = {}
    try:
        for n in range(sessions):
            for k, v in t.session(n).items():
                totals[k] = totals.get(k, 0) + v
    except Fail as e:
        finish(False, f'FAIL: {e}')
    if not totals.get('shifted') or not totals.get('below zero'):
        finish(False, f'FAIL: the quirks weren\'t reached: {totals}')
    finish(True, f'ok: {sessions} sessions of {OPERATIONS} operations on the watch and breakpoint lists, each '
                 f'compared (shifting removals {totals["shifted"]}, operations with a count below 0 '
                 f'{totals["below zero"]}, guarded adds turned to removeAll {totals["avoided"]})')


if __name__ == '__main__':
    main()
