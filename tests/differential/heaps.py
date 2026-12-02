"""The original's heaps in the emulator, beside the port's (docs/heaps.md), for the heap, sort and queue tests.

VirtualAlloc's reservations come from a region of their own, each at the next 64 KB, and the port's heap is given
the same address, so both heaps' memory must match byte for byte.
"""
import ctypes
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import Original, load_probe  # noqa: E402

U32, I32 = ctypes.c_uint32, ctypes.c_int32
P = ctypes.c_void_p

# UserHeap and HeapManager.
CTOR, INIT, DESTROY, HM_DESTROY = 0x00647cd0, 0x00647d40, 0x00647f00, 0x00646f50
MALLOC, FREE, CALLOC = 0x00648020, 0x00648230, 0x006483b0
TOTAL_CORE_LEFT, CORE_LEFT, WALK, LAST_ERROR = 0x00647f70, 0x00647fd0, 0x006483c0, 0x00648670
CREATE, COMMIT, DECOMMIT, GET_PTR = 0x006470b0, 0x00647130, 0x00647290, 0x00647070
TEXT_TO_LONG, LONG_TO_TEXT = 0x00648990, 0x00648a90
# What they call.
VIRTUAL_ALLOC, VIRTUAL_FREE, GET_SYSTEM_INFO, GET_LAST_ERROR, DEBUG_STRING = (0x0077a084, 0x0077a0a8, 0x0077a0d0,
                                                                              0x0077a080, 0x0077a0e0)
CRT_MALLOC, CRT_FREE, NEW, DELETE = 0x0075f870, 0x0075f8e4, 0x007602a4, 0x007602b2
ERROR_HANDLER = 0x0078def4
SYSTEM_HEAP, OBJECT_CACHE = 0x007aaf8c, 0x007e3738

RESERVE = 0x20000000  # VirtualAlloc's region in the emulator
RESERVE_SIZE = 0x08000000

SIGNATURES = {
    'probe_heap_hooks': ([], None),
    'probe_heap_output': ([], ctypes.c_char_p),
    'probe_heap_output_clear': ([], None),
    'probe_heap_new': ([], P),
    'probe_heap_delete': ([P], None),
    'probe_heap_init': ([P, U32, U32, ctypes.c_char_p], I32),
    'probe_heap_create': ([P, U32, U32], I32),
    'probe_heap_commit': ([P, U32], I32),
    'probe_heap_decommit': ([P, U32], I32),
    'probe_heap_has_ptr': ([P], I32),
    'probe_heap_destroy': ([P], None),
    'probe_heapmanager_destroy': ([P], None),
    'probe_heap_malloc': ([P, U32], U32),
    'probe_heap_free': ([P, U32], I32),
    'probe_heap_total_core_left': ([P], U32),
    'probe_heap_core_left': ([P], U32),
    'probe_heap_walk': ([P, I32, I32], None),
    'probe_heap_last_error': ([P], I32),
    'probe_heap_calloc': ([P, U32], P),
    'probe_heap_memory': ([P], P),
    'probe_heap_poke': ([P, U32, U32], None),
    'probe_heap_fields': ([P, ctypes.POINTER(U32)], None),
    'probe_text_to_long': ([ctypes.c_char_p], U32),
    'probe_long_to_text': ([ctypes.c_char_p, I32, U32], I32),
    'probe_set_heaps': ([P, P], None),
}


def s32(v):
    v &= 0xffffffff
    return v - (1 << 32) if v & 0x80000000 else v


class Heaps:
    """The emulator with the heaps' calls stood in for, and the probe."""

    def __init__(self):
        self.probe = load_probe()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.probe.probe_heap_hooks()
        o = self.o = Original()
        o.uc.mem_map(RESERVE, RESERVE_SIZE)
        self.next_reserve = RESERVE
        self.output = []
        o.stub_import(VIRTUAL_ALLOC, self.virtual_alloc, 16)
        o.stub_import(VIRTUAL_FREE, lambda o: 1, 12)
        o.stub_import(GET_SYSTEM_INFO, self.system_info, 4)
        o.stub_import(GET_LAST_ERROR, lambda o: 0, 0)
        o.stub_import(DEBUG_STRING, lambda o: self.output.append(self.cstr_at(o.arg(0))), 4)
        o.stub_import(ERROR_HANDLER, self.error_handler, 0)
        for addr in (CRT_MALLOC, NEW):
            o.stub_function(addr, lambda o: o.alloc(max(o.arg(0), 1)))
        for addr in (CRT_FREE, DELETE):
            o.stub_function(addr, lambda o: 0)

    # Stand-ins.
    def virtual_alloc(self, o):
        addr, size, kind = o.arg(0), o.arg(1), o.arg(2)
        if kind == 0x2000:  # reserve
            a = self.next_reserve
            self.next_reserve += (size + 0xffff) & ~0xffff
            if self.next_reserve > RESERVE + RESERVE_SIZE:
                raise SystemExit('heaps.py: out of reservation room')
            return a
        return addr  # commit, where asked

    def system_info(self, o):
        o.write(o.arg(0), bytes(0x24))
        o.u32(o.arg(0) + 4, 0x1000)  # dwPageSize
        return 0

    def error_handler(self, o):
        line = f'ERR {o.arg(0):08X} ' + (self.cstr_at(o.arg(1)) if o.arg(1) else '(null)')
        self.output.append(line + ('|+' if o.arg(2) else '|'))
        return 0

    def cstr_at(self, addr):
        out = bytearray()
        while True:
            chunk = self.o.read(addr + len(out), 64)
            if 0 in chunk:
                out += chunk[:chunk.index(0)]
                return out.decode('latin-1')
            out += chunk

    def cstr(self, text):
        b = text.encode('latin-1') + b'\0'
        a = self.o.alloc(len(b))
        self.o.write(a, b)
        return a

    # Calls on both sides.
    def call(self, addr, ecx=0, args=()):
        return self.o.call(addr, ecx=ecx, stack_args=args)

    def new_heap(self):
        """A constructed UserHeap on each side: (original's address, port's pointer)."""
        h = self.o.alloc(0x40)
        self.call(CTOR, ecx=h)
        return h, self.probe.probe_heap_new()

    def init(self, pair, size, name):
        h, p = pair
        address = self.next_reserve
        a = s32(self.call(INIT, ecx=h, args=(size, self.cstr(name) if name is not None else 0)))
        b = self.probe.probe_heap_init(p, address, size, name.encode('latin-1') if name is not None else None)
        return a, b, address

    def fields(self, pair):
        h, p = pair
        o = self.o
        orig = [o.r32(h + off) for off in (0x08, 0x0c, 0x10, 0x1c, 0x20, 0x24, 0x28, 0x2c, 0x30)]
        orig.append(int(o.r32(h + 0x34) != 0))
        port = (U32 * 10)()
        self.probe.probe_heap_fields(p, port)
        return orig, list(port)

    def memory(self, pair, address, size):
        p = pair[1]
        return self.o.read(address, size), ctypes.string_at(self.probe.probe_heap_memory(p), size)

    def port_output(self):
        text = self.probe.probe_heap_output().decode('latin-1')
        self.probe.probe_heap_output_clear()
        return text

    def orig_output(self):
        text = ''.join(self.output)
        self.output.clear()
        return text


FIELD_NAMES = ('memReserved', 'totalSize', 'committedSize', 'heapStart', 'heapEnd', 'firstNearBlock', 'heapSize',
               'mallocFatals', 'heapState', 'named')
