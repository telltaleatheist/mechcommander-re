"""The game's memory pools (HeapManager and UserHeap, lib\\heap.cpp) against the original x86 (docs/heaps.md).

    .venv/bin/python tests/differential/test_heap.py

Heaps of five sizes (a whole page, odd sizes, 64 KB, 1 MB) each take thousands of random mallocs and frees: sizes
from 0 to past the heap, frees in any order, double frees, null and pointers outside the heap. After each call the
result, the heap's fields and its whole memory (the blocks' headers, the free list's links, the fill) must be the
same; every so often totalCoreLeft, coreLeft and walkHeap's listing too. Then a heap filled until malloc fails and
emptied again; damaged headers found by walkHeap (the report through ErrorHandler); createHeap, commitHeap and
decommitHeap's counts; destroy; calloc; textToLong and longToText.
"""
import ctypes
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from heaps import (CALLOC, CORE_LEFT, COMMIT, CREATE, DECOMMIT, DESTROY, FIELD_NAMES, FREE, GET_PTR, HM_DESTROY,  # noqa: E402
                   LAST_ERROR, LONG_TO_TEXT, MALLOC, TEXT_TO_LONG, TOTAL_CORE_LEFT, WALK, Heaps, s32)
from original import finish  # noqa: E402

calls = 0
seen = {'malloc null': 0, 'free 0': 0, 'free merged': 0, 'free relinked': 0, 'listing lines': 0,
        'reports': 0}


def fail(what):
    finish(False, f'FAIL: {what}')


def check_fields(t, pair, what):
    a, b = t.fields(pair)
    if a != b:
        diff = ', '.join(f'{n} {x:#x}/{y:#x}' for n, x, y in zip(FIELD_NAMES, a, b) if x != y)
        fail(f'{what}: fields (original/port) {diff}')


def check_memory(t, pair, address, size, what):
    a, b = t.memory(pair, address, size)
    if a != b:
        at = next(i for i in range(size) if a[i] != b[i])
        fail(f'{what}: heap memory differs at +{at:#x} (original {a[at:at + 16].hex()}, port {b[at:at + 16].hex()})')


def check_walks(t, pair, what):
    global calls
    h, p = pair
    for print_it, skip in ((0, 0), (1, 0), (1, 1)):
        t.call(WALK, ecx=h, args=(print_it, skip, 0))
        t.probe.probe_heap_walk(p, print_it, skip)
        a, b = t.orig_output(), t.port_output()
        if a != b:
            fail(f'{what}: walkHeap({print_it}, {skip}) listing differs:\n{a[:400]}\n---\n{b[:400]}')
        seen['listing lines'] += a.count('block at')
        seen['reports'] += a.count('ERR ')
        calls += 1


def check_reports(t, pair, what, walk=True):
    """totalCoreLeft (not on an empty free list: the original crashes there, nor on a damaged heap before walkHeap
    has marked it), coreLeft, getLastError, and walkHeap's three listings."""
    global calls
    h, p = pair
    if t.o.r32(h + 0x24) != 0:
        a, b = t.call(TOTAL_CORE_LEFT, ecx=h), t.probe.probe_heap_total_core_left(p)
        if a != b:
            fail(f'{what}: totalCoreLeft original {a}, port {b}')
    a, b = t.call(CORE_LEFT, ecx=h), t.probe.probe_heap_core_left(p)
    if a != b:
        fail(f'{what}: coreLeft original {a}, port {b}')
    a, b = s32(t.call(LAST_ERROR, ecx=h)), t.probe.probe_heap_last_error(p)
    if a != b:
        fail(f'{what}: getLastError original {a}, port {b}')
    calls += 3
    if walk:
        check_walks(t, pair, what)


def malloc(t, pair, size):
    global calls
    h, p = pair
    a = t.call(MALLOC, ecx=h, args=(size & 0xffffffff,))
    b = t.probe.probe_heap_malloc(p, size & 0xffffffff)
    calls += 1
    if a != b:
        fail(f'malloc({size:#x}): original {a:#x}, port {b:#x}')
    seen['malloc null'] += a == 0
    return a


def free(t, pair, address):
    global calls
    h, p = pair
    a = s32(t.call(FREE, ecx=h, args=(address,)))
    b = t.probe.probe_heap_free(p, address)
    calls += 1
    a_out, b_out = t.orig_output(), t.port_output()
    if a != b or a_out != b_out:
        fail(f'free({address:#x}): original {a:#x} {a_out!r}, port {b:#x} {b_out!r}')
    seen['free 0' if a == 0 else 'free relinked' if a == t.o.r32(h + 0x24) else 'free merged'] += 1
    return a


def random_size(r, heap_size):
    k = r.random()
    if k < 0.02:
        return 0
    if k < 0.04:
        return r.choice((0xfffffff8, 0xfffffffc, 0xffffffff, heap_size, heap_size * 2))
    if k < 0.5:
        return r.randint(1, 16)
    if k < 0.8:
        return r.randint(17, 256)
    if k < 0.95:
        return r.randint(257, 4096)
    return r.randint(4097, max(4097, heap_size // 4))


def workout(t, r, size, name, ops, every):
    pair = t.new_heap()
    a, b, address = t.init(pair, size, name)
    what = f'heap of {size:#x} ({name})'
    if a != b:
        fail(f'{what}: init original {a:#x}, port {b:#x}')
    check_fields(t, pair, what)
    check_memory(t, pair, address, size, what + ' after init')
    live, freed = [], []
    for i in range(ops):
        k = r.random()
        if k < 0.55 or not live:
            got = malloc(t, pair, random_size(r, size))
            if got:
                live.append(got)
            step = 'malloc'
        elif k < 0.93:
            got = live.pop(r.randrange(len(live)))
            free(t, pair, got)
            freed.append(got)
            step = 'free'
        elif k < 0.96 and freed:
            free(t, pair, r.choice(freed))  # a double free, or a block merged away
            step = 'free again'
        else:
            free(t, pair, r.choice((0, 0x12345678, address - 8, address + size + 0x100)))
            step = 'free outside'
        if i % every == 0 or i == ops - 1:
            check_fields(t, pair, f'{what}, op {i} ({step})')
            check_memory(t, pair, address, size, f'{what}, op {i} ({step})')
        if i % (every * 25) == 0:
            check_reports(t, pair, f'{what}, op {i}')
    # Filled until malloc fails, then emptied in any order.
    for _ in range(4000):
        got = malloc(t, pair, r.randint(1, 600))
        if got:
            live.append(got)
        elif r.random() < 0.2:
            break
    check_fields(t, pair, what + ' full')
    check_memory(t, pair, address, size, what + ' full')
    check_reports(t, pair, what + ' full')
    r.shuffle(live)
    for n, got in enumerate(live):
        free(t, pair, got)
        if n % every == 0:
            check_memory(t, pair, address, size, what + ' emptying')
    check_fields(t, pair, what + ' empty')
    check_memory(t, pair, address, size, what + ' empty')
    check_reports(t, pair, what + ' empty')
    return pair, address


def damage(t, r):
    """A header broken three ways; walkHeap must find it and report it the same."""
    global calls
    for kind in range(3):
        pair = t.new_heap()
        _, _, address = t.init(pair, 0x8000, 'damaged')
        live = [malloc(t, pair, r.randint(1, 300)) for _ in range(40)]
        for got in live[::3]:
            free(t, pair, got)
        h, p = pair
        if kind == 0:  # an allocated block's size
            spot, value = live[10] - 8, t.o.r32(live[10] - 8) + 4
        elif kind == 1:  # an allocated block's link down
            spot, value = live[20] - 4, address
        else:  # a free block's next, pointed at another block
            spot, value = live[3] - 8 + 0xc, live[30] - 8
        t.o.u32(spot, value)
        t.probe.probe_heap_poke(p, spot, value)
        check_walks(t, pair, f'damage {kind}')
        check_reports(t, pair, f'damage {kind}')
        check_fields(t, pair, f'damage {kind}')
        check_reports(t, pair, f'damage {kind}, again')


def manager(t):
    """createHeap, then commitHeap and decommitHeap's counts and results, then HeapManager::destroy."""
    global calls
    for size in (0x1000, 0x1001, 0x2fff, 0x10000):
        pair = t.new_heap()
        h, p = pair
        address = t.next_reserve
        a, b = s32(t.call(CREATE, ecx=h, args=(size,))), t.probe.probe_heap_create(p, address, size)
        if a != b:
            fail(f'createHeap({size:#x}) original {a}, port {b}')
        steps = [('commit', 5), ('commit', 0), ('decommit', 0x1001), ('commit', size + 1), ('commit', 0x1000),
                 ('decommit', 0), ('commit', size), ('decommit', 3), ('commit', 0), ('decommit', 0x2000)]
        for kind, n in steps:
            if kind == 'commit':
                a, b = s32(t.call(COMMIT, ecx=h, args=(n,))), t.probe.probe_heap_commit(p, n)
            else:
                a, b = s32(t.call(DECOMMIT, ecx=h, args=(n,))), t.probe.probe_heap_decommit(p, n)
            if a != b:
                fail(f'{kind}Heap({n:#x}) on {size:#x}: original {a:#x}, port {b:#x}')
            check_fields(t, pair, f'{kind}Heap({n:#x}) on {size:#x}')
            a, b = int(t.call(GET_PTR, ecx=h) != 0), t.probe.probe_heap_has_ptr(p)
            if a != b:
                fail(f'getHeapPtr after {kind}Heap({n:#x}): original {a}, port {b}')
            calls += 3
        t.call(HM_DESTROY, ecx=h)
        t.probe.probe_heapmanager_destroy(p)
        check_fields(t, pair, f'HeapManager::destroy on {size:#x}')
        calls += 2


def text(t):
    global calls
    for s in ('0x0', '0x1A2b', '0xFFFFFFFF', '0x123456789', '0xffffffff0', '0xG1', '0x', 'ab', '0x-1', '0x 1',
              '0x00000010', 'xx7fFfFfFf', '0x\xe9A', '0xabcdefABCDEF0123456789'):
        a = t.call(TEXT_TO_LONG, args=(t.cstr(s),))
        b = t.probe.probe_text_to_long(s.encode('latin-1'))
        calls += 1
        if a != b:
            fail(f'textToLong({s!r}): original {a:#x}, port {b:#x}')
    for num in (0, 1, -1, 0x7fffffff, -0x80000000, 0x1234abcd):
        for length in (0, 8, 9, 100):
            buf = t.o.alloc(16)
            t.o.write(buf, b'\xcc' * 16)
            pbuf = ctypes.create_string_buffer(b'\xcc' * 16, 16)
            a = s32(t.call(LONG_TO_TEXT, args=(buf, num & 0xffffffff, length)))
            b = t.probe.probe_long_to_text(pbuf, num, length)
            calls += 1
            if a != b or t.o.read(buf, 16) != pbuf.raw:
                fail(f'longToText({num}, {length}): original {a} {t.o.read(buf, 16)!r}, port {b} {pbuf.raw!r}')


def main():
    t = Heaps()
    r = random.Random(26)
    heaps = 0
    for size, name, ops, every in ((0x1000, None, 1500, 1), (0x1003, 'SystemHeap', 1500, 1),
                                   (0x4011, 'GuiHeap', 3000, 1), (0x10000, 'ObjectHeap', 4000, 2),
                                   (0x100005, 'logistics', 3000, 40)):
        pair, address = workout(t, r, size, name, ops, every)
        h, p = pair
        a = t.call(CALLOC, ecx=h, args=(16,))
        b = t.probe.probe_heap_calloc(p, 16)
        if a != 0 or b:
            fail(f'calloc: original {a:#x}, port {b}')
        t.call(DESTROY, ecx=h)
        t.probe.probe_heap_destroy(p)
        check_fields(t, pair, f'destroy of {size:#x}')
        heaps += 1
    damage(t, r)
    manager(t)
    text(t)
    finish(True, f'ok: {heaps} heaps worked through, damaged headers, the commit counts and the hex helpers; '
                 f'{calls} calls with the same results, fields and heap memory ('
                 + ', '.join(f'{k} {v}' for k, v in seen.items()) + ')')


if __name__ == '__main__':
    main()
