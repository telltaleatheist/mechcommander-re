"""The tactical map's pictures as generated TGAs (TacticalMap::init's 0x7406c0: its buttons, tabs and windows), each a
random size and random bytes, the same files for both sides."""
import random
import struct
import zlib

PREFIXES = [f'mfd{k}{c}' for k in ('cb', 'db', 'mb', 'tb', 'sb') for c in 'ghn']
NAMES = sorted({f'{p}{n:02d}.tga' for p in PREFIXES for n in range(8)} | {
    'mfdcbn07a.tga', 'mfdbwn00.tga', 'mfdcwn00.tga', 'mfdcwn01.tga', 'mfdcwn02.tga', 'mfdcwn03.tga', 'mfddwn00.tga',
    'mfdmts00.tga', 'mfdmts01.tga', 'mfdmts02.tga', 'mfdmts03.tga', 'mfdmwn00.tga', 'mfdmwn01.tga', 'mfdsts04.tga',
    'mfdsts05.tga', 'mfdswn01.tga'} | {f'mfd{k}ts{n:02d}.tga' for k in 'dbs' for n in (1, 2, 3)})


def tga(name, width=None, height=None):
    """A 256-color TGA of name's own size (or the given one): the header, 768 palette bytes, the pixels."""
    made = random.Random(zlib.crc32(name.encode()))
    pw, ph = width or 4 + made.randrange(20), height or 3 + made.randrange(16)
    head = bytearray(18)
    head[1], head[2], head[16] = 1, 1, 8
    struct.pack_into('<HHBhhhh', head, 3, 0, 256, 24, 0, 0, pw, ph)
    return bytes(head) + bytes(made.randrange(256) for _ in range(768 + pw * ph))

