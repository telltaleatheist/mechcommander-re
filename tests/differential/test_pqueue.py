"""PriorityQueue (lib\\pqueue.cpp) against the original x86 (docs/heaps.md, Sorting).

    .venv/bin/python tests/differential/test_pqueue.py

Queues of five sizes on a systemHeap, each taking thousands of random inserts, removes (one past empty too),
changes and finds, the keys drawn from a few values so most are ties: after each call the result, the node taken
off, the queue's fields and the heap's whole memory must be the same. Then a queue filled one past its room (insert
writes into the next block, as the original does) and refusing the next; and a key at keyMinimum, on which the
original never returns and the port stops at the top (FIX (bug)).
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from heaps import SYSTEM_HEAP, Heaps, s32  # noqa: E402
from original import finish  # noqa: E402

INIT, INSERT, REMOVE, CHANGE, FIND, DESTROY = 0x006c51b0, 0x006c52a0, 0x006c53b0, 0x006c5410, 0x006c5450, 0x006c5480
U32, I32, P = ctypes.c_uint32, ctypes.c_int32, ctypes.c_void_p
I32P = ctypes.POINTER(I32)
SIGNATURES = {
    'probe_pq_new': ([], P),
    'probe_pq_init': ([P, I32, I32], I32),
    'probe_pq_insert': ([P, I32P], I32),
    'probe_pq_remove': ([P, I32P], None),
    'probe_pq_change': ([P, I32, I32], None),
    'probe_pq_find': ([P, I32], I32),
    'probe_pq_destroy': ([P], None),
    'probe_pq_fields': ([P, I32P], None),
}
HEAP_SIZE = 0x10000
calls = 0


def fail(what):
    finish(False, f'FAIL: {what}')


class Queues:
    def __init__(self):
        t = self.t = Heaps()
        self.o, self.probe = t.o, t.probe
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.node = self.o.alloc(16)

    def heap(self):
        t = self.t
        self.system = t.new_heap()
        _, _, self.address = t.init(self.system, HEAP_SIZE, 'SystemHeap')
        self.o.u32(SYSTEM_HEAP, self.system[0])
        self.probe.probe_set_heaps(self.system[1], None)

    def new(self):
        q = self.o.alloc(16)
        self.o.write(q, bytes(16))
        return q, self.probe.probe_pq_new()

    def check(self, pair, what):
        q, pq = pair
        orig = [s32(self.o.r32(q + 4 * i)) for i in range(4)]
        port = (I32 * 4)()
        self.probe.probe_pq_fields(pq, port)
        if orig != list(port):
            fail(f'{what}: fields (list, max, num, keyMin) original {orig}, port {list(port)}')
        a, b = self.t.memory(self.system, self.address, HEAP_SIZE)
        if a != b:
            at = next(i for i in range(HEAP_SIZE) if a[i] != b[i])
            fail(f'{what}: systemHeap differs at +{at:#x}')

    def call(self, addr, pair, args=()):
        global calls
        calls += 1
        return s32(self.o.call(addr, ecx=pair[0], stack_args=args))

    def init(self, pair, max_items, key_min):
        a = self.call(INIT, pair, (max_items & 0xffffffff, key_min & 0xffffffff))
        b = self.probe.probe_pq_init(pair[1], max_items, key_min)
        if a != b:
            fail(f'init({max_items}, {key_min}): original {a}, port {b}')
        self.check(pair, f'init({max_items}, {key_min})')

    def insert(self, pair, node, what):
        self.o.write(self.node, struct.pack('<4i', *node))
        a = self.call(INSERT, pair, (self.node,))
        b = self.probe.probe_pq_insert(pair[1], (I32 * 4)(*node))
        if a != b:
            fail(f'{what}: insert {node}: original {a}, port {b}')
        return a

    def remove(self, pair, what):
        self.o.write(self.node, bytes(16))
        self.call(REMOVE, pair, (self.node,))
        out = (I32 * 4)()
        self.probe.probe_pq_remove(pair[1], out)
        a = list(struct.unpack('<4i', self.o.read(self.node, 16)))
        if a != list(out):
            fail(f'{what}: remove gave {a} in the original, {list(out)} in the port')


def workout(s, r, max_items, key_min, ops):
    pair = s.new()
    what = f'queue of {max_items} (keyMinimum {key_min})'
    s.init(pair, max_items, key_min)
    q, pq = pair
    next_id = 0
    for i in range(ops):
        num = s32(s.o.r32(q + 8))
        k = r.random()
        wide = r.random() < 0.2
        key = r.randint(key_min + 1, key_min + (100000 if wide else 6))
        if k < 0.45 and num <= max_items:
            s.insert(pair, (key, next_id, r.randint(0, 99), r.randint(0, 99)), f'{what}, op {i}')
            next_id += 1
            step = 'insert'
        elif k < 0.75 and (num > 0 or (num == 0 and r.random() < 0.01)):
            s.remove(pair, f'{what}, op {i}')
            step = 'remove'
        elif k < 0.9 and num > 0:
            index = r.randint(1, num)
            s.call(CHANGE, pair, (index, key & 0xffffffff))
            s.probe.probe_pq_change(pq, index, key)
            step = f'change({index}, {key})'
        else:
            want = r.randint(-2, next_id + 2)
            a = s.call(FIND, pair, (want & 0xffffffff,))
            b = s.probe.probe_pq_find(pq, want)
            if a != b:
                fail(f'{what}, op {i}: find({want}) original {a}, port {b}')
            step = 'find'
        s.check(pair, f'{what}, op {i} ({step})')
    s.call(DESTROY, pair)
    s.probe.probe_pq_destroy(pq)
    s.check(pair, f'{what}, destroy')


def past_the_room(s, r):
    """A queue filled to maxItems + 2, one node past its memory, on a heap with a block just above it."""
    s.heap()
    guard = s.t.call(0x00648020, ecx=s.system[0], args=(64,))
    if s.probe.probe_heap_malloc(s.system[1], 64) != guard:
        fail('the guard block differs')
    pair = s.new()
    s.init(pair, 3, -1)
    taken = []
    for n in range(7):
        taken.append(s.insert(pair, (r.randint(0, 3), n, n, n), f'past the room, insert {n}'))
        s.check(pair, f'past the room, insert {n}')
    if taken != [0, 0, 0, 0, 0, 1, 1]:
        fail(f'past the room: insert gave {taken}, not 5 taken and then refused')


def at_key_minimum(s):
    """The original loops for ever on a key at keyMinimum; the port puts it on top."""
    s.heap()
    pair = s.new()
    s.init(pair, 10, -5)
    for n, key in enumerate((3, 1, 2)):
        s.insert(pair, (key, n, 0, 0), 'key minimum setup')
    s.o.write(s.node, struct.pack('<4i', -5, 99, 0, 0))
    try:
        s.o.call(INSERT, ecx=pair[0], stack_args=(s.node,), count=2_000_000)
        fail('a key at keyMinimum: the original returned; it was expected to loop')
    except RuntimeError:
        pass
    if s.probe.probe_pq_insert(pair[1], (I32 * 4)(-5, 99, 0, 0)) != 0 or s.probe.probe_pq_find(pair[1], 99) != 1:
        fail('a key at keyMinimum: the port did not put it on top')


def main():
    s = Queues()
    r = random.Random(1572)
    queues = 0
    for max_items, key_min, ops in ((1, -1, 300), (2, 0, 400), (7, -1000, 1500), (50, -1, 3000), (300, 5, 3000)):
        s.heap()
        workout(s, r, max_items, key_min, ops)
        queues += 1
    past_the_room(s, r)
    at_key_minimum(s)
    finish(True, f'ok: {queues} queues worked through, one filled past its room, and a key at keyMinimum; {calls} '
                 f'calls with the same results, fields and heap memory')


if __name__ == '__main__':
    main()
