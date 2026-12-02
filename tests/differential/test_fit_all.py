"""Every .fit in the install, read through FitIniFile (lib\\Inifile.cpp) on both sides, against the original x86:
WINDOWS.FIT from the disk and the 774 in the archives, through the FastFiles (registered as systemInit does), as
the game reads them.

    .venv/bin/python tests/differential/test_fit_all.py [count]

For each file: open (with the result, the block count and every block's name and offset); then for each block
seekBlock, and for each of its "<type> <name>=" lines the reader for that type, a reader of another type, the same
name in capitals, and for arrays the count and the values (and the values into a shorter array), and for strings
the length and the text (and into too small a buffer); then a name that isn't there and a block that isn't. The
results, the values written and the fields after each must match. Last, a child FitIniFile on a part of a file
(File::open(File*), read into memory). `count` takes only the first files (a quick look; the test is all).
"""
import ctypes
import os
import re
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import (FAST_FILES, FF_INIT, FILE_OPEN, MAX_FAST_FILES, NUM_FAST_FILES, archives, s32,  # noqa: E402
                       scratch)
from original import HEAP, ROOT, finish  # noqa: E402
from packfiles import (ARRAY_KINDS, ARRAY_SIZES, FILE_CLOSE, FILE_CTOR, FIT_ARRAY_ELEMENTS,  # noqa: E402
                       FIT_CLOSE, FIT_CTOR, FIT_OPEN, FIT_OPEN_CHILD, FIT_READ_ARRAY, FIT_READ_ID, FIT_READ_STRING,
                       FIT_SEEK_BLOCK, FIT_STRING_LENGTH, ID_KINDS, Fits)
from winfiles import fst_entries  # noqa: E402

READ = 1
LINE = re.compile(rb'^(ul|us|uc|st|f|l|b|s|c)(\[[^\]]*\])? ([^=\s]+)\s*=')
OTHER = {0: 1, 1: 0, 2: 1, 3: 5, 4: 7, 5: 1, 6: 3, 7: 4}  # a reader of another type for each


def main():
    limit = int(sys.argv[1]) if len(sys.argv) > 1 else None
    found = archives()
    b = Fits()
    o, p = b.o, b.probe
    o.uc.mem_map(HEAP + 0x1000000, 0x3000000)
    names = [str(ROOT / 'game' / 'install' / 'WINDOWS.FIT')]
    order = ('MISC.FST', 'MISSION.FST', 'ART.FST', 'TERRAIN.FST')
    for fst in order:
        names += [e[3] for e in fst_entries(found[fst]) if e[3].lower().endswith('.fit')]
    folder = scratch('test_fit_all')
    slots = o.alloc(4 * len(order))
    o.u32(FAST_FILES, slots)
    o.u32(NUM_FAST_FILES, 0)
    o.u32(MAX_FAST_FILES, len(order))
    p.probe_fastfiles_setup(len(order))
    for fst in order:
        a, c = b.call(FF_INIT, args=(b.cstr(str(found[fst])),)), p.probe_fastfile_init(str(found[fst]).encode())
        if a != c:
            finish(False, f'FAIL: FastFileInit {fst}: original {a}, port {c}')

    out, pout = o.alloc(0x1000), ctypes.create_string_buffer(0x1000)
    calls = keys = blocks = files = 0

    def both(what, a, c, n=0):
        nonlocal calls
        calls += 1
        if a != c:
            finish(False, f'FAIL: {what}: original {a:#x}, port {c:#x}' if isinstance(a, int) else
                   f'FAIL: {what}: original {a}, port {c}')
        if n and o.read(out, n) != pout.raw[:n]:
            finish(False, f'FAIL: {what}: the values written differ: original {o.read(out, n).hex()}, port '
                          f'{pout.raw[:n].hex()}')

    def fill(n):
        o.write(out, b'\x55' * n)
        ctypes.memmove(pout, b'\x55' * n, n)

    for name in names[:limit]:
        what = Path(name).name if os.path.isabs(name) else name
        f = o.alloc(0x60)
        b.call(FIT_CTOR, ecx=f)
        pf = p.probe_fit_new()
        a = b.call(FIT_OPEN, ecx=f, args=(b.cstr(name), READ, 50))
        c = p.probe_fit_open(pf, name.encode('latin-1'), READ)
        both(f'{what}: open', a, c)
        b.compare_fit(f, pf, f'{what} after open')
        if a != 0:
            finish(False, f'FAIL: {what}: open gave {a:#x}')
        total = s32(o.r32(f + 0x4c))
        table = o.r32(f + 0x50)
        image, length = o.r32(f + 0x48), o.r32(f + 0x18)
        text = o.read(image, length) if image else Path(name).read_bytes()
        pname = ctypes.create_string_buffer(0x40)
        for i in range(total):
            entry = o.read(table + 0x38 * i, 0x38)
            offset = p.probe_fit_block(pf, i, pname)
            oname, ooff = entry[:0x34].split(b'\0')[0], int.from_bytes(entry[0x34:], 'little')
            if (oname, ooff) != (pname.raw[:0x34].split(b'\0')[0], offset):
                finish(False, f'FAIL: {what}: block {i}: original {oname!r} at {ooff}, port {pname.value!r} at {offset}')
        for i in range(total):
            block = o.read(table + 0x38 * i, 0x34).split(b'\0')[0]
            bname = b.cstr(block.decode('latin-1'))
            both(f'{what} [{block}] seekBlock', b.call(FIT_SEEK_BLOCK, ecx=f, args=(bname,)),
                 p.probe_fit_seek_block(pf, block))
            b.compare_fit(f, pf, f'{what} [{block}] after seekBlock')
            start, size = o.r32(f + 0x58), o.r32(f + 0x5c)
            lines = text[start:start + size].split(b'\n')
            for line in lines:
                m = LINE.match(line.strip(b'\r'))
                if not m:
                    continue
                prefix, count, key = m.group(1).decode(), m.group(2), m.group(3)
                for kname in (key, key.upper()):
                    w = f'{what} [{block}] {prefix} {kname}'
                    cname = b.cstr(kname.decode('latin-1'))
                    if prefix == 'st':
                        both(f'{w}: getIdStringLength', b.call(FIT_STRING_LENGTH, ecx=f, args=(cname,)),
                             p.probe_fit_string_length(pf, kname))
                        # A line with fewer than two '"' (desc.fit's [Desc480] is missing its opening one): the
                        # original reads on past the line through stale stack bytes, so what it gives depends on
                        # them; the port stops at the line's end (FIX (bug), docs/fit.md). Not compared.
                        for room in ((256, 4) if line.count(b'"') >= 2 else ()):
                            fill(260)
                            a = b.call(FIT_READ_STRING, ecx=f, args=(cname, out, room))
                            c = p.probe_fit_read_string(pf, kname, pout, room)
                            # The text up to its end: past it, a string broken over two lines has the
                            # original reading on through stale stack bytes for a '"' (FIX (bug), docs/fit.md).
                            n = o.read(out, room).find(b'\0') + 1 if a == 0 else room
                            both(f'{w}: readIdString({room})', a, c, n)
                    elif count:
                        k = ARRAY_KINDS[prefix]
                        n = s32(b.call(FIT_ARRAY_ELEMENTS[k], ecx=f, args=(cname,)))
                        both(f'{w}: getId..ArrayElements', n, s32(p.probe_fit_array_elements(pf, k, kname)))
                        room = min(n, 512) if 0 <= n else 512
                        for want in {room, max(room - 1, 0), 512}:
                            fill(512 * 4)
                            both(f'{w}: readId..Array({want})',
                                 b.call(FIT_READ_ARRAY[k], ecx=f, args=(cname, out, want)),
                                 p.probe_fit_read_array(pf, k, kname, pout, want), want * ARRAY_SIZES[k])
                    else:
                        k = ID_KINDS[prefix]
                        for kind in (k, OTHER[k]):
                            fill(4)
                            both(f'{w}: readId kind {kind}', b.call(FIT_READ_ID[kind], ecx=f, args=(cname, out)),
                                 p.probe_fit_read_id(pf, kind, kname, pout), 4)
                    b.compare_fit(f, pf, f'{w} after reading')
                keys += 1
            for kind in range(8):
                fill(4)
                cname = b.cstr('NoSuchName')
                both(f'{what} [{block}] a missing name, kind {kind}',
                     b.call(FIT_READ_ID[kind], ecx=f, args=(cname, out)),
                     p.probe_fit_read_id(pf, kind, b'NoSuchName', pout), 4)
            blocks += 1
        both(f'{what}: seekBlock of a missing block', b.call(FIT_SEEK_BLOCK, ecx=f, args=(b.cstr('NoSuchBlock'),)),
             p.probe_fit_seek_block(pf, b'NoSuchBlock'))
        b.compare_fit(f, pf, f'{what} after a missing block')
        b.call(FIT_CLOSE, ecx=f)
        p.probe_fit_close(pf)
        p.probe_fit_delete(pf)
        files += 1

    # A child FitIniFile: WINDOWS.FIT opened as a plain File, the child on all of it from its start.
    loose = names[0]
    parent = o.alloc(0x50)
    b.call(FILE_CTOR, ecx=parent)
    b.call(FILE_OPEN, ecx=parent, args=(b.cstr(loose), READ, 50))
    pparent = p.probe_file_new()
    p.probe_file_open(pparent, loose.encode('latin-1'), READ, 50)
    size = Path(loose).stat().st_size
    f = o.alloc(0x60)
    b.call(FIT_CTOR, ecx=f)
    pf = p.probe_fit_new()
    both('a child FitIniFile: open', b.call(FIT_OPEN_CHILD, ecx=f, args=(parent, size, 50)),
         p.probe_fit_open_child(pf, pparent, size))
    b.compare_fit(f, pf, 'a child FitIniFile after open')
    both('a child FitIniFile: seekBlock', b.call(FIT_SEEK_BLOCK, ecx=f, args=(b.cstr('Info'),)),
         p.probe_fit_seek_block(pf, b'Info'))
    fill(4)
    both('a child FitIniFile: readIdBoolean', b.call(FIT_READ_ID[2], ecx=f, args=(b.cstr('TacHidden'), out)),
         p.probe_fit_read_id(pf, 2, b'TacHidden', pout), 4)
    b.call(FIT_CLOSE, ecx=f)
    p.probe_fit_close(pf)
    b.call(FILE_CLOSE, ecx=parent)
    p.probe_file_close(pparent)

    os.chdir(folder.parent)
    shutil.rmtree(folder, ignore_errors=True)
    finish(True, f'ok: {files} FIT files, {blocks} blocks and {keys} keys read as the original ({calls} calls), and '
                 f'a child FitIniFile')


if __name__ == '__main__':
    main()
