"""The original's PacketFile and FitIniFile in the emulator, and the port's through the probe, for the packet file
and FIT tests (on top of fastfiles.py's Both). docs/packetfile.md, docs/fit.md."""
import ctypes

from fastfiles import Both, s32

PAK_CTOR, PAK_OPEN, PAK_CREATE, PAK_CLOSE = 0x0064d110, 0x0064d170, 0x0064d1d0, 0x0064d1f0
PAK_SEEK, PAK_READ, PAK_READ_PACKED, PAK_OFFSET = 0x0064d430, 0x0064d250, 0x0064d3a0, 0x0064d210
PAK_INC, PAK_DEC, PAK_RESERVE, PAK_WRITE, PAK_WRITE_IN_PLACE = 0x0064d4e0, 0x0064d500, 0x0064d570, 0x0064d620, 0x0064d980
PAK_INSERT = 0x0064d7f0
FILE_OPEN_CHILD, FILE_READ, FILE_CLOSE, FILE_CTOR = 0x00645780, 0x00646010, 0x006459e0, 0x00645400
SYSTEM_HEAP, LZ_PACKET_BUFFER, LZ_PACKET_SIZE, FATAL = 0x007aaf8c, 0x007d8f98, 0x0078dfb0, 0x00644180

I32, U32, P, S = ctypes.c_int32, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_char_p
SIGNATURES = {
    'probe_pak_new': ([], P), 'probe_pak_delete': ([P], None), 'probe_pak_open': ([P, S, I32], I32),
    'probe_pak_create': ([P, S], I32), 'probe_pak_close': ([P], None), 'probe_pak_seek': ([P, I32], I32),
    'probe_pak_read': ([P, I32, S], I32), 'probe_pak_read_packed': ([P, I32, S], I32),
    'probe_pak_offset': ([P, I32, ctypes.POINTER(I32)], U32), 'probe_pak_step': ([P, I32], None),
    'probe_pak_reserve': ([P, I32, I32], None), 'probe_pak_write': ([P, I32, S, I32, I32], I32),
    'probe_pak_write_in_place': ([P, I32, S], I32), 'probe_pak_insert': ([P, I32, S, I32, I32], I32),
    'probe_pak_fields': ([P, ctypes.POINTER(I32)], None), 'probe_lz_packet_buffer_size': ([], U32),
    'probe_file_open_child': ([P, P, U32, I32], I32), 'probe_file_read': ([P, S, I32], I32),
    'probe_file_new': ([], P), 'probe_file_delete': ([P], None), 'probe_file_close': ([P], None),
    'probe_file_last_error': ([], U32),
}


class Packs(Both):
    def __init__(self):
        super().__init__()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o = self.o
        # systemHeap: a UserHeap whose +0x28 is set, as the game's is once it runs (reserve checks it).
        heap = o.alloc(0x100)
        o.u32(heap + 0x28, 1)
        o.u32(SYSTEM_HEAP, heap)

        def fatal(o):
            raise SystemExit(f'FAIL: the original called Fatal({o.arg(0):#x}, {self.text(o.arg(1))!r})')
        o.stub_function(FATAL, fatal)

    def text(self, addr):
        out = bytearray()
        while addr and len(out) < 4096:
            c = self.o.read(addr + len(out), 1)[0]
            if not c:
                break
            out.append(c)
        return out.decode('latin-1')

    def port_pak_fields(self, f):
        out = (I32 * 13)()
        self.probe.probe_pak_fields(f, out)
        v = list(out)
        # The getters must give the fields: num, current, unpacked size, packed size, type.
        if v[8:] != [v[0], v[1], v[5], v[2], v[4]]:
            raise SystemExit(f'FAIL: the port\'s getters {v[8:]} are not its fields {v[:8]}')
        # In the original's order: num, current, size, base, type, unpacked, the table (pointer), usesCheckSum.
        return [v[0], v[1], v[2], v[3], v[4], v[5], v[7], v[6]]

    def orig_fields_ordered(self, f):
        o = self.o
        return [s32(o.r32(f + 0x4c)), s32(o.r32(f + 0x50)), s32(o.r32(f + 0x54)), s32(o.r32(f + 0x58)),
                s32(o.r32(f + 0x5c)), s32(o.r32(f + 0x60)), int(o.r32(f + 0x64) != 0), s32(o.r32(f + 0x68))]

    def compare_pak(self, f, pf, what, skip=()):
        a, c = self.orig_fields_ordered(f), self.port_pak_fields(pf)
        for k in skip:
            a[k] = c[k] = None
        if a != c:
            names = ('numPackets', 'currentPacket', 'packetSize', 'packetBase', 'packetType', 'packetUnpackedSize',
                     'seekTable', 'usesCheckSum')
            diff = {names[k]: (a[k], c[k]) for k in range(len(a)) if a[k] != c[k]}
            raise SystemExit(f'FAIL: {what}: fields (original, port) {diff}')


FIT_CTOR, FIT_OPEN, FIT_OPEN_CHILD, FIT_CREATE, FIT_CLOSE, FIT_SEEK_BLOCK = (0x00649090, 0x00649ed0, 0x00649f10,
                                                                           0x00649f40, 0x00649f50, 0x00649f70)
# readIdFloat, Long, Boolean, Short, Char, ULong, UShort, UChar (the probe's kinds 0..7).
FIT_READ_ID = (0x0064a050, 0x0064a190, 0x0064a2c0, 0x0064a3e0, 0x0064a510, 0x0064a640, 0x0064a770, 0x0064a8a0)
ID_KINDS = {'f': 0, 'l': 1, 'b': 2, 's': 3, 'c': 4, 'ul': 5, 'us': 6, 'uc': 7}
# readIdFloatArray, Long, ULong, Short, UShort, Char, UChar, and their getId...ArrayElements (kinds 0..6).
FIT_READ_ARRAY = (0x0064ac70, 0x0064ae40, 0x0064b010, 0x0064b1e0, 0x0064b3c0, 0x0064b590, 0x0064b760)
FIT_ARRAY_ELEMENTS = (0x0064b930, 0x0064ba20, 0x0064bb10, 0x0064bc00, 0x0064bcf0, 0x0064bde0, 0x0064bed0)
ARRAY_KINDS = {'f': 0, 'l': 1, 'ul': 2, 's': 3, 'us': 4, 'c': 5, 'uc': 6}
ARRAY_SIZES = (4, 4, 4, 2, 2, 1, 1)
FIT_READ_STRING, FIT_STRING_LENGTH = 0x0064aa30, 0x0064ab50
# writeIdFloat, Boolean, Long, Short, Char, ULong, UShort, UChar, String, writeBlock (the probe's kinds 0..9).
FIT_WRITE = (0x0064c010, 0x0064c070, 0x0064c0e0, 0x0064c130, 0x0064c190, 0x0064c1f0, 0x0064c240, 0x0064c2a0,
             0x0064c300, 0x0064bfc0)
# writeIdUShortArray, LongArray, FloatArray, UCharArray (kinds 0..3).
FIT_WRITE_ARRAY = (0x0064c350, 0x0064c450, 0x0064c540, 0x0064c640)
# textToFloat, Long, Short, Char, ULong, UShort, UChar, booleanToLong (kinds 0..7).
FIT_TEXT_TO = (0x00649490, 0x006494b0, 0x006495d0, 0x006496e0, 0x006497d0, 0x006498f0, 0x00649a00, 0x00649af0)
# floatToText, longToTextDec, Hex, shortToTextDec, Hex, byteToTextDec, Hex (kinds 0..6).
FIT_TO_TEXT = (0x00649bc0, 0x00649c30, 0x00649ca0, 0x00649d10, 0x00649d80, 0x00649df0, 0x00649e60)
FIT_NEXT_WORD, FIT_COPY_STRING = 0x006491a0, 0x0064a9d0

FIT_SIGNATURES = {
    'probe_fit_new': ([], P), 'probe_fit_delete': ([P], None), 'probe_fit_open': ([P, S, I32], I32),
    'probe_fit_open_child': ([P, P, U32], I32), 'probe_fit_create': ([P, S], I32), 'probe_fit_close': ([P], None),
    'probe_fit_seek_block': ([P, S], I32), 'probe_fit_fields': ([P, ctypes.POINTER(I32)], None),
    'probe_fit_block': ([P, I32, S], U32), 'probe_fit_read_id': ([P, I32, S, S], I32),
    'probe_fit_read_array': ([P, I32, S, S, U32], I32), 'probe_fit_array_elements': ([P, I32, S], U32),
    'probe_fit_read_string': ([P, S, S, U32], I32), 'probe_fit_string_length': ([P, S], I32),
    'probe_fit_write': ([P, I32, S, U32, S], I32), 'probe_fit_write_array': ([P, I32, S, S, U32], I32),
    'probe_fit_text_to': ([I32, S], U32), 'probe_fit_to_text': ([I32, S, U32, U32], I32),
    'probe_fit_next_word': ([S, S, U32, ctypes.POINTER(I32)], I32), 'probe_fit_copy_string': ([S, S, U32], I32),
}


class Fits(Packs):
    def __init__(self):
        super().__init__()
        for name, (args, res) in FIT_SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res

    def fit_fields(self, f):
        o = self.o
        table, cur = o.r32(f + 0x50), o.r32(f + 0x54)
        return [s32(o.r32(f + 0x4c)), (cur - table) // 0x38 if cur else -1, s32(o.r32(f + 0x58)),
                s32(o.r32(f + 0x5c))]

    def port_fit_fields(self, f):
        out = (I32 * 4)()
        self.probe.probe_fit_fields(f, out)
        return list(out)

    def compare_fit(self, f, pf, what):
        a, c = self.fit_fields(f), self.port_fit_fields(pf)
        if a != c:
            names = ('totalBlocks', 'block', 'blockOffset', 'blockSize')
            raise SystemExit(f'FAIL: {what}: fields (original, port) '
                             f'{ {names[k]: (a[k], c[k]) for k in range(4) if a[k] != c[k]} }')
