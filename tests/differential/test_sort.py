"""The sorting: the C library's qsort (0x00761a7b) and SortList (object\\sortlist.cpp) against the original x86
(docs/heaps.md, Sorting).

    .venv/bin/python tests/differential/test_sort.py

qsort on every length from 0 to 40 and longer lists, items of 4, 8, 12 and 16 bytes, keys with many ties (so the
order equal items end in shows), all equal, sorted, reversed and random: the sorted bytes and every comparison it
made, in order, must be the same. The comparison on the original's side is a little x86 routine, recorded by a hook.
The same over floats with ties, both zeros, infinities, NaNs and clear()'s values, by the exe's own
ascendingCompare and descendingCompare. Then SortList's init, clear, sort and destroy on the two heaps: the lists and
both heaps' memory the same.
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_ESP

sys.path.insert(0, str(Path(__file__).parent))
from heaps import OBJECT_CACHE, SYSTEM_HEAP, Heaps  # noqa: E402
from original import finish  # noqa: E402

QSORT = 0x00761a7b
DESCENDING, ASCENDING = 0x006b4e20, 0x006b4e60
SL_INIT, SL_CLEAR, SL_SORT, SL_DESTROY = 0x006b4d90, 0x006b4dd0, 0x006b4ea0, 0x006b4ee0
# int compare(const void* a, const void* b): the signed 32-bit keys at a and b, -1, 0 or 1.
INT_COMPARE = bytes.fromhex('8b442404' '8b4c2408' '8b00' '8b09' '39c8' '7c05' '7f07' '31c0' 'c3' '83c8ff' 'c3'
                            'b801000000' 'c3')

U32, I32, P = ctypes.c_uint32, ctypes.c_int32, ctypes.c_void_p
SIGNATURES = {
    'probe_qsort': ([ctypes.c_char_p, U32, U32, ctypes.c_int], U32),
    'probe_qsort_calls': ([ctypes.POINTER(I32)], None),
    'probe_sortlist_new': ([], P),
    'probe_sortlist_init': ([P, I32], I32),
    'probe_sortlist_clear': ([P, I32], None),
    'probe_sortlist_sort': ([P, I32], None),
    'probe_sortlist_destroy': ([P], None),
    'probe_sortlist_list': ([P], U32),
    'probe_sortlist_size': ([P], I32),
}

calls = 0


def fail(what):
    finish(False, f'FAIL: {what}')


class Sorts:
    def __init__(self):
        self.t = Heaps()
        self.o, self.probe = self.t.o, self.t.probe
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.int_compare = self.o.code(INT_COMPARE)
        self.recorded = []
        self.base, self.width = 0, 1
        for addr in (self.int_compare, ASCENDING, DESCENDING):
            self.o.uc.hook_add(UC_HOOK_CODE, self.record, begin=addr, end=addr)

    def record(self, uc, address, size, user_data):
        esp = self.o.uc.reg_read(UC_X86_REG_ESP)
        a, b = self.o.r32(esp + 4), self.o.r32(esp + 8)
        self.recorded += [(a - self.base) // self.width, (b - self.base) // self.width]

    def port_calls(self, n):
        out = (I32 * (2 * n))()
        self.probe.probe_qsort_calls(out)
        return list(out)

    def qsort(self, data, width, kind, what):
        """Both sides' qsort on the same bytes; kind 0 the int compare, 1 ascending, 2 descending."""
        global calls
        o = self.o
        n = len(data) // width
        mark = o.heap_next
        base = o.alloc(len(data) + 16)
        o.write(base, data + bytes(16))
        self.base, self.width, self.recorded = base, width, []
        comp = (self.int_compare, ASCENDING, DESCENDING)[kind]
        o.call(QSORT, stack_args=(base, n, width, comp))
        pbuf = ctypes.create_string_buffer(data + bytes(16), len(data) + 16)
        m = self.probe.probe_qsort(pbuf, n, width, kind)
        calls += 2
        orig = o.read(base, len(data))
        o.heap_next = mark
        if orig != pbuf.raw[:len(data)]:
            at = next(i for i in range(len(data)) if orig[i] != pbuf.raw[i]) // width
            fail(f'{what}: sorted items differ from item {at}')
        if self.recorded != self.port_calls(m):
            fail(f'{what}: the comparisons differ: original made {len(self.recorded) // 2}, port {m}')
        return m


def key_lists(r, n):
    yield 'equal', [7] * n
    yield 'sorted', list(range(n))
    yield 'reversed', list(range(n, 0, -1))
    yield 'two keys', [r.randint(0, 1) for _ in range(n)]
    yield 'few keys', [r.randint(-2, 2) for _ in range(n)]
    yield 'random', [r.randint(-2 ** 31, 2 ** 31 - 1) for _ in range(n)]
    yield 'organ pipe', [min(i, n - i) for i in range(n)]
    yield 'nearly sorted', sorted(r.randint(0, n) for _ in range(n))[::-1][:2] + list(range(n - 2))


def floats(r, n):
    special = [0.0, -0.0, float('inf'), float('-inf'), float('nan'), 3.4e38, -3.4e38, 1.0, 1.0, 2.5]
    yield 'float ties', [float(r.randint(0, 3)) for _ in range(n)]
    yield 'float specials', [r.choice(special) for _ in range(n)]
    yield 'float random', [r.uniform(-1e6, 1e6) for _ in range(n)]
    yield 'float halves', [r.randint(-4, 4) / 2 for _ in range(n)]


def items(keys, width, fmt='<i'):
    out = bytearray()
    for i, k in enumerate(keys):
        item = struct.pack(fmt, k) + struct.pack('<I', i) * 3
        out += item[:width]
    return bytes(out)


def sortlist(s, r):
    """SortList on the two heaps: init, clear both ways, values written, sort both ways, destroy."""
    global calls
    t, o = s.t, s.o
    system, objects = t.new_heap(), t.new_heap()
    _, _, sys_addr = t.init(system, 0x8000, 'SystemHeap')
    _, _, obj_addr = t.init(objects, 0x8000, 'ObjectTypeHeap')
    o.u32(SYSTEM_HEAP, system[0])
    o.u32(OBJECT_CACHE, objects[0])
    s.probe.probe_set_heaps(system[1], objects[1])
    lists = 0
    for size in (1, 2, 9, 30, 200, 600):
        sl = o.alloc(8)
        psl = s.probe.probe_sortlist_new()
        a, b = o.call(SL_INIT, ecx=sl, stack_args=(size,)), s.probe.probe_sortlist_init(psl, size)
        if a != b or o.r32(sl) != s.probe.probe_sortlist_list(psl) or o.r32(sl + 4) != s.probe.probe_sortlist_size(psl):
            fail(f'SortList::init({size}): original {a} at {o.r32(sl):#x}, port {b} at '
                 f'{s.probe.probe_sortlist_list(psl):#x}')
        address = o.r32(sl)
        for set_to_min in (0, 1):
            for descending in (0, 1):
                o.call(SL_CLEAR, ecx=sl, stack_args=(set_to_min,))
                s.probe.probe_sortlist_clear(psl, set_to_min)
                for name, values in floats(r, r.randint(0, size)):
                    for i, v in enumerate(values):
                        packed = struct.pack('<f', v)
                        o.write(address + 8 * i, packed)
                        ctypes.memmove(s.probe.probe_heap_memory(objects[1]) + (address - obj_addr) + 8 * i, packed, 4)
                    o.call(SL_SORT, ecx=sl, stack_args=(descending,))
                    s.probe.probe_sortlist_sort(psl, descending)
                    calls += 4
                    a, b = t.memory(objects, obj_addr, 0x8000)
                    if a != b:
                        fail(f'SortList({size}) {name}, clear({set_to_min}), sort({descending}): the list differs')
                    lists += 1
        o.call(SL_DESTROY, ecx=sl)
        s.probe.probe_sortlist_destroy(psl)
        for pair, addr, name in ((system, sys_addr, 'systemHeap'), (objects, obj_addr, 'objectCache')):
            a, b = t.memory(pair, addr, 0x8000)
            if a != b:
                fail(f'SortList::destroy({size}): {name} differs')
        if o.r32(sl) != 0 or s.probe.probe_sortlist_list(psl) != 0:
            fail(f'SortList::destroy({size}): the list is still set')
    return lists


def main():
    s = Sorts()
    r = random.Random(1999)
    sorts = comparisons = 0
    lengths = list(range(0, 41)) + [50, 64, 100, 257, 1000, 3000]
    for n in lengths:
        for width in (4, 8, 12, 16):
            if n > 300 and width != 8:
                continue
            for name, keys in key_lists(r, n):
                comparisons += s.qsort(items(keys, width), width, 0, f'qsort of {n} x {width} bytes, {name}')
                sorts += 1
        for name, values in floats(r, n):
            for kind in (1, 2):
                comparisons += s.qsort(items(values, 8, '<f'), 8, kind,
                                       f'qsort of {n} floats, {name}, {("ascending", "descending")[kind - 1]}')
                sorts += 1
    lists = sortlist(s, r)
    finish(True, f'ok: {sorts} sorts with the same result and the same {comparisons} comparisons in the same order; '
                 f'{lists} SortList sorts on the heaps, with init, clear and destroy')


if __name__ == '__main__':
    main()
