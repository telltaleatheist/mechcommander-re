"""The screenshot writers (writeTGA8Bit, writeTGA) against the original x86: the files' bytes (docs/pictures.md).

    .venv/bin/python tests/differential/test_screenshots.py [files]

Random pictures (sizes 0, 1, odd, whole 640x480 screens, and negative ones that write no pixels) with random palettes of 256
colors and of fewer (the original reads past them: zeros on its side, as the port reads, FIX (A)). Each written by the original into the test's folder (its Win32 file calls run against the real disk) and by the port
into a write folder inside it: the two files compared byte for byte, and the port's must be in the write folder
and nowhere else (FIX (A): screenshots go in the player's write folder, never the game's).
"""
import ctypes
import random
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import winfiles  # noqa: E402
from fastfiles import scratch  # noqa: E402
from original import Original, finish, load_probe  # noqa: E402

WRITE_8BIT, WRITE_24BIT = 0x006b4fe0, 0x006b50d0
GAME_PALETTE = 0x007f09a8
I32, U32, P = ctypes.c_int32, ctypes.c_uint32, ctypes.c_void_p
SIGNATURES = {
    'probe_write_folder': ([ctypes.c_char_p], None),
    'probe_tga_palette': ([P, I32], None),
    'probe_write_tga': ([I32, ctypes.c_char_p, P, U32, U32], None),
}


def fail(what):
    finish(False, f'FAIL: {what}')


def main():
    files = int(sys.argv[1]) if len(sys.argv) > 1 else 200
    p = load_probe()
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(p, name)
        fn.argtypes, fn.restype = args, res
    o = Original()
    winfiles.install(o)
    folder = scratch('screenshots')  # the current folder: the original writes here
    write = folder / 'write'
    write.mkdir()
    p.probe_write_folder(str(write).encode())
    r = random.Random(38)
    opalette = o.alloc(16)
    orgb = o.alloc(0x400)
    oimage = o.alloc(640 * 480 + 16)
    o.u32(GAME_PALETTE, opalette)
    written = 0
    for k in range(files):
        which = r.randrange(2)
        # Each byte goes through File::writeByte and an emulated WriteFile: mostly small pictures, a few whole screens.
        width, height = r.choice(((r.randint(1, 160), r.randint(1, 120)), (0, r.randint(0, 5)), (1, 1),
                                  (r.randint(1, 9), r.randint(1, 9)), (r.randint(1, 640), r.randint(1, 20))))
        if k % 50 == 7:
            width, height = 640, 480
        if r.random() < 0.05:
            width, height = -r.randint(1, 5), r.randint(1, 5)  # a negative size: no pixels
        n = max(0, width) * max(0, height)
        image = r.randbytes(n)
        colors = r.choice((256, 256, 256, r.randint(1, 255)))
        rgb = r.randbytes(colors * 3)
        o.write(orgb, rgb + bytes(0x400 - len(rgb)))  # zeros after the colors (FIX (A): the port reads 0 there)
        o.write(opalette, struct.pack('<hhI', colors, 0, orgb))
        o.write(oimage, image)
        name = f'scrn{k:04d}.tga'
        o.write(oimage + 640 * 480, name.encode() + b'\0')
        o.call((WRITE_8BIT, WRITE_24BIT)[which], stack_args=[oimage + 640 * 480, oimage, width & 0xffffffff,
                                                             height & 0xffffffff], count=200_000_000)
        prgb = ctypes.create_string_buffer(rgb, len(rgb))
        p.probe_tga_palette(prgb, colors)
        pimage = ctypes.create_string_buffer(image, max(1, n))
        p.probe_write_tga(which, name.encode(), pimage, width & 0xffffffff, height & 0xffffffff)
        what = f'{("writeTGA8Bit", "writeTGA")[which]} {width}x{height}, {colors} colors'
        a = (folder / name).read_bytes()
        if (folder / name).exists() and not (write / name).exists():
            fail(f'{what}: the port wrote no file in the write folder')
        b = (write / name).read_bytes()
        if a != b:
            i = next((j for j in range(min(len(a), len(b))) if a[j] != b[j]), min(len(a), len(b)))
            fail(f'{what}: the files differ first at byte {i} (lengths {len(a)}, {len(b)})')
        (folder / name).unlink()
        (write / name).unlink()
        written += 1
    leftovers = [f.name for f in folder.iterdir() if f.name != 'write']
    if leftovers:
        fail(f'files left in the test folder: {leftovers[:5]}')
    p.probe_write_folder(None)
    p.probe_tga_palette(None, 0)
    shutil.rmtree(folder, ignore_errors=True)
    finish(True, f'ok: {written:,} screenshots written the same as the original, each in the write folder')


if __name__ == '__main__':
    main()
