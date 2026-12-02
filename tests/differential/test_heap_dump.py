"""The heap dump (HeapList::dumpLog and getStringFromMap, lib\\heap.cpp: never called, preserved) against the original
x86 (docs/heaps.md, "The heap dump").

    .venv/bin/python tests/differential/test_heap_dump.py [dumps]

- dumpLog: lists of 256 slots holding UserHeaps (part used, by random mallocs) and plain HeapManagers, some twice,
  the rest empty, each with a maker's address. The original's dump asks getStringFromMap about each heap on a map
  file it never opened, which searches forever (FIX (A) in the port: it finds nothing), so on its side
  getStringFromMap is stood in for by that answer. Both write heap.dump.log in a scratch folder; the files must match.
- getStringFromMap: made-up linker maps (the heading, code lines "0001:", data lines after them), each looked up at
  random addresses before, on, between and past its functions, and maps with no code lines; the result and the name
  must match. A map with no "  Address" heading at all is the port's alone (the original searches forever): nothing.
"""
import ctypes
import os
import random
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import scratch  # noqa: E402
from heaps import COMMIT, CREATE, MALLOC, Heaps  # noqa: E402
from original import finish  # noqa: E402
import winfiles  # noqa: E402

I32, U32, P = ctypes.c_int32, ctypes.c_uint32, ctypes.c_void_p
DUMP_LOG, GET_STRING, HM_CTOR = 0x00648c80, 0x00648b00, 0x00646ff0
FILE_CTOR, FILE_OPEN, FILE_CLOSE = 0x00645400, 0x00645480, 0x006459e0
CFLTCVT_INIT = 0x0075f92b  # the runtime's float conversions, for sprintf's %f (docs/sprites.md)
SIGNATURES = {
    'probe_heapmanager_new': ([], P),
    'probe_heapmanager_create': ([P, U32, U32], I32),
    'probe_heap_set_owner': ([P, U32], None),
    'probe_heaplist_dump': ([ctypes.POINTER(P)], None),
    'probe_map_lookup': ([ctypes.c_char_p, U32, ctypes.c_char_p], I32),
}


def make_map(r, functions, code=True):
    """A linker map's text: its head, the publics heading, and `functions` code lines in address order."""
    lines = [' mcx', '', ' Timestamp is 37bc6bb8 (Mon Jul 26 1999)', '', ' Preferred load address is 00400000', '',
             ' Start         Length     Name                   Class',
             ' 0001:00000000 00180000H .text                   CODE', '',
             '  Address         Publics by Value              Rva+Base     Lib:Object', '']
    if code:
        for i, a in enumerate(functions):
            case = r.choice((str.lower, str.upper))
            lines.append(f' 0001:{case(f"{a:08x}")}       _function{i}@{r.randint(0, 40)}' +
                         ' ' * r.randint(1, 20) + f'{a + 0x601000:08x} f   module{i % 7}.obj')
    for i in range(r.randint(0, 5)):
        lines.append(f' 0002:{r.randrange(1 << 20):08x}       _data{i}                    00780000     data.obj')
    return ('\r\n'.join(lines) + '\r\n').encode('latin-1')


def main():
    dumps = int(sys.argv[1]) if len(sys.argv) > 1 else 40
    t = Heaps()
    o, p = t.o, t.probe
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    # The Win32 file calls only (winfiles.install would also stand in for UserHeap's malloc and free).
    files = winfiles.Files(o)
    for name, fn in (('CreateFileA', files.create), ('GetFileSize', files.size), ('SetFilePointer', files.seek),
                     ('ReadFile', files.read), ('CloseHandle', files.close), ('WriteFile', files.write),
                     ('GetFileAttributesA', files.attributes)):
        slot, pops = winfiles.IMPORTS[name]
        o.stub_import(slot, fn, pops)
    o.call(CFLTCVT_INIT)
    folder = scratch('heap-dump')
    r = random.Random(33)

    # getStringFromMap on made-up maps.
    name_o = o.alloc(0x200)
    ofile = o.alloc(0x60)
    path_o = t.cstr('map.map')
    lookups = found = 0
    for m in range(30):
        functions = sorted(r.sample(range(0, 0x180000), r.randint(1, 60)))
        (folder / 'map.map').write_bytes(make_map(r, functions, code=m % 10 != 9))
        t.call(FILE_CTOR, ecx=ofile)
        if t.call(FILE_OPEN, ecx=ofile, args=(path_o, 0, 50)) != 0:
            finish(False, 'FAIL: the original would not open the map')
        for _ in range(40):
            a = r.choice(functions) + r.choice((-1, 0, 0, 1, r.randint(2, 0x400)))
            address = (a + 0x601000) & 0xffffffff
            o.write(name_o, bytes(0x200))
            x = t.call(GET_STRING, ecx=0, args=(ofile, address, name_o))
            name = ctypes.create_string_buffer(0x200)
            y = p.probe_map_lookup(b'map.map', address, name)
            on, pn = o.read(name_o, 0x200).split(b'\0')[0], name.value
            if x != y or (x and on != pn):
                finish(False, f'FAIL: map {m}: getStringFromMap({address:#x}): original {x} {on!r}, port {y} {pn!r}')
            lookups += 1
            found += x > 0
        t.call(FILE_CLOSE, ecx=ofile)
    # A map with no heading: the port finds nothing (the original would search forever).
    (folder / 'map.map').write_bytes(b' mcx\r\n\r\n 0001:00000000       _main\r\n')
    name = ctypes.create_string_buffer(0x200)
    if p.probe_map_lookup(b'map.map', 0x601000, name) != 0:
        finish(False, 'FAIL: a map with no "  Address" heading found something')


    # Heaps on both sides: UserHeaps with some of their room used, and plain HeapManagers.
    heaps = []
    for k in range(10):
        size = r.choice((0x1000, 0x2345, 0x10000, 0x40000))
        if k % 3 == 2:
            h = o.alloc(0x20)
            t.call(HM_CTOR, ecx=h)
            address = t.next_reserve
            a = t.call(CREATE, ecx=h, args=(size,))
            a = a or t.call(COMMIT, ecx=h, args=(size,))
            ph = p.probe_heapmanager_new()
            c = p.probe_heapmanager_create(ph, address, size)
            pair = (h, ph)
        else:
            pair = t.new_heap()
            a, c, _ = t.init(pair, size, f'heap {k}')
            for _ in range(r.randint(0, 40)):
                n = r.randint(1, size // 8)
                x = t.call(MALLOC, ecx=pair[0], args=(n,))
                y = p.probe_heap_malloc(pair[1], n)
                if x != y:
                    finish(False, f'FAIL: heap {k}: malloc({n}): original {x:#x}, port {y:#x}')
        if a != c:
            finish(False, f'FAIL: heap {k}: made {a:#x} on the original, {c:#x} on the port')
        owner = r.choice((0, 0x00601234, r.randrange(1 << 32)))
        o.u32(pair[0] + 0x14, owner)
        p.probe_heap_set_owner(pair[1], owner)
        heaps.append(pair)

    o.stub_function(GET_STRING, lambda o: 0)  # the map that's never opened: nothing found (see above)
    olist = o.alloc(0x400)
    lines = frags = 0
    for d in range(dumps):
        slots = [r.choice(heaps) if r.random() < r.choice((0.02, 0.1, 0.5)) else None for _ in range(256)]
        if d == 0:
            slots = [None] * 256
        o.write(olist, b''.join((s[0] if s else 0).to_bytes(4, 'little') for s in slots))
        o.call(DUMP_LOG, ecx=olist)
        orig = (folder / 'heap.dump.log').read_bytes()
        (folder / 'heap.dump.log').unlink()
        p.probe_heaplist_dump((P * 256)(*[s[1] if s else None for s in slots]))
        port = (folder / 'heap.dump.log').read_bytes()
        (folder / 'heap.dump.log').unlink()
        if orig != port:
            ol, pl = orig.split(b'\r\n'), port.split(b'\r\n')
            k = next((i for i in range(min(len(ol), len(pl))) if ol[i] != pl[i]), min(len(ol), len(pl)))
            finish(False, f'FAIL: dump {d}: line {k}: original {ol[k:k + 1]}, port {pl[k:k + 1]}')
        lines += orig.count(b'\r\n')
        frags += orig.count(b'Frag Level')

    os.chdir(folder.parent)
    shutil.rmtree(folder, ignore_errors=True)
    finish(True, f'ok: {dumps} heap dumps ({lines:,} lines, {frags:,} UserHeaps) and {lookups:,} map lookups '
                 f'({found:,} found a function) the same as the original; a map with no heading finds nothing')


if __name__ == '__main__':
    main()
