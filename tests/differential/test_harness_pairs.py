"""The harness's pointer pairing (MC1-181): Objects.port_image names the port's pointers by the original's. A block the
port made for a call is paired with the original's the first time it is seen; if the port frees it (the probe's log of heapObjectFreed)
and makes another at the same address, the old pairing must not name the new block; one the port kept stays paired. Run on a stand-in with the port's image and the
original's memory given; no program is loaded.

    .venv/bin/python tests/differential/test_harness_pairs.py
"""
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import finish  # noqa: E402
from terrain import Fail  # noqa: E402
from test_gameobj import POINTERS, Objects  # noqa: E402


class Memory:
    def __init__(self, words):
        self.words = words

    def r32(self, addr):
        return self.words[addr]


class Port:
    def __init__(self, image, pointers):
        self.image, self.pointers, self.freed = image, pointers, []

    def probe_go_freed(self, out, size):
        for i, v in enumerate(self.freed):
            out[i] = v
        n, self.freed = len(self.freed), []
        return n

    def probe_go_get(self, port, buf, ptrs):
        buf.raw = self.image
        for i, v in enumerate(self.pointers):
            ptrs[i] = v


class Stand:
    """What port_image reads of the test: the pairs, the original's memory and the port's object."""
    port_image = Objects.port_image
    pair = Objects.pair
    unpair_lazy = Objects.unpair_lazy
    drain_freed = Objects.drain_freed

    def __init__(self, memory, pointers):
        self.o2p, self.p2o, self.lazy_pairs, self.freed = {0: 0, 0x1000: 0x9000}, {0: 0, 0x9000: 0x1000}, set(), set()
        self.o, self.probe = Memory(memory), Port(bytes(0x84), pointers)

    def size(self, addr):
        return 0x84


def image_of(stand, addr=0x1000):
    return struct.unpack_from('<I', stand.port_image(addr), POINTERS[1])[0]


def main():
    block = 0x7000
    ptrs = [0, block, 0, 0, 0, 0, 0]
    at = 0x1000 + POINTERS[1]
    try:
        # First sight: the original's block paired with the port's.
        s = Stand({0x1000 + off: 0 for off in POINTERS} | {at: 0x2000}, ptrs)
        if image_of(s) != 0x2000 or s.o2p.get(0x2000) != block:
            raise Fail(f'first sight: the image names {image_of(s):#x}, pairs {s.o2p}')
        s.probe.freed = [block]
        s.o.words[at] = 0x3000
        if image_of(s) != 0x3000 or s.o2p.get(0x3000) != block or 0x2000 in s.o2p:
            raise Fail(f'a block made again at {block:#x}: the image names {image_of(s):#x}, pairs {s.o2p}')
        # The port kept it (freed nothing) while the original made a new block: a real difference, which must show.
        s.o.words[at] = 0x6000
        if image_of(s) != 0x3000 or s.o2p.get(0x3000) != block or 0x6000 in s.o2p:
            raise Fail(f'a block kept while the original made a new one: the image names {image_of(s):#x}, not 0x3000')
        # A long-lived pairing (a mover, a type) the original no longer names is a difference, not a stale block.
        s.pair(0x4000, 0x8000)
        s.probe.pointers[1] = 0x8000
        s.o.words[at] = 0x5000
        if image_of(s) != 0x4000:
            raise Fail(f'a paired object the original names otherwise: the image names {image_of(s):#x}, not 0x4000')
    except Fail as e:
        finish(False, f'FAIL: {e}')
    finish(True, 'ok: port_image pairs a block the port made, re-pairs one the port freed and made again, and keeps a '
                 'block the port kept or a long-lived pairing so that a real difference still shows')


if __name__ == '__main__':
    main()
