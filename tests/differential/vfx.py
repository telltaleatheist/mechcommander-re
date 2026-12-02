"""The VFX drawing routines (vfxa.asm) in the emulator and the port's through the probe, for the VFX tests
(docs/vfx.md): two windows and four panes on each side, set the same."""
import ctypes
import struct

from original import Original, load_probe

PIXEL_WRITE, PIXEL_READ, LINE_DRAW = 0x0076cc4c, 0x0076cd27, 0x0076cdfd
PANE_WIPE, PANE_COPY = 0x0076f7cc, 0x0076f8ab
SHAPE_DRAW, SHAPE_LOOKASIDE, SHAPE_XLAT_DRAW = 0x0076d938, 0x0076de03, 0x0076de22
SHAPE_BOUNDS, SHAPE_ORIGIN, SHAPE_RESOLUTION, SHAPE_MINXY = 0x00771eeb, 0x00771f0d, 0x00771f30, 0x00771f64
SHAPE_PALETTE, SHAPE_COLORS, SHAPE_SET_COLORS = 0x00771f8e, 0x00771fd9, 0x00772021
SHAPE_COUNT, SHAPE_LIST = 0x0077206b, 0x0077207e
XLAT_TABLE = 0x007a995c

I32, U32, P = ctypes.c_int32, ctypes.c_uint32, ctypes.c_void_p
SIGNATURES = {
    'probe_vfx_window': ([I32, P, I32, I32], None), 'probe_vfx_pane': ([I32, I32, I32, I32, I32, I32], None),
    'probe_vfx_pixel_write': ([I32, I32, I32, I32], I32), 'probe_vfx_pixel_read': ([I32, I32, I32], I32),
    'probe_vfx_line_draw': ([I32, I32, I32, I32, I32, I32, ctypes.c_ssize_t], I32),
    'probe_vfx_line_points': ([ctypes.POINTER(I32), U32], U32),
    'probe_vfx_pane_wipe': ([I32, I32], I32), 'probe_vfx_pane_copy': ([I32, I32, I32, I32, I32, I32, I32], I32),
    'probe_vfx_shape_draw': ([I32, P, I32, I32, I32, I32], I32), 'probe_vfx_shape_lookaside': ([P], None),
    'probe_vfx_shape_info': ([P, I32, ctypes.POINTER(U32)], None), 'probe_vfx_shape_count': ([P], I32),
    'probe_vfx_shape_list': ([P, ctypes.POINTER(U32)], I32), 'probe_vfx_shape_palette': ([P, I32, P], None),
    'probe_vfx_shape_colors': ([P, I32, ctypes.POINTER(U32)], I32),
    'probe_vfx_shape_set_colors': ([P, I32, ctypes.POINTER(U32)], I32),
    'probe_vfx_shape_batch': ([P, I32, I32, P, ctypes.POINTER(I32), I32], None),
    'probe_table_register': ([P, U32], None), 'probe_table_forget': ([P], None),
    'probe_tables_stale': ([], U32), 'probe_tables_assert': ([I32], None),
}


class Table:
    """A shape table (or tile) for the port: in a buffer of exactly its size, registered as the game's loaders
    register theirs (FIX (A), docs/sprites.md "Damaged shapes"), forgotten on leaving the `with`."""

    def __init__(self, probe, data):
        for name in ('probe_table_register', 'probe_table_forget'):
            fn = getattr(probe, name)
            fn.argtypes, fn.restype = SIGNATURES[name]
        self.probe, self.size = probe, len(data)
        self.buf = ctypes.create_string_buffer(data, max(1, len(data)))
        probe.probe_table_register(self.buf, self.size)

    def __enter__(self):
        return self.buf

    def __exit__(self, *_):
        self.forget()

    def forget(self):
        self.probe.probe_table_forget(self.buf)


def stale_tables(probe):
    """How many tables were registered over one never forgotten (each a test bug; 0 expected)."""
    fn = probe.probe_tables_stale
    fn.argtypes, fn.restype = SIGNATURES['probe_tables_stale']
    return fn()


def s32(v):
    v &= 0xffffffff
    return v - (1 << 32) if v & 0x80000000 else v


class Vfx:
    def __init__(self, room=0x400000):
        self.probe = load_probe()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.o = Original()
        self.windows = [self.o.alloc(20) for _ in range(2)]
        self.panes = [self.o.alloc(20) for _ in range(4)]
        self.room = room
        self.obuf = [self.o.alloc(room) for _ in range(2)]
        self.pbuf = [ctypes.create_string_buffer(room) for _ in range(2)]
        self.size = [0, 0]

    def window(self, i, width, height, x_max=None, y_max=None):
        """Window i: a width by height buffer (its x_max and y_max may be set apart, for the edge cases)."""
        x_max = width - 1 if x_max is None else x_max
        y_max = height - 1 if y_max is None else y_max
        self.o.write(self.windows[i], struct.pack('<IiiII', self.obuf[i], x_max, y_max, 0, 0))
        self.probe.probe_vfx_window(i, self.pbuf[i], x_max, y_max)
        self.size[i] = max(0, width * height)

    def pane(self, i, window, x0, y0, x1, y1):
        self.o.write(self.panes[i], struct.pack('<Iiiii', self.windows[window], x0, y0, x1, y1))
        self.probe.probe_vfx_pane(i, window, x0, y0, x1, y1)

    def fill(self, i, data):
        """Both sides' buffer i set to the same bytes."""
        self.o.write(self.obuf[i], data)
        ctypes.memmove(self.pbuf[i], data, len(data))

    def buffers(self, i):
        n = self.size[i]
        return self.o.read(self.obuf[i], n), self.pbuf[i].raw[:n]

    def call(self, addr, *args, count=50_000_000):
        return s32(self.o.call(addr, stack_args=[a & 0xffffffff for a in args], count=count))


def first_difference(a, b, width):
    for i, (x, y) in enumerate(zip(a, b)):
        if x != y:
            return f'first at ({i % width}, {i // width}): original {x}, port {y}'
    return 'lengths differ'
