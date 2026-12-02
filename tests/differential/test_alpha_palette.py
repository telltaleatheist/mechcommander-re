"""The blend table (Vfx\\AlphaPalette.cpp) on both sides, against the original x86: InitAlphaLookup reads the game's
own AlphaPal.ini (from MISC.FST, as the game reads it) and builds AlphaTable for each of the game's palettes
(data\\palette\\*.pal) and for random ones, in 6-bit steps as the game's are and in 8-bit ones past them (the clamps);
the table and SpecialColor must match after each. Then FindClosest on random colors, in and out of range, against
each palette.

    .venv/bin/python tests/differential/test_alpha_palette.py [random palettes]
"""
import ctypes
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import FAST_FILES, FF_INIT, MAX_FAST_FILES, NUM_FAST_FILES, archives, s32  # noqa: E402
from fastfiles import SIGNATURES as FF_SIGNATURES  # noqa: E402
from original import HEAP, finish  # noqa: E402
from packfiles import Fits  # noqa: E402
from winfiles import fst_entries  # noqa: E402

I32, U32, P = ctypes.c_int32, ctypes.c_uint32, ctypes.c_void_p
INIT_ALPHA, FIND_CLOSEST = 0x006b51b0, 0x006b55d0
CFLTCVT_INIT = 0x0075f92b  # the runtime's float conversions, which its startup (_fpmath) sets up for sscanf's %f
ALPHA_TABLE, SPECIAL_COLOR, ALPHA_COLORS = 0x007f09d0, 0x008021d0, 0x118
PORT_HEAP = 0x20000000

SIGNATURES = {
    'probe_heap_new': ([], P),
    'probe_heap_init': ([P, U32, U32, ctypes.c_char_p], I32),
    'probe_set_heaps': ([P, P], None),
    'probe_alpha_init': ([ctypes.c_char_p], None),
    'probe_alpha_table_get': ([ctypes.c_char_p, ctypes.c_char_p], None),
    'probe_find_closest': ([ctypes.c_char_p, I32, I32, I32], I32),
}


def main():
    randoms = int(sys.argv[1]) if len(sys.argv) > 1 else 40
    b = Fits()
    o, p = b.o, b.probe
    for name, (args, res) in list(SIGNATURES.items()) + list(FF_SIGNATURES.items()):
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    o.uc.mem_map(HEAP + 0x1000000, 0x3000000)
    heap = p.probe_heap_new()
    if p.probe_heap_init(heap, PORT_HEAP, 0x800000, b'alpha palette test') != 0:
        finish(False, 'FAIL: the port\'s heap would not start')
    p.probe_set_heaps(heap, None)
    found = archives()
    slots = o.alloc(4)
    o.u32(FAST_FILES, slots)
    o.u32(NUM_FAST_FILES, 0)
    o.u32(MAX_FAST_FILES, 1)
    p.probe_fastfiles_setup(1)
    a = b.call(FF_INIT, args=(b.cstr(str(found['MISC.FST'])),))
    c = p.probe_fastfile_init(str(found['MISC.FST']).encode())
    if a != c:
        finish(False, f'FAIL: FastFileInit MISC.FST: original {a}, port {c}')

    # The game's palettes: 768 bytes of RGB after two 16-bit numbers.
    palettes = []
    ff = p.probe_ff_new()
    p.probe_ff_open(ff, str(found['MISC.FST']).encode())
    buf = ctypes.create_string_buffer(1 << 16)
    for _, _, size, name in fst_entries(found['MISC.FST']):
        if name.lower().endswith('.pal'):
            i = p.probe_ff_openfast(ff, name.encode('latin-1'))
            n = p.probe_ff_read(ff, i, buf, size)
            p.probe_ff_closefast(ff, i)
            if n >= 772:
                palettes.append((name, buf.raw[4:772]))
    p.probe_ff_close(ff)
    p.probe_ff_delete(ff)
    if not palettes:
        finish(False, 'FAIL: no palettes found in MISC.FST')
    r = random.Random(30)
    for k in range(randoms):
        top = 64 if k % 2 == 0 else 256
        palettes.append((f'random palette {k} (0 to {top - 1})', bytes(r.randrange(top) for _ in range(768))))

    b.call(CFLTCVT_INIT)
    opal = o.alloc(768)
    special = ctypes.create_string_buffer(ALPHA_COLORS)
    table = ctypes.create_string_buffer(ALPHA_COLORS * 256)
    lights = 0
    closest = 0
    for name, pal in palettes:
        o.write(opal, pal)
        o.write(ALPHA_TABLE, bytes(ALPHA_COLORS * 256))
        b.call(INIT_ALPHA, args=(opal,))
        p.probe_alpha_init(pal)
        p.probe_alpha_table_get(table, special)
        a, c = o.read(ALPHA_TABLE, ALPHA_COLORS * 256), table.raw
        if a != c:
            at = next(i for i in range(len(a)) if a[i] != c[i])
            finish(False, f'FAIL: InitAlphaLookup({name}): AlphaTable row {at >> 8}, screen color {at & 0xff}: '
                          f'original {a[at]}, port {c[at]}')
        if o.read(SPECIAL_COLOR, ALPHA_COLORS) != special.raw:
            finish(False, f'FAIL: InitAlphaLookup({name}): SpecialColor differs')
        lights = sum(special.raw)
        for _ in range(300):
            rgb = [r.choice((r.randrange(64), r.randrange(-300, 300), r.randrange(256))) for _ in range(3)]
            a = b.call(FIND_CLOSEST, args=(opal, *(v & 0xffffffff for v in rgb))) & 0xff
            c = p.probe_find_closest(pal, *rgb)
            closest += 1
            if a != c:
                finish(False, f'FAIL: FindClosest({name}, {rgb}): original {a}, port {c}')
    finish(True, f'ok: AlphaTable built from AlphaPal.ini ({lights} colors listed) for {len(palettes)} palettes '
                 f'({len(palettes) - randoms} of the game\'s), the same as the original; {closest:,} FindClosest '
                 f'calls the same')


if __name__ == '__main__':
    main()
