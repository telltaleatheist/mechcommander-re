"""The rest of File (lib\\File.cpp) the packet and FIT files stand on, against the original x86: reading values,
strings and lines, skip, seekEnd and the line count, from a file on disk, one in an archive (in memory) and a child
file read into memory; then writing every way into a new file, writing in place, deleteFile, fileExists and
fileOpenAlready. (deleteFile only closes the file, as the original's does.)

    .venv/bin/python tests/differential/test_file_more.py

Every result, every byte read or written and the fields after each step must be the same.
"""
import ctypes
import os
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import (FAST_FILES, FF_INIT, FILE_CLOSE, FILE_CTOR, FILE_FIELDS, FILE_OPEN, FILE_SEEK,  # noqa: E402
                       MAX_FAST_FILES, NUM_FAST_FILES, Both, archives, s32, scratch)
from original import ROOT, STACK_TOP, finish  # noqa: E402

READ, CREATE, RDWRITE = 1, 2, 5
FILE_OPEN_CHILD, FILE_CREATE, FILE_DELETE = 0x00645780, 0x00645940, 0x00645ae0
FILE_READ_AT, FILE_READ_STRING, FILE_READ_LINE, FILE_READ_LINE_EX = 0x00645cb0, 0x00645fc0, 0x006460e0, 0x00646290
FILE_READ_VALUE = (0x00645da0, 0x00645e50, 0x00645f10, 0x00645f00)  # byte, word, long, short
VALUE_MASK = (0xff, 0xffff, 0xffffffff, 0xffff)
FILE_WRITE, FILE_WRITE_AT = 0x006467a0, 0x00646410
FILE_WRITE_VALUE = (0x006464a0, 0x00646520, 0x006465b0, 0x00646630, 0x006465a0)  # byte, word, long, float, short
FILE_WRITE_STRING, FILE_WRITE_LINE = 0x006466b0, 0x00646720
FILE_NUM_LINES, FILE_SKIP, FILE_SEEK_END = 0x006468d0, 0x00646940, 0x00646930
FILE_EXISTS, FILE_OPEN_ALREADY = 0x00645340, 0x00645360

I32, U32, P, S = ctypes.c_int32, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_char_p
SIGNATURES = {
    'probe_file_open_child': ([P, P, U32, I32], I32), 'probe_file_create': ([P, S], I32),
    'probe_file_read_at': ([P, U32, S, I32], I32), 'probe_file_read_value': ([P, I32], U32),
    'probe_file_read_string': ([P, S], I32), 'probe_file_read_line': ([P, S, I32, I32], I32),
    'probe_file_write': ([P, S, I32], I32), 'probe_file_write_at': ([P, U32, S, I32], I32),
    'probe_file_write_value': ([P, I32, U32], I32), 'probe_file_write_text': ([P, S, I32], I32),
    'probe_file_num_lines': ([P], U32), 'probe_file_skip': ([P, I32], None), 'probe_file_seek_end': ([P], None),
    'probe_file_delete_file': ([P], None), 'probe_file_exists': ([S], ctypes.c_int),
    'probe_file_open_already': ([S], ctypes.c_int),
}


def main():
    b = Both()
    o, p = b.o, b.probe
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    found = archives()
    folder = scratch('test_file_more')
    (folder / 'orig').mkdir()
    (folder / 'port').mkdir()
    slots = o.alloc(4)
    o.u32(FAST_FILES, slots)
    o.u32(NUM_FAST_FILES, 0)
    o.u32(MAX_FAST_FILES, 1)
    p.probe_fastfiles_setup(1)
    fst = str(found['MISSION.FST'])
    if b.call(FF_INIT, args=(b.cstr(fst),)) != p.probe_fastfile_init(fst.encode()):
        finish(False, 'FAIL: FastFileInit')
    buf, pbuf = o.alloc(0x1000), ctypes.create_string_buffer(0x1000)
    calls = 0

    def same(what, a, c, n=0):
        nonlocal calls
        calls += 1
        if a != c:
            finish(False, f'FAIL: {what}: original {a!r}, port {c!r}')
        if n and o.read(buf, n) != pbuf.raw[:n]:
            finish(False, f'FAIL: {what}: the bytes differ: original {o.read(buf, n)!r}, port {pbuf.raw[:n]!r}')

    def fields(what, f, pf):
        a, c = b.file_fields(f), b.port_file_fields(pf)
        if a != c:
            finish(False, f'FAIL: {what}: fields (original, port) '
                          f'{ {FILE_FIELDS[k]: (a[k], c[k]) for k in range(len(a)) if a[k] != c[k]} }')

    def fill():
        o.write(buf, b'\x55' * 0x400)
        ctypes.memmove(pbuf, b'\x55' * 0x400, 0x400)

    def new_pair():
        f = o.alloc(0x50)
        b.call(FILE_CTOR, ecx=f)
        return f, p.probe_file_new()

    def reads(what, f, pf):
        """Every reader from the start, then the edges."""
        size = s32(o.r32(f + 0x18))
        same(f'{what}: getNumLines', b.call(FILE_NUM_LINES, ecx=f), s32(p.probe_file_num_lines(pf)))
        fields(f'{what} after getNumLines', f, pf)
        for pos in (0, 7, max(size - 3, 0)):
            b.call(FILE_SEEK, ecx=f, args=(pos, 0))
            p.probe_file_seek(pf, pos, 0)
            for k in (0, 1, 2, 3, 0, 2):
                # Past the end the original returns its stack's bytes for those it couldn't read from disk (the
                # port, 0), cleared first so they compare; and for a file in memory, the heap's bytes after it
                # (the port, 0: FIX (bug)), which can't be cleared, so only the bytes inside the file compare.
                o.write(STACK_TOP - 0x11000, bytes(0x10000))
                inside = max(0, size - s32(o.r32(f + 0x1c)))
                mask = VALUE_MASK[k] if not o.r32(f + 0x44) else VALUE_MASK[k] & ((1 << 8 * min(inside, 4)) - 1)
                same(f'{what} at {pos}: read kind {k}', b.call(FILE_READ_VALUE[k], ecx=f) & mask,
                     p.probe_file_read_value(pf, k) & mask)
                fields(f'{what} after read kind {k}', f, pf)
        for pos, n in ((0, 16), (5, 300), (max(size - 10, 0), 40), (size + 5, 4)):
            fill()
            inside = 0x400 if not o.r32(f + 0x44) else max(0, min(n, size - pos))  # as above
            same(f'{what}: read({pos}, {n})', b.call(FILE_READ_AT, ecx=f, args=(pos, buf, n)),
                 p.probe_file_read_at(pf, pos, pbuf, n), inside)
            fields(f'{what} after read({pos}, {n})', f, pf)
        for ex in (0, 1):
            for room in (0xfe, 12, 2):
                b.call(FILE_SEEK, ecx=f, args=(0, 0))
                p.probe_file_seek(pf, 0, 0)
                for k in range(6):
                    fill()
                    same(f'{what}: readLine{"Ex" if ex else ""}({room}) {k}',
                         b.call(FILE_READ_LINE_EX if ex else FILE_READ_LINE, ecx=f, args=(buf, room)),
                         p.probe_file_read_line(pf, pbuf, room, ex), 0x110)
                    fields(f'{what} after a line', f, pf)
        for n in (3, -2, 100, 1 << 20):
            b.call(FILE_SKIP, ecx=f, args=(n & 0xffffffff,))
            p.probe_file_skip(pf, n)
            fields(f'{what} after skip({n})', f, pf)
        b.call(FILE_SEEK_END, ecx=f)
        p.probe_file_seek_end(pf)
        fields(f'{what} after seekEnd', f, pf)
        if not o.r32(f + 0x44):  # on disk (in memory it reads the heap after the file: above)
            o.write(STACK_TOP - 0x11000, bytes(0x10000))
            same(f'{what}: read at the end', b.call(FILE_READ_VALUE[2], ecx=f),
                 s32(p.probe_file_read_value(pf, 2)))

    # On disk, in an archive (in memory), and a child read into memory.
    loose = str(ROOT / 'game' / 'install' / 'WINDOWS.FIT')
    packed = next(e for e in __import__('winfiles').fst_entries(found['MISSION.FST'])
                  if e[3].lower().endswith('.fit'))[3]
    for name in (loose, packed):
        f, pf = new_pair()
        same(f'open {name}', b.call(FILE_OPEN, ecx=f, args=(b.cstr(name), READ, 50)),
             p.probe_file_open(pf, name.encode('latin-1'), READ, 50))
        reads(name, f, pf)
        if name == loose:
            ch, pch = new_pair()
            b.call(FILE_SEEK, ecx=f, args=(10, 0))
            p.probe_file_seek(pf, 10, 0)
            same('a child', b.call(FILE_OPEN_CHILD, ecx=ch, args=(f, 70, 0xffffffff)),
                 p.probe_file_open_child(pch, pf, 70, -1))
            reads('a child', ch, pch)
            b.call(FILE_CLOSE, ecx=ch)
            p.probe_file_close(pch)
        b.call(FILE_CLOSE, ecx=f)
        p.probe_file_close(pf)

    # Writing: each side its own file.
    os.chdir(folder)
    f, pf = new_pair()
    same('create', b.call(FILE_CREATE, ecx=f, args=(b.cstr('orig/out.bin'),)),
         p.probe_file_create(pf, b'port/out.bin'))
    fields('after create', f, pf)
    floats = [struct.unpack('<I', struct.pack('<f', x))[0] for x in (1.5, -0.0, 3.4e38)]
    for k, values in ((0, (0, 0x7f, 0x1ff)), (1, (0, 0x1234, 0xfffff)), (2, (0, 0xdeadbeef, 1)), (3, floats),
                      (4, (0x8000, 7))):
        for v in values:
            same(f'write kind {k} {v:#x}', b.call(FILE_WRITE_VALUE[k], ecx=f, args=(v,)),
                 p.probe_file_write_value(pf, k, v))
            fields(f'after write kind {k}', f, pf)
    for text, line in ((b'a string', 0), (b'', 0), (b'a line', 1), (b'', 1), (b'x' * 300, 1)):
        o.write(buf, text + b'\0')
        same(f'write text {text[:10]!r} line {line}',
             b.call(FILE_WRITE_LINE if line else FILE_WRITE_STRING, ecx=f, args=(buf,)),
             p.probe_file_write_text(pf, text, line))
        fields('after a text', f, pf)
    data = bytes(range(256)) * 3
    o.write(buf, data)
    same('write', b.call(FILE_WRITE, ecx=f, args=(buf, len(data))), p.probe_file_write(pf, data, len(data)))
    same('write a last zero', b.call(FILE_WRITE_VALUE[0], ecx=f, args=(0,)), p.probe_file_write_value(pf, 0, 0))
    for pos, n in ((4, 8), (0, 2), (60, 100)):
        same(f'write at {pos}', b.call(FILE_WRITE_AT, ecx=f, args=(pos, buf + 32, n)),
             p.probe_file_write_at(pf, pos, data[32:], n))
        fields(f'after write at {pos}', f, pf)
    b.call(FILE_CLOSE, ecx=f)
    p.probe_file_close(pf)
    a, c = (folder / 'orig' / 'out.bin').read_bytes(), (folder / 'port' / 'out.bin').read_bytes()
    if a != c:
        finish(False, f'FAIL: the written files differ ({len(a)} and {len(c)} bytes)')

    # In place (RDWRITE), then read back on both sides.
    f, pf = new_pair()
    same('open RDWRITE', b.call(FILE_OPEN, ecx=f, args=(b.cstr('orig/out.bin'), RDWRITE, 50)),
         p.probe_file_open(pf, b'port/out.bin', RDWRITE, 50))
    for pos in (1, 200):
        b.call(FILE_SEEK, ecx=f, args=(pos, 0))
        p.probe_file_seek(pf, pos, 0)
        same(f'write in place at {pos}', b.call(FILE_WRITE_VALUE[2], ecx=f, args=(0x11223344,)),
             p.probe_file_write_value(pf, 2, 0x11223344))
        same(f'read after it', b.call(FILE_READ_VALUE[2], ecx=f), s32(p.probe_file_read_value(pf, 2)))
        fields(f'after writing in place at {pos}', f, pf)
    b.call(FILE_CLOSE, ecx=f)
    p.probe_file_close(pf)
    a, c = (folder / 'orig' / 'out.bin').read_bytes(), (folder / 'port' / 'out.bin').read_bytes()
    if a != c:
        finish(False, 'FAIL: the files differ after writing in place')

    # readString reads to a zero byte (a file with none it reads past its end, through what the stack held): on
    # this one, which has them, from the start and from inside the 768 bytes of 0..255.
    f, pf = new_pair()
    b.call(FILE_OPEN, ecx=f, args=(b.cstr('orig/out.bin'), READ, 50))
    p.probe_file_open(pf, b'port/out.bin', READ, 50)
    for start in (0, len(a) - 700):
        b.call(FILE_SEEK, ecx=f, args=(start, 0))
        p.probe_file_seek(pf, start, 0)
        for k in range(min(8, a[start:].count(0))):  # never past the last zero
            fill()
            same(f'readString from {start}, {k}', b.call(FILE_READ_STRING, ecx=f, args=(buf,)),
                 p.probe_file_read_string(pf, pbuf), 0x400)
            fields('after readString', f, pf)
    b.call(FILE_CLOSE, ecx=f)
    p.probe_file_close(pf)

    # fileExists and fileOpenAlready: a file, a folder, a missing one, a name in another case.
    for name in ('orig/out.bin', 'orig', 'orig/none.bin', 'ORIG/OUT.BIN', loose):
        same(f'fileExists {name}', s32(b.call(FILE_EXISTS, args=(b.cstr(name),))), p.probe_file_exists(name.encode()))
        same(f'fileOpenAlready {name}', s32(b.call(FILE_OPEN_ALREADY, args=(b.cstr(name),))),
             p.probe_file_open_already(name.encode()))

    # deleteFile: despite its name, it only closes the file; nothing is deleted.
    f, pf = new_pair()
    b.call(FILE_OPEN, ecx=f, args=(b.cstr('orig/out.bin'), READ, 50))
    p.probe_file_open(pf, b'port/out.bin', READ, 50)
    b.call(FILE_DELETE, ecx=f)
    p.probe_file_delete_file(pf)
    fields('after deleteFile', f, pf)
    if not (folder / 'orig' / 'out.bin').exists() or not (folder / 'port' / 'out.bin').exists():
        finish(False, 'FAIL: deleteFile removed a file')

    os.chdir(folder.parent)
    shutil.rmtree(folder, ignore_errors=True)
    finish(True, f'ok: File read on disk, in memory and as a child, written, rewritten in place and closed by deleteFile as the '
                 f'original; {calls} calls')


if __name__ == '__main__':
    main()
