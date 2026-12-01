"""The original's FastFile and File in the emulator, and the port's through the probe, side by side, for the
FastFile and File tests. Both read real files: the original through winfiles.py's stand-ins, the port through its
own (src/Lib/win32file.cpp)."""
import ctypes
import os
import shutil
import struct

from original import ROOT, Original, load_probe
from winfiles import install

FF_CTOR, FF_OPEN, FF_CLOSE = 0x00644d50, 0x00644d80, 0x00644ed0
FF_OPENFAST, FF_CLOSEFAST, FF_SEEK, FF_READ = 0x00644f40, 0x00644fb0, 0x00644fe0, 0x006450f0
FF_TELL, FF_SIZE, FF_LZSIZE = 0x00645260, 0x00645290, 0x006452c0
FF_INIT, FF_FINI = 0x00644bd0, 0x00644c50
FILE_CTOR, FILE_OPEN, FILE_CLOSE, FILE_READ, FILE_SEEK = 0x00645400, 0x00645480, 0x006459e0, 0x00646010, 0x00645b00
FILE_LENGTH, FILE_EOF, FILE_ISOPEN = 0x00646860, 0x00645460, 0x00646830
FAST_FILES, NUM_FAST_FILES, MAX_FAST_FILES, FF_LAST_ERROR = 0x0080a854, 0x0080a858, 0x0080a85c, 0x007d8f94
FILE_LAST_ERROR, NEW_POSITION, LZ_PACKET_SIZE = 0x007d8f9c, 0x007d8fa8, 0x0078dfb0
CALLS = 2_000_000_000

I32 = ctypes.c_int32
P = ctypes.c_void_p
SIGNATURES = {
    'probe_ff_new': ([], P), 'probe_ff_delete': ([P], None), 'probe_ff_open': ([P, ctypes.c_char_p], I32),
    'probe_ff_close': ([P], None), 'probe_ff_openfast': ([P, ctypes.c_char_p], I32),
    'probe_ff_closefast': ([P, I32], None), 'probe_ff_seek': ([P, I32, I32, I32], I32),
    'probe_ff_read': ([P, I32, ctypes.c_char_p, I32], I32), 'probe_ff_tell': ([P, I32], I32),
    'probe_ff_size': ([P, I32], I32), 'probe_ff_lzsize': ([P, I32], I32),
    'probe_ff_fields': ([P, ctypes.POINTER(I32)], None), 'probe_ff_entry': ([P, I32], P),
    'probe_lz_packet_size': ([], ctypes.c_uint32),
    'probe_fastfiles_setup': ([I32], None), 'probe_fastfile_init': ([ctypes.c_char_p], ctypes.c_int),
    'probe_fastfile_fini': ([], None), 'probe_fastfiles_count': ([], I32), 'probe_ff_last_error': ([], I32),
    'probe_file_new': ([], P), 'probe_file_delete': ([P], None),
    'probe_file_open': ([P, ctypes.c_char_p, I32, I32], I32), 'probe_file_close': ([P], None),
    'probe_file_read': ([P, ctypes.c_char_p, I32], I32), 'probe_file_seek': ([P, I32, I32], I32),
    'probe_file_length': ([P], ctypes.c_uint32), 'probe_file_eof': ([P], ctypes.c_int),
    'probe_file_isopen': ([P], ctypes.c_int), 'probe_file_last_error': ([], ctypes.c_uint32),
    'probe_new_position': ([], I32), 'probe_file_fields': ([P, ctypes.POINTER(I32)], None),
}


def s32(v):
    v &= 0xffffffff
    return v - (1 << 32) if v & 0x80000000 else v


def archives():
    for d in (ROOT / 'game' / 'install', ROOT / 'game' / 'disc'):
        found = {p.name.upper(): p for p in list(d.glob('*.FST')) + list(d.glob('*.fst'))}
        if found:
            return found
    raise SystemExit('no .fst in game/install or game/disc (docs/game-files.md)')


def scratch(name):
    """A fresh folder under the build's test-tmp, made the current folder (both sides read names from it)."""
    d = ROOT / 'build' / 'test-tmp' / f'{name}-{os.getpid()}'
    shutil.rmtree(d, ignore_errors=True)
    d.mkdir(parents=True)
    os.chdir(d)
    return d


class Both:
    def __init__(self):
        self.probe = load_probe()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.o = Original()
        self.files = install(self.o)

    def call(self, addr, ecx=0, args=()):
        return s32(self.o.call(addr, ecx=ecx, stack_args=args, count=CALLS))

    def cstr(self, text):
        b = text.encode('latin-1') + b'\0'
        a = self.o.alloc(len(b))
        self.o.write(a, b)
        return a

    # The original's FastFile fields, as the probe gives the port's.
    def ff_fields(self, ff):
        o = self.o
        return [s32(o.r32(ff)), s32(o.r32(ff + 0x10)), s32(o.r32(ff + 0x14)), int(o.r32(ff + 4) != 0),
                int(o.r32(ff + 8) != 0), int(o.r32(ff + 0xc) != 0xffffffff)]

    def port_ff_fields(self, ff):
        out = (I32 * 6)()
        self.probe.probe_ff_fields(ff, out)
        return list(out)

    def file_fields(self, f):
        o = self.o
        return [s32(o.r32(f + 8)), s32(o.r32(f + 0x18)), s32(o.r32(f + 0x1c)), s32(o.r32(f + 0x44)),
                s32(o.r32(f + 0x14)), s32(o.r32(f + 0x2c)), s32(o.r32(f + 0x28)), int(o.r32(f + 4) != 0),
                int(o.r32(f + 0xc) != 0xffffffff), int(o.r32(f + 0x10) != 0), int(o.r32(f + 0x48) != 0),
                int(o.r32(f + 0x24) != 0)]

    def port_file_fields(self, f):
        out = (I32 * 12)()
        self.probe.probe_file_fields(f, out)
        return list(out)


FILE_FIELDS = ('fileMode', 'length', 'logicalPosition', 'inRAM', 'fastFileHandle', 'maxChildren', 'numChildren',
               'fileName', 'handle', 'fastFile', 'fileImage', 'childList')
