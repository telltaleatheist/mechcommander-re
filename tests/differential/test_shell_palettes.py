"""The shell's palette helpers and parseCommandLine against the original x86 (docs/gui.md, "The shell's palette
helpers"): activatePaletteFromTGA, GetPaletteFromArt, CreatePaletteFromGIF, CreatePaletteFromRAM,
CreateSmackPaletteFromRAM, createDIBSection and parseCommandLine.

    .venv/bin/python tests/differential/test_shell_palettes.py [rounds] [seed]

guiHeap and systemHeap are real on both sides at the same addresses (heaps.py), the files read through winfiles.py's
Win32 calls; AlphaPal.ini comes from MISC.FST (as the game reads it), so activatePaletteFromTGA's InitAlphaLookup
builds the blend table on both sides. GDI's calls (GetDC, CreatePalette, CreateDIBSection, ReleaseDC) are stood in
for on the original's side as the port's gdi.cpp makes them: what each was given is compared with what the port's
made. GeneralMsg is recorded on both sides (the port's through Fatal's report, ignored).

Each of `rounds` (default 300) rounds makes a random call: a TGA's colors put on the screen or read (a file of the
color map's size or longer, empty, missing, found only by the name as given, or too big for the heap), a GIF's
colors (a global table of 256, with a first picture's own table over it or not; empty, missing), 256 colors from
memory (6- and 8-bit), a DIB section (with a header block given or not; sizes 0, negative, small and huge), a word
of a command line (indexes 0 to 3, sizes that fit and don't). After each: the result, GeneralMsg's text, the palette
held for the next frame, the blend table, what GDI was given, and both heaps byte for byte (their fields, their
blocks' headers and every block in use; a free block's contents past its links are left out: the original reads
AlphaPal.ini through a systemHeap block it frees, the port's fast files outside the heaps).

Left out (FIX (A), checked by gui_shell_leftover_guards in mcgtests): a TGA shorter than its color map (the original
reads past its block), no memory for the colors (the original writes through null), a name too long for the path
buffers (the original's sprintf runs past them), a GIF of fewer than 256 colors (the rest of the original's colors
are what its stack held). Also a negative parseCommandLine index: not guarded, the port counts round 2^32 words as
the original does, too many steps for the emulator.
"""
import ctypes
import os
import random
import struct
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import FAST_FILES, FF_INIT, MAX_FAST_FILES, NUM_FAST_FILES, archives  # noqa: E402
from fastfiles import SIGNATURES as FF_SIGNATURES  # noqa: E402
from heaps import SYSTEM_HEAP, Heaps, s32  # noqa: E402
from original import finish  # noqa: E402
from winfiles import IMPORTS, Files  # noqa: E402

I32, U32, U64, P, S = ctypes.c_int32, ctypes.c_uint32, ctypes.c_uint64, ctypes.c_void_p, ctypes.c_char_p
GUI_HEAP_SIZE, SYSTEM_HEAP_SIZE = 0x100000, 0x100000
# Functions.
CREATE_DIB, FROM_GIF, FROM_RAM, SMACK_FROM_RAM = 0x00610070, 0x00610140, 0x006102f0, 0x00610380
PARSE_WORD, FROM_ART, FROM_TGA, GENERAL_MSG, WINDOW = 0x00610b30, 0x00612a60, 0x00615240, 0x006440b0, 0x006147c0
ASSERT, FATAL, CFLTCVT_INIT = 0x00644250, 0x00644180, 0x0075f92b
# Globals.
GUI_HEAP, APPLICATION, ART_PATH, PALETTE_PATH = 0x007aae78, 0x007aae80, 0x007ab080, 0x007aaf3c
PALETTE_RGB, GLOBAL_ENTRIES, GLOBAL_FIRST = 0x007ab1ec, 0x007ab1f0, 0x007ab1f4
ALPHA_TABLE, SPECIAL_COLOR, ALPHA_COLORS = 0x007f09d0, 0x008021d0, 0x118
# GDI's imports.
GET_DC, RELEASE_DC, CREATE_PALETTE, CREATE_DIB_SECTION = 0x0077a208, 0x0077a218, 0x0077a058, 0x0077a068

SIGNATURES = {
    'probe_sl_setup': ([P, P, S, S, S], None),
    'probe_sl_message': ([S], None),
    'probe_sl_tga': ([S, ctypes.POINTER(U64)], None),
    'probe_sl_art': ([S], U64),
    'probe_sl_palette': ([I32, S, S, S], I32),
    'probe_sl_dib': ([I32, I32, ctypes.POINTER(U64), ctypes.POINTER(I32)], I32),
    'probe_sl_parse': ([S, I32, S, I32], I32),
    'probe_alpha_table_get': ([S, S], None),
    'probe_fastfiles_setup': ([I32], None),
    'probe_fastfile_init': ([S], I32),
}


class Fail(Exception):
    pass


class Palettes(Heaps):
    def __init__(self, folder):
        super().__init__()
        o, p = self.o, self.probe
        for name, (args, res) in {**SIGNATURES, **FF_SIGNATURES}.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        files = Files(o)
        for name, fn in (('CreateFileA', files.create), ('GetFileSize', files.size), ('SetFilePointer', files.seek),
                         ('ReadFile', files.read), ('CloseHandle', files.close),
                         ('GetFileAttributesA', files.attributes)):
            slot, pops = IMPORTS[name]
            o.stub_import(slot, fn, pops)
        o.stub_function(ASSERT, lambda o_: o_.arg(0) or self.fail(f'the original asserted ({o_.arg(1):#x})'))
        o.stub_function(FATAL, lambda o_: self.fail(f'the original called Fatal({o_.arg(0):#x})'))
        self.message, self.said = '', 0
        o.stub_function(GENERAL_MSG, self.general_msg)
        o.stub_function(WINDOW, lambda o_: 0x5000)  # the window: GetDC's argument only
        # GDI, as gdi.cpp stands in for it: what each call was given kept.
        self.gdi = []
        self.handles = 0x7000
        o.stub_import(GET_DC, lambda o_: 0x6000, 4)
        o.stub_import(RELEASE_DC, lambda o_: 1, 8)
        o.stub_import(CREATE_PALETTE, self.create_palette, 4)
        o.stub_import(CREATE_DIB_SECTION, self.create_dib_section, 24)
        # AlphaPal.ini from MISC.FST on both sides.
        found = archives()
        slots = o.alloc(4)
        o.u32(FAST_FILES, slots)
        o.u32(NUM_FAST_FILES, 0)
        o.u32(MAX_FAST_FILES, 1)
        p.probe_fastfiles_setup(1)
        a = s32(self.call(FF_INIT, args=(self.cstr(str(found['MISC.FST'])),)))
        c = p.probe_fastfile_init(str(found['MISC.FST']).encode())
        if a != c:
            raise SystemExit(f'FAIL: FastFileInit MISC.FST: original {a}, port {c}')
        self.call(CFLTCVT_INIT)
        # The heaps.
        self.sys = self.new_heap()
        a, b, _ = self.init(self.sys, SYSTEM_HEAP_SIZE, 'SystemHeap')
        self.gui = self.new_heap()
        c, d, _ = self.init(self.gui, GUI_HEAP_SIZE, 'GuiHeap')
        if (a, c) != (b, d):
            raise SystemExit(f'FAIL: the heaps\' init: original {a}, {c}, port {b}, {d}')
        o.u32(SYSTEM_HEAP, self.sys[0])
        o.u32(GUI_HEAP, self.gui[0])
        self.app = o.alloc(0xb0c)
        o.u32(APPLICATION, self.app)
        self.folder = folder
        art = (folder + '/').encode()
        if len(art) > 79:
            raise SystemExit(f'FAIL: the temporary folder\'s name is too long for artPath: {art}')
        o.write(ART_PATH, art + b'\0')
        o.write(PALETTE_PATH, art + b'\0')
        o.u32(PALETTE_RGB, 0)
        (Path(folder) / 'write').mkdir()
        p.probe_sl_setup(self.gui[1], self.sys[1], art, art, f'{folder}/write'.encode())
        self.compare('setup')

    def fail(self, what):
        raise Fail(what)

    def general_msg(self, o):
        self.message = self.cstr_at(o.arg(0))
        return 0

    def create_palette(self, o):
        lp = o.arg(0)
        version, count = struct.unpack('<HH', o.read(lp, 4))
        entries = o.read(lp + 4, count * 4) if 0 < count <= 256 else b''
        self.gdi.append(('CreatePalette', version, count, entries))
        if not entries:
            return 0
        self.handles += 4
        return self.handles

    def create_dib_section(self, o):
        dc, bmi, usage, bits, section, offset = (o.arg(k) for k in range(6))
        head = struct.unpack('<IiiHHIIiiII', o.read(bmi, 0x28))
        self.gdi.append(('CreateDIBSection', dc, usage, section, offset, head, o.read(bmi + 0x28, 0x400)))
        w, h, count = head[1], head[2], head[4]
        if bits:
            o.u32(bits, 0)
        if count != 8 or w <= 0 or h == 0 or w * abs(h) > 0x10000000:
            return 0
        if bits:
            o.u32(bits, 0x7fff0000)  # pixels not used: an address of its own
        self.handles += 4
        return self.handles

    # --- the state ---
    def bases(self):
        """Each heap's memory: (the original's base, the port's base, size)."""
        r32 = self.o.r32
        return [(r32(h + 4), self.probe.probe_heap_memory(p), r32(h + 0xc)) for h, p in (self.sys, self.gui)]

    def from_port(self, v):
        """A port's pointer into a heap as the original's address there (0 stays 0; -1: outside both)."""
        if not v:
            return 0
        for obase, pbase, size in self.bases():
            if pbase <= v < pbase + size:
                return v - pbase + obase
        return -1

    def to_port(self, v):
        if not v:
            return 0
        for obase, pbase, size in self.bases():
            if obase <= v < obase + size:
                return v - obase + pbase
        raise Fail(f'{v:#x} is in neither heap')

    def messages(self, what):
        out = ctypes.create_string_buffer(256)
        self.probe.probe_sl_message(out)
        a, c = self.message, out.value.decode('latin-1')
        self.message = ''
        self.said += bool(a)
        if a != c:
            self.fail(f'{what}: GeneralMsg: original {a!r}, port {c!r}')

    def compare(self, what):
        o = self.o
        for pair, name in ((self.sys, 'systemHeap'), (self.gui, 'guiHeap')):
            orig, port = self.fields(pair)
            if orig != port:
                self.fail(f'{what}: {name}\'s fields: original {orig}, port {port}')
            base, size = o.r32(pair[0] + 4), o.r32(pair[0] + 0xc)
            a, c = (bytearray(x) for x in self.memory(pair, base, size))
            # A free block's contents past its links: what was there before (the original reads AlphaPal.ini
            # through a systemHeap block it frees; the port's fast files read outside the heaps).
            at, end = o.r32(pair[0] + 0x1c), o.r32(pair[0] + 0x20)
            while at < end:
                n = o.r32(at)
                if n & ~1 == 0:
                    break
                if not n & 1:
                    lo, hi = at + 16 - base, at + (n & ~1) - base
                    if hi > lo:
                        a[lo:hi] = c[lo:hi] = bytes(hi - lo)
                at += n & ~1
            if a != c:
                k = next(i for i in range(size) if a[i] != c[i])
                self.fail(f'{what}: {name}\'s memory at {base + k:#x}: original {a[k]:#x}, port {c[k]:#x}')

    # --- the calls ---
    def tga(self, name, what):
        o, p = self.o, self.probe
        o.call(FROM_TGA, ecx=self.app, stack_args=(self.cstr(name),), count=2_000_000_000)
        out = (U64 * 3)()
        p.probe_sl_tga(name.encode('latin-1'), out)
        orig = [o.r32(PALETTE_RGB), o.r32(GLOBAL_ENTRIES), o.r32(GLOBAL_FIRST)]
        port = [self.from_port(out[0]), out[1], out[2]]
        if orig != port:
            self.fail(f'{what}: the palette held, its count and first: original {orig}, port {port}')
        self.messages(what)
        table, special = ctypes.create_string_buffer(ALPHA_COLORS * 256), ctypes.create_string_buffer(ALPHA_COLORS)
        p.probe_alpha_table_get(table, special)
        if o.read(ALPHA_TABLE, ALPHA_COLORS * 256) != table.raw or o.read(SPECIAL_COLOR, ALPHA_COLORS) != special.raw:
            self.fail(f'{what}: the blend table differs')
        self.compare(what)

    def art(self, name, what):
        a = self.call(FROM_ART, args=(self.cstr(name),))
        c = self.from_port(self.probe.probe_sl_art(name.encode('latin-1')))
        if a != c:
            self.fail(f'{what}: GetPaletteFromArt: original {a:#x}, port {c:#x}')
        self.messages(what)
        self.compare(what)
        return a

    def palette(self, kind, what, name='', colors=bytes(0x300)):
        o, p = self.o, self.probe
        self.gdi.clear()
        if kind == 0:
            a = self.call(FROM_GIF, args=(self.cstr(name),))
        else:
            at = o.alloc(0x300)
            o.write(at, colors)
            a = self.call(FROM_RAM if kind == 1 else SMACK_FROM_RAM, args=(at,))
        entries = ctypes.create_string_buffer(0x400)
        c = p.probe_sl_palette(kind, name.encode('latin-1'), colors, entries)
        made = [g for g in self.gdi if g[0] == 'CreatePalette']
        if len(made) > 1:
            self.fail(f'{what}: the original made {len(made)} palettes')
        if (a != 0) != (c >= 0):
            self.fail(f'{what}: a palette made: original {a:#x}, port {c}')
        if made:
            _, version, count, got = made[0]
            if version != 0x300 or count != c or got != entries.raw[:4 * max(c, 0)]:
                self.fail(f'{what}: the palette\'s entries differ (original version {version:#x} count {count}, '
                          f'port {c})')
        self.messages(what)
        self.compare(what)

    def dib(self, w, h, info, what):
        o, p = self.o, self.probe
        self.gdi.clear()
        refs = o.alloc(12)
        o.write(refs, struct.pack('<III', info, 0x11111111, 0x22222222))
        a = s32(self.call(CREATE_DIB, args=(w & 0xffffffff, h & 0xffffffff, refs, refs + 4, refs + 8)))
        pinfo, made = U64(self.to_port(info)), I32()
        c = p.probe_sl_dib(w, h, ctypes.byref(pinfo), ctypes.byref(made))
        oinfo, obitmap, obits = struct.unpack('<III', o.read(refs, 12))
        cinfo = self.from_port(pinfo.value)
        if (a, oinfo) != (c, cinfo):
            self.fail(f'{what}: createDIBSection: original {a} (header {oinfo:#x}), port {c} (header {cinfo:#x})')
        if a in (0, 2):
            orig_made = 1 if obitmap and obits == 0x7fff0000 else (0 if not obitmap and not obits else -2)
            if orig_made != made.value:
                self.fail(f'{what}: the bitmap made: original {orig_made}, port {made.value}')
            sections = [g for g in self.gdi if g[0] == 'CreateDIBSection']
            if len(sections) != 1 or sections[0][1:5] != (0x6000, 1, 0, 0):
                self.fail(f'{what}: CreateDIBSection\'s call: {sections}')
        self.compare(what)
        return oinfo

    def parse(self, line, index, size, what):
        o, p = self.o, self.probe
        raw = line.encode('latin-1')
        la = o.alloc(len(raw) + 1)
        o.write(la, raw + b'\0')
        wa = o.alloc(0x200)
        o.write(wa, b'\xcc' * 0x200)
        a = s32(o.call(PARSE_WORD, stack_args=(la, index, wa, size)))
        word = ctypes.create_string_buffer(b'\xcc' * 0x200, 0x200)
        c = p.probe_sl_parse(raw, index, word, size)
        if (a, o.read(wa, 0x200)) != (c, word.raw):
            self.fail(f'{what}: parseCommandLine({line!r}, {index}, {size}): original {a} '
                      f'{o.read(wa, 0x40)!r}, port {c} {word.raw[:0x40]!r}')


def tga_file(r, size):
    return bytes(r.randrange(256) for _ in range(size))


def gif_file(r, local):
    """A GIF's start: its header (flags at 0xa: a global table of 256), the table, a first picture's descriptor
    (flags at +9: its own table of 2 to 256 or none) and that table, then a few bytes."""
    head = bytearray(b'GIF89a' + bytes(7))
    head[0xa] = 0x87 | (r.randrange(8) << 4)
    body = bytes(r.randrange(256) for _ in range(0x300))
    desc = bytearray(10)
    desc[0] = 0x2c
    if local:
        desc[9] = 0x80 | r.randrange(8)
    table = bytes(r.randrange(256) for _ in range(3 << ((desc[9] & 7) + 1))) if local else b''
    return bytes(head) + body + bytes(desc) + table + bytes(r.randrange(256) for _ in range(r.randrange(0, 40)))


WORDS = ['a', '-mission', '5', 'x.pak', '\tb', 'longerword', '']


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    seed = int(sys.argv[2]) if len(sys.argv) > 2 else 75
    r = random.Random(seed)
    counts = dict(tga=0, art=0, gif=0, ram=0, dib=0, parse=0)
    with tempfile.TemporaryDirectory(prefix='mcg-pal-') as folder, \
            tempfile.TemporaryDirectory(prefix='mcg-pal2-') as other:
        try:
            t = Palettes(folder)
            names = []
            for k in range(8):  # TGAs: the color map's size, longer, empty
                size = r.choice((0x312, 0x312, 0x313, 0x400, 0x2000, 0))
                (Path(folder) / f't{k}.tga').write_bytes(tga_file(r, size))
                names.append(f't{k}.tga')
            (Path(other) / 'own.tga').write_bytes(tga_file(r, 0x500))
            names.append(f'{other}/own.tga')  # found only by the name as given
            names.append('missing.tga')
            (Path(folder) / 'huge.tga').write_bytes(tga_file(r, GUI_HEAP_SIZE + 0x1000))
            gifs = []
            for k in range(6):
                (Path(folder) / f'g{k}.gif').write_bytes(gif_file(r, k % 2))
                gifs.append(f'g{k}.gif')
            (Path(folder) / 'empty.gif').write_bytes(b'')
            gifs += ['empty.gif', 'missing.gif']
            infos = []
            held = []
            for k in range(rounds):
                what = f'round {k}'
                kind = r.choice((0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 5)) if k >= 3 else (0, 0, 1)[k]
                if kind == 0:  # (InitAlphaLookup takes the original seconds: fewer of these)
                    name = 'huge.tga' if k == 0 else r.choice(names)  # too big for the heap first
                    t.tga(name, f'{what}: activatePaletteFromTGA({name!r})')
                    counts['tga'] += 1
                elif kind == 1:
                    name = 'huge.tga' if k == 2 else r.choice(names)
                    got = t.art(name, f'{what}: GetPaletteFromArt({name!r})')
                    counts['art'] += 1
                    if got:
                        held.append(got)
                    if held and r.random() < 0.5:  # its block given back (the caller's job)
                        b = held.pop(r.randrange(len(held)))
                        t.call(0x00648230, ecx=t.sys[0], args=(b,))
                        t.probe.probe_heap_free(t.sys[1], b)
                        t.compare(f'{what}: a palette from art freed')
                elif kind == 2:
                    name = r.choice(gifs)
                    t.palette(0, f'{what}: CreatePaletteFromGIF({name!r})', name=name)
                    counts['gif'] += 1
                elif kind == 3:
                    six = r.random() < 0.5
                    colors = bytes(r.randrange(64 if six else 256) for _ in range(0x300))
                    smack = r.randrange(2)
                    t.palette(1 + smack, f'{what}: Create{"Smack" if smack else ""}PaletteFromRAM', colors=colors)
                    counts['ram'] += 1
                elif kind == 4:
                    w = r.choice((0, 1, 7, 64, 640, -5, 0x20000))
                    h = r.choice((0, 1, 9, 480, -480, 0x20000))
                    info = r.choice(infos) if infos and r.random() < 0.5 else 0
                    got = t.dib(w, h, info, f'{what}: createDIBSection({w}, {h}, header {info:#x})')
                    if got and got not in infos:
                        infos.append(got)
                    counts['dib'] += 1
                else:
                    n = r.randrange(0, 5)
                    line = ''.join(r.choice((' ', '  ', '\t', ' \t')) + r.choice(WORDS) for _ in range(n))
                    if r.random() < 0.5:
                        line = line.lstrip()
                    index, size = r.randrange(4), r.choice((0, 1, 2, 5, 11, 64))
                    t.parse(line, index, size, f'{what}')
                    counts['parse'] += 1
        except Fail as e:
            finish(False, f'FAIL: {e}')
    finish(True, f'OK: {rounds} calls ({", ".join(f"{v} {k}" for k, v in counts.items())}; {t.said} with '
                 f'GeneralMsg): the port matched the original')


if __name__ == '__main__':
    main()
