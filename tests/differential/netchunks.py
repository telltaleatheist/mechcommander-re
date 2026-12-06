"""The hit chunks a network game sends (MC1-154): the original's MultiPlayer (0x007a9e2c) a block of the test's, its
real addWeaponHitChunk (0x00606040) run, and the port's real MultiPlayer (tests/probe_netchunks.cpp). The chunk
list is the test's to compare: the packed words, in the order they were sent."""
import ctypes

MPLAYER = 0x007a9e2c
MPLAYER_SIZE = 0x1500       # the chunk list's words end at +0x143c + 4 * 0x400
CHUNK_COUNT, CHUNK_WORDS, MAX_CHUNKS = 0x438, 0x43c, 0x400
U32 = ctypes.c_uint32
I32 = ctypes.c_int32
SIGNATURES = {'probe_nc_player': ([I32], None), 'probe_nc_server': ([I32], None), 'probe_nc_words': ([ctypes.POINTER(U32), I32], I32)}


def terrain_part(addr, first_block=0):
    """An id the hit chunk packs: the block (from first_block, up to 255), vertex and item numbers of a terrain part."""
    return 0x1000 + (first_block + (addr >> 4) % 50) * 0xc80 + (addr >> 8) % 400 * 8 + (addr >> 2) % 8


def quarter(x):
    """A damage in quarter points, as a chunk holds it."""
    return round(x * 4) / 4


def chunk_flag(rng, o, damage):
    """Whether a hit is sent: only in a network game (the original calls MPlayer), and a damage that packs."""
    return rng.choice((0, 1)) if o.r32(MPLAYER) and 0 <= damage <= 255 and damage == quarter(damage) else 0


def original_words(o, player):
    """The words the original's player holds, its list emptied."""
    n = o.r32(player + CHUNK_COUNT)
    words = [o.r32(player + CHUNK_WORDS + 4 * i) for i in range(min(n, MAX_CHUNKS))]
    o.u32(player + CHUNK_COUNT, 0)
    return n, words


def port_words(probe):
    out = (U32 * MAX_CHUNKS)()
    n = probe.probe_nc_words(out, MAX_CHUNKS)
    return n, [int(out[i]) for i in range(min(n, MAX_CHUNKS))]


def show_mismatch(o):
    """With MCG_NC_TRACE set: the two chunks DebugWeaponHitChunk (0x00663550) is handed when a packed chunk does not
    come back as it went in, printed (0x24 bytes each), instead of its dump."""
    import os
    if os.environ.get('MCG_NC_TRACE'):
        o.stub_function(0x00663550, lambda o: print('chunks', bytes(o.read(o.arg(0), 0x24)).hex(),
                                                    bytes(o.read(o.arg(1), 0x24)).hex(), flush=True) or 0, 8)
