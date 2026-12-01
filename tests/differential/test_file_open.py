"""File::open's order (0x00645480, lib\\File.cpp) and File's reads and seeks, against the original x86.

    .venv/bin/python tests/differential/test_file_open.py

Registers archives as systemInit does (a missing one first, which fails, then MISC.FST and MISSION.FST, then one too
many), then opens, from a scratch folder holding a few loose files: a loose file that shadows an archive's entry, an
entry only in an archive (its name's case changed), a name in neither, a folder named like an entry, an archive's
entry opened writable, a loose file opened writable, and CREATE. On each: the result, the fields and File::lastError;
then a run of reads and seeks (from 0, 1 and 2, in range and past it) with the bytes read, eof, getLength and the
global newPosition, which a file in memory seeking from its current place adds to (docs/fastfile.md); then close.
Last, FastFileFini.
"""
import ctypes
import os
import random
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import (FAST_FILES, FF_FINI, FF_INIT, FF_LAST_ERROR, FILE_CLOSE, FILE_CTOR, FILE_EOF,  # noqa: E402
                       FILE_FIELDS, FILE_LAST_ERROR, FILE_LENGTH, FILE_OPEN, FILE_READ, FILE_SEEK, MAX_FAST_FILES,
                       NEW_POSITION, NUM_FAST_FILES, Both, archives, s32, scratch)
from original import finish  # noqa: E402
from winfiles import fst_entries  # noqa: E402

READ, CREATE, WRITE, RDWRITE = 1, 2, 4, 5


def main():
    found = archives()
    b = Both()
    o, p = b.o, b.probe
    folder = scratch('test_file_open')
    misc, mission = str(found['MISC.FST']), str(found['MISSION.FST'])

    # systemInit's registration: two slots.
    slots = o.alloc(8)
    o.u32(FAST_FILES, slots)
    o.u32(NUM_FAST_FILES, 0)
    o.u32(MAX_FAST_FILES, 2)
    p.probe_fastfiles_setup(2)
    for name in ('missing.fst', misc, mission, misc):
        orig = b.call(FF_INIT, args=(b.cstr(name),))
        port = p.probe_fastfile_init(name.encode('latin-1'))
        state = (s32(o.r32(NUM_FAST_FILES)), s32(o.r32(FF_LAST_ERROR)))
        pstate = (p.probe_fastfiles_count(), p.probe_ff_last_error())
        if (orig, state) != (port, pstate):
            finish(False, f'FAIL: FastFileInit {Path(name).name}: original {orig} {state}, port {port} {pstate}')

    entries = [e for e in fst_entries(mission) if e[1] != e[2]]
    shadowed, only = entries[10][3], entries[11][3]
    stored = [e for e in fst_entries(mission) if e[1] == e[2]][0][3]
    as_folder = entries[12][3]
    for name, data in ((shadowed, b'a loose file shadows the archive\n' * 20), ('loose.txt', bytes(range(256)) * 9)):
        path = folder / name.replace('\\', '/')
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    (folder / as_folder.replace('\\', '/')).mkdir(parents=True)

    cases = [(shadowed, READ), (only.upper(), READ), (stored, READ), ('data\\missions\\nothere.fit', READ),
             (as_folder, READ), (only, RDWRITE), ('loose.txt', WRITE), ('created.dat', CREATE), ('loose.txt', READ)]
    r = random.Random(1)
    buf = o.alloc(0x100000)
    pbuf = ctypes.create_string_buffer(0x100000)
    steps = 0
    for name, mode in cases:
        what = f'open {name} mode {mode}'
        f = o.alloc(0x60)
        b.call(FILE_CTOR, ecx=f)
        orig = b.call(FILE_OPEN, ecx=f, args=(b.cstr(name), mode, 50))
        pf = p.probe_file_new()
        port = p.probe_file_open(pf, name.encode('latin-1'), mode, 50)
        if orig != port:
            finish(False, f'FAIL: {what}: original {orig}, port {port}')

        def compare(step):
            of, pff = b.file_fields(f), b.port_file_fields(pf)
            if of != pff:
                diff = {FILE_FIELDS[k]: (of[k], pff[k]) for k in range(len(of)) if of[k] != pff[k]}
                finish(False, f'FAIL: {what}, {step}: fields (original, port) {diff}')
            globs = (o.r32(FILE_LAST_ERROR), s32(o.r32(NEW_POSITION)))
            pglobs = (p.probe_file_last_error(), p.probe_new_position())
            if globs != pglobs:
                finish(False, f'FAIL: {what}, {step}: lastError, newPosition original {globs}, port {pglobs}')
        compare('after open')
        if orig == 0 and mode != CREATE:
            length = o.r32(f + 0x18)
            for step in range(60):
                pos = s32(o.r32(f + 0x1c))
                kind = r.choice(('read', 'seek', 'seek', 'eof', 'length'))
                if kind == 'read':
                    left = length - pos if 0 <= pos <= length else 0
                    n = r.choice((0, 1, 7, left // 3, left))
                    if o.r32(f + 0x48):  # in memory: past its end the original reads the heap (FIX (bug))
                        n = min(n, left)
                    o.write(buf, b'\xcd' * (n + 16))
                    ctypes.memset(pbuf, 0xcd, n + 16)
                    a, c = b.call(FILE_READ, ecx=f, args=(buf, n)), p.probe_file_read(pf, pbuf, n)
                    if a == c and o.read(buf, n + 16) != pbuf.raw[:n + 16]:
                        finish(False, f'FAIL: {what}, step {step}: read {n}: the bytes differ')
                elif kind == 'seek':
                    frm = r.choice((0, 1, 2))
                    off = r.choice((0, 5, -5, length // 2, length, length + 1, -length // 2, -length - 1))
                    a = b.call(FILE_SEEK, ecx=f, args=(off & 0xffffffff, frm))
                    c = p.probe_file_seek(pf, off, frm)
                    kind = f'seek {off} from {frm}'
                elif kind == 'eof':
                    a, c = b.call(FILE_EOF, ecx=f), p.probe_file_eof(pf)
                else:
                    a, c = b.call(FILE_LENGTH, ecx=f), s32(p.probe_file_length(pf))
                if a != c:
                    finish(False, f'FAIL: {what}, step {step}: {kind}: original {a}, port {c}')
                compare(f'step {step} ({kind})')
                steps += 1
        b.call(FILE_CLOSE, ecx=f)
        p.probe_file_close(pf)
        compare('after close')
        p.probe_file_delete(pf)
    if (folder / 'created.dat').stat().st_size != 0:
        finish(False, 'FAIL: CREATE left a file that is not empty')

    b.call(FF_FINI)
    p.probe_fastfile_fini()
    if o.r32(FAST_FILES) != 0:
        finish(False, 'FAIL: FastFileFini left the list')
    os.chdir(folder.parent)
    shutil.rmtree(folder, ignore_errors=True)
    finish(True, f'ok: 4 archives registered, {len(cases)} opens and {steps} reads and seeks, as the original')


if __name__ == '__main__':
    main()
