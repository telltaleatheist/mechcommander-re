"""The camera list against the original x86 (docs/camera.md, "The camera list"): CameraList made as Scenario::init
makes it, from every camera FIT the game's missions name (each mission's [CameraSystem]: "cameras" with a heap of
8191 bytes, the editor's scenario "editcam", 16384, which isn't on the disc) and from FITs of the test's own (four
cameras of both kinds, with and without view windows, a main window or not; too many; a missing block; a camera
whose block lacks a key). Then random calls (find, findNext, activate, activateAllReady, deactivate,
deactivateAll, changeCamera, renderView, update, the finds by id, object and availability, remove), then
removeAll, destroy and delete. Compared after each: the answer (a camera as its address in the cameras' heap), the
list's fields and its cameras in order, each camera's 0x100 bytes, the cameras' heap byte for byte (the cameras'
blocks aside: compared as fields) and its fields, and the view windows and main window made and let go.

The interface's windows are stood in on both sides: the original's constructors, aMainWindow::init and
setWindowCamera stubbed and the two vtables' slots it calls counted; the port's cameraHooks. A camera without a
view window is never activated: the original calls through its window with no null check (a fault).

    .venv/bin/python tests/differential/test_camera_list.py
"""
import ctypes
import random
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from drawing import CAMERA_POINTERS, Drawing  # noqa: E402
from fastfiles import FAST_FILES, FF_INIT, MAX_FAST_FILES, archives  # noqa: E402
from original import finish, load_probe  # noqa: E402
from terrain import I32, P, U32, Fail, s32  # noqa: E402

LIST_NEW, LIST_DELETE = 0x006b02f0, 0x00736820
LIST_VTABLE, CAMERA_LIST, CAMERA_PATH = 0x007841dc, 0x007f0948, 0x0079438c
CL = {'destroy': 0x006b0330, 'init': 0x006b03c0, 'remove': 0x006b09d0, 'find': 0x006b0a30, 'find_class': 0x006b0b20,
      'find_next': 0x006b0c10, 'remove_all': 0x006b0cc0, 'activate_all': 0x006b0d60, 'activate': 0x006b0dd0,
      'activate_class': 0x006b0ee0, 'deactivate_all': 0x006b1000, 'deactivate': 0x006b1050,
      'change_class': 0x006b1150, 'change': 0x006b1190, 'render_view': 0x006b11e0, 'update': 0x006b1260,
      'by_id': 0x006b12f0, 'by_object': 0x006b1340, 'next_available': 0x006b1390}
AOBJECT_CTOR, TITLE_CTOR, EMPTY_CTOR = 0x0060e440, 0x00618d60, 0x0061d670
MAIN_INIT, SET_WINDOW_CAMERA = 0x006ad940, 0x006ad820
VIEW_VTABLE, MAIN_VTABLE = 0x0078054c, 0x007803e4
FIND_ID, FIND_PART = 0x0068e6c0, 0x0068e720
NAMES = ('', 'CAM', 'Camera0', 'OBJECTCAMERA1', 'x')
# Its byte fields (backgroundColor, ready): the three bytes after each are padding, the heap's on the original.
BYTES = (0x48, 0xd4)

CAMERA_KEYS = '''f PixelScalar = 1.0
f ProjectionAngle = {angle}
f PositionX = {x}
f PositionY = {y}
f PositionZ = 0.0
l HazeLevel = -14
l HazeInc = 2
l CameraScale = {scale}
uc BackgroundColor = 0
uc Ready = {ready}
l partNumber = {part}
l objectClassId = 1
f CamDistance = 150.0
f DistanceFactor = 75.0
f CamSpeed = 90.0
l SwoopyCamOff = 1
l ScrollyCam = {scrolly}
f SpeedFactor = 500.0
f DistanceThreshold = 20.0
f JumpThreshold = 200.0
f MinScrollSpeed = 100.0
'''


def camera_block(rng, name, window=None, main=None, ready=1, drop=None):
    keys = CAMERA_KEYS.format(angle=rng.choice((30.0, 45.0, 22.5)), x=rng.choice((0.0, 120.0, -300.0)),
                              y=rng.choice((0.0, 64.0)), scale=rng.choice((100, 1)), ready=ready,
                              part=rng.choice((0, 2, 512)), scrolly=rng.choice((0, 1)))
    if window:
        keys += 'ul WindowLeft = {}\nul WindowTop = {}\nul WindowRight = {}\nul WindowBottom = {}\n'.format(*window)
        if main is not None:
            keys += f'l MainWindow = {main}\n'
    if drop:
        keys = '\n'.join(k for k in keys.splitlines() if f' {drop} ' not in k) + '\n'
    return f'[{name}]\n{keys}\n'


def own_fits(rng):
    """(name, text, all its cameras have a window) for the test's own camera FITs."""
    w = [(70, 30, 570, 362), (0, 0, 100, 100), (10, 20, 330, 260)]
    fits = []
    # Four windowed cameras: both kinds, a main window or not, ready or not.
    body = '[CameraInfo]\nul NumCameras = 4\n\n' + camera_block(rng, 'Camera0', w[0], 1) + \
        camera_block(rng, 'ObjectCamera1', w[1], 0) + camera_block(rng, 'Camera2', w[2], ready=0) + \
        camera_block(rng, 'ObjectCamera3', w[0], 1, ready=0)
    fits.append(('tcams4', body, True))
    # Cameras without view windows (never activated).
    body = '[CameraInfo]\nul NumCameras = 3\n\n' + camera_block(rng, 'Camera0') + \
        camera_block(rng, 'ObjectCamera1') + camera_block(rng, 'Camera2', w[1], 1)
    fits.append(('tcamsnw', body, False))
    # Too many, a missing block, a block missing a key.
    fits.append(('tcams5', '[CameraInfo]\nul NumCameras = 5\n\n' + camera_block(rng, 'Camera0', w[0], 1), True))
    fits.append(('tcamgap', '[CameraInfo]\nul NumCameras = 2\n\n' + camera_block(rng, 'Camera0', w[0], 1), True))
    fits.append(('tcambad', '[CameraInfo]\nul NumCameras = 2\n\n' + camera_block(rng, 'Camera0', w[0], 1) +
                 camera_block(rng, 'Camera1', w[1], 0, drop='CameraScale'), True))
    return [(n, 'FITini\n\n' + t + 'FITend\n', a) for n, t, a in fits]


def mission_camera_systems():
    """Each distinct (CameraFileName, CameraHeapSize) the missions' FITs name, with the missions naming it."""
    probe = load_probe()
    probe.probe_lzdecomp.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_uint32]
    probe.probe_lzdecomp.restype = ctypes.c_int32
    data = open(archives()['MISSION.FST'], 'rb').read()
    seen = {}
    for i in range(struct.unpack_from('<i', data, 0)[0]):
        off, size, real = struct.unpack_from('<iii', data, 4 + i * 0x106)
        name = data[4 + i * 0x106 + 12:4 + (i + 1) * 0x106].split(b'\0')[0].decode('latin-1')
        if not name.lower().endswith('.fit'):
            continue
        src = data[off:off + size]
        if size != real:
            dest = ctypes.create_string_buffer(real + 16)
            n = probe.probe_lzdecomp(dest, src, len(src))
            src = dest.raw[:n]
        m = re.search(r'\[CameraSystem\](.*?)(\n\s*\[|FITend)', src.decode('latin-1'), re.S)
        if not m:
            continue
        heap = re.search(r'CameraHeapSize\s*=\s*(\d+)', m.group(1))
        fit = re.search(r'CameraFileName\s*=\s*"([^"]*)"', m.group(1))
        if heap and fit:
            seen.setdefault((fit.group(1), int(heap.group(1))), []).append(name.split('\\')[-1])
    return seen


class CameraLists(Drawing):
    def __init__(self, rng):
        super().__init__(rng)
        o, p = self.o, self.probe
        p.probe_cl_setup.argtypes, p.probe_cl_setup.restype = [ctypes.c_char_p], I32
        p.probe_cl_init.argtypes, p.probe_cl_init.restype = [ctypes.c_char_p, U32], I32
        p.probe_cl_call.argtypes, p.probe_cl_call.restype = [I32, I32, I32, ctypes.c_char_p], I32
        p.probe_cl_fields.argtypes, p.probe_cl_fields.restype = [ctypes.POINTER(U32)], None
        p.probe_cl_camera.argtypes, p.probe_cl_camera.restype = [I32, ctypes.POINTER(U32)], I32
        p.probe_cl_set_z.argtypes, p.probe_cl_set_z.restype = [I32, ctypes.c_float], None
        p.probe_cl_heap.restype = P
        # MISC.FST in a further fast file slot.
        n = o.r32(MAX_FAST_FILES)
        slots = o.alloc(4 * (n + 1))
        for k in range(n):
            o.u32(slots + 4 * k, o.r32(o.r32(FAST_FILES) + 4 * k))
        o.u32(FAST_FILES, slots)
        o.u32(MAX_FAST_FILES, n + 1)
        fst = str(archives()['MISC.FST'])
        a, c = s32(self.call(FF_INIT, args=(self.cstr(fst),))), p.probe_cl_setup(fst.encode())
        if a != c:
            raise SystemExit(f'FAIL: FastFileInit MISC.FST: original {a}, port {c}')
        o.write(CAMERA_PATH, b'data\\cameras\\\0')
        # The interface stood in: its objects from guiHeap (aObject::operator new, run), constructors that make
        # nothing, and the two vtables' slots Camera::init, activate, removeAll and destroy call, counted.
        self.windows = {'made': 0, 'gone': 0, 'main made': 0, 'main gone': 0}
        o.stub_function(AOBJECT_CTOR, lambda o: o.ecx, 0)
        o.stub_function(TITLE_CTOR, lambda o: o.ecx, 0)
        # The title window behind a camera without the main window: init calls only its +4 and +0x148 (the stubs'
        # region holds 256, so no more are made).
        empty_vt = o.alloc(0x200)

        def empty_ctor(o):
            o.u32(o.ecx, empty_vt)
            return o.ecx
        o.stub_function(EMPTY_CTOR, empty_ctor, 0)
        o.stub_import(empty_vt + 4, lambda o: 0, 0x14)
        o.stub_import(empty_vt + 0x148, lambda o: 0, 4)

        def main_init(o):
            self.windows['main made'] += 1
            return 0
        o.stub_function(MAIN_INIT, main_init, 0)
        o.stub_function(SET_WINDOW_CAMERA, lambda o: 0, 4)

        def made(o):
            self.windows['made'] += 1
            return 0

        def gone(what):
            def f(o):
                self.windows[what] += 1
                return 0
            return f
        o.stub_import(VIEW_VTABLE + 4, made, 0x14)
        o.stub_import(VIEW_VTABLE + 0x1c, lambda o: 0, 0xc)
        o.stub_import(VIEW_VTABLE + 0x40, lambda o: 0, 0)
        o.stub_import(VIEW_VTABLE + 8, gone('gone'), 0)
        o.stub_import(VIEW_VTABLE + 0, lambda o: 0, 4)
        o.stub_import(MAIN_VTABLE + 0x148, lambda o: 0, 4)
        o.stub_import(MAIN_VTABLE + 8, gone('main gone'), 0)
        o.stub_import(MAIN_VTABLE + 0, lambda o: 0, 4)
        o.stub_function(FIND_ID, lambda o: 0, 4)
        o.stub_function(FIND_PART, lambda o: 0, 4)
        self.other_window = o.alloc(0x500)
        self.counts = {}
        self.height_aligned_cl = 0
        self.list = 0

    # The original's side.
    def orig_cameras(self):
        o, out = self.o, []
        node = o.r32(self.list + 4)
        while node and len(out) < 64:
            out.append(o.r32(node + 8))
            node = o.r32(node + 4)
        return out

    def camera_arg(self, k):
        cams = self.orig_cameras()
        return cams[k] if k < len(cams) else 0

    def new_list(self, fit, heap_size, exists):
        o = self.o
        # The inline constructor leaves numCameras (+0x20): the block's bytes (an earlier list's count) until init
        # reads NumCameras. Nothing else reads it; with no FIT to read, it isn't compared.
        self.count_unread = not exists
        self.list = s32(self.call(LIST_NEW, args=(0x28,))) & 0xffffffff
        self.blocks = set()
        # Scenario::init's inline constructor.
        o.u32(self.list, LIST_VTABLE)
        for off in (4, 8, 0x10, 0x14, 0x18, 0x1c, 0x24):
            o.u32(self.list + off, 0)
        o.u32(self.list + 0xc, 0xffffffff)
        o.u32(CAMERA_LIST, self.list)
        self.probe.probe_heap_next_address(self.next_reserve)  # the cameras' heap at the same address
        a = s32(self.call(CL['init'], ecx=self.list, args=(self.cstr(fit), heap_size)))
        c = self.probe.probe_cl_init(fit.encode(), heap_size)
        self.check(f'{fit}: CameraList::init', a, c)
        return a

    def op(self, what, k, x=0, y=0, name=''):
        s = self.cstr(name)
        lst = self.list
        orig = {
            0: lambda: self.call(CL['find'], ecx=lst, args=(s,)),
            1: lambda: self.call(CL['find_class'], ecx=lst, args=(x, s)),
            2: lambda: self.call(CL['find_next'], ecx=lst, args=(self.camera_arg(y), x)),
            3: lambda: self.call(CL['activate_all'], ecx=lst),
            4: lambda: self.call(CL['activate'], ecx=lst, args=(s,)),
            5: lambda: self.call(CL['activate_class'], ecx=lst, args=(x, s)),
            6: lambda: self.call(CL['deactivate_all'], ecx=lst),
            7: lambda: self.call(CL['deactivate'], ecx=lst, args=(s,)),
            8: lambda: self.call(CL['change_class'], ecx=lst, args=(x, s)),
            9: lambda: self.call(CL['change'], ecx=lst, args=(self.camera_arg(y),)),
            10: lambda: self.call(CL['render_view'], ecx=lst, args=(self.other_window,)),
            11: lambda: self.call(CL['update'], ecx=lst),
            12: lambda: self.call(CL['by_id'], ecx=lst, args=(x,)),
            13: lambda: self.call(CL['by_object'], ecx=lst, args=(0,)),
            14: lambda: self.call(CL['next_available'], ecx=lst),
            15: lambda: self.call(CL['remove'], ecx=lst, args=(self.camera_arg(y),)),
            16: lambda: self.call(CL['remove_all'], ecx=lst),
            17: lambda: self.call(CL['destroy'], ecx=lst),
            18: lambda: self.call(LIST_DELETE, ecx=lst, args=(1,)),
        }[k]
        a = s32(orig()) & 0xffffffff
        c = self.probe.probe_cl_call(k, x, y, name.encode()) & 0xffffffff
        if k in (6, 7, 10, 16, 17, 18):
            a = 0  # void
        self.check(f'{what}: call {k} ({x}, {y}, {name!r})', a, c)
        self.counts[k] = self.counts.get(k, 0) + 1

    def compare(self, what, deleted=False):
        o, p = self.o, self.probe
        out = (U32 * 16)()
        p.probe_cl_fields(out)
        cams = self.orig_cameras()
        orig = [0] * 16
        if not deleted:
            r = o.r32
            orig[:7] = [r(self.list + 0xc), r(self.list + 0x10), r(self.list + 0x14), int(r(self.list + 0x18) != 0),
                        int(r(self.list + 0x1c) != 0), r(self.list + 0x20), r(self.list + 0x24)]
            if self.count_unread:
                orig[5] = out[5]
            orig[7] = len(cams)
            for i, cam in enumerate(cams[:4]):
                orig[8 + i] = cam
        w = self.windows
        orig[12:16] = [w['made'], w['gone'], w['main made'], w['main gone']]
        if orig != list(out):
            k = next(i for i in range(16) if orig[i] != out[i])
            raise Fail(f'{what}: the list differs at word {k}: original {orig[k]:#x}, port {out[k]:#x} '
                       f'(original {[hex(v) for v in orig]}, port {[hex(v) for v in out]})')
        if deleted:
            return
        for i, cam in enumerate(cams):
            words = list(struct.unpack('<64I', o.read(cam, 0x100)))
            for off in CAMERA_POINTERS:
                words[off // 4] = int(words[off // 4] != 0)
            words[0] = 0
            port = (U32 * 64)()
            p.probe_cl_camera(i, port)
            port = list(port)
            for off in BYTES:
                words[off // 4] &= 0xff
                port[off // 4] &= 0xff
            if words[0xc4 // 4] != port[0xc4 // 4]:
                za, zc = (struct.unpack('<f', struct.pack('<I', v))[0] for v in (words[0xc4 // 4], port[0xc4 // 4]))
                self.close(f'{what}: camera {i}\'s height (the ground\'s)', za, zc)
                p.probe_cl_set_z(i, za)
                self.height_aligned_cl += 1
                p.probe_cl_camera(i, port)
                port = list(port)
            if words != port:
                k = next(j for j in range(64) if words[j] != port[j])
                raise Fail(f'{what}: camera {i} differs at +{4 * k:#x}: original {words[k]:#x}, port {port[k]:#x}')
        heap = o.r32(self.list + 0x1c)
        if heap:
            # Every camera block in use (one removed, or whose init failed, stays made): the port's cameras live
            # outside them. One let go keeps the camera's bytes on the original (a block merged into the one below
            # keeps even its header's): each free block's header is compared on its own.
            self.blocks.update(a for a, _ in self.camera_blocks(heap))
            self.heap_memory(f'{what}: the cameras\' heap', heap, p.probe_cl_heap(), [(a, 0x100) for a in self.blocks])
            self.free_headers(f'{what}: the cameras\' heap', heap, p.probe_cl_heap())
            self.compare_user_heap(f'{what}: the cameras\' heap', heap, p.probe_cl_heap())

    def camera_blocks(self, heap):
        """(address, 0x100) of each block in use in the original's heap of a camera's size (its data after the
        8-byte header: the size, the block below)."""
        r32 = self.o.r32
        at, end, out = r32(heap + 0x1c), r32(heap + 0x20), []
        while at < end:
            size = r32(at)
            if size & ~1 == 0:
                break
            if size & 1 and 0x100 <= (size & ~1) - 8 < 0x200:
                out.append((at + 8, 0x100))
            at += size & ~1
        return out

    def free_headers(self, what, heap, port_heap):
        """Each free block's 16-byte header (the size, the block below, the free ring) on both sides."""
        out = (U32 * 4)()
        self.probe.probe_heapmanager_fields(port_heap, out)
        base = ctypes.string_at(self.probe.probe_heapmanager_memory(port_heap), out[1])
        r32 = self.o.r32
        at, end, address = r32(heap + 0x1c), r32(heap + 0x20), out[0]
        while at < end:
            size = r32(at)
            if size & ~1 == 0:
                break
            if not size & 1:
                a, c = self.o.read(at, 16), base[at - address:at - address + 16]
                if a != c:
                    raise Fail(f'{what}: the free block at {at:#x}\'s header: original {a.hex()}, port {c.hex()}')
            at += size & ~1

    def delete_list(self, what):
        self.op(what, 17)
        self.compare(f'{what}: destroy')
        # The deleting destructor: destroy again, the links, the list's block back to systemHeap.
        self.op(what, 18)
        self.o.u32(CAMERA_LIST, 0)
        self.compare(f'{what}: deleted', deleted=True)


def run_list(b, rng, fit, heap_size, windowed, calls, exists):
    what = f'{fit} ({heap_size})'
    r = b.new_list(fit, heap_size, exists)
    b.compare(f'{what}: init')
    if r == 0 or b.orig_cameras():
        ops = (0, 1, 2, 12, 13, 14, 15, 10) + ((3, 4, 5, 6, 7, 8, 9, 11) if windowed else (6, 7))
        for n in range(calls):
            k = rng.choice(ops)
            if k == 15 and rng.random() < 0.85:
                k = 14  # remove rarely, so removeAll mostly finds cameras (and their windows) to let go
            cams = len(b.orig_cameras())
            x = rng.choice((0, 1, 2, -1)) if k in (1, 2, 5, 8) else rng.randrange(0, 6)
            y = rng.randrange(0, max(cams, 1) + 1)
            name = rng.choice(NAMES)
            b.op(what, k, x, y, name)
            b.compare(f'{what}: after call {n} ({k})')
    b.op(what, 16)
    b.compare(f'{what}: removeAll')
    b.delete_list(what)
    return r


def main():
    rng = random.Random(4811)
    try:
        systems = mission_camera_systems()
        # The first mission's (MIS0101, on map m0101) and Desperate Measures' first (MCX0101) among them.
        named = {m.upper() for m in systems.get(('cameras', 8191), [])}
        if not {'MIS0101.FIT', 'MCX0101.FIT'} <= named:
            raise Fail(f'the missions\' camera systems aren\'t as expected: {systems}')
        b = CameraLists(rng)
        if b.load('m0101') != 0:
            raise Fail('m0101 didn\'t load')
        b.world(revealed=1)
        cases = [(fit, size, True) for fit, size in systems]
        cases += [(name, 0x2000, windowed) for name, _, windowed in own_fits(rng)]
        for name, text, _ in own_fits(random.Random(4811)):
            path = Path('data') / 'cameras' / f'{name}.fit'
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text.replace('\n', '\r\n'))
        results = {}
        for fit, size, windowed in cases:
            for rep in range(2 if windowed else 1):
                exists = fit != 'editcam'  # the editor's, not on the disc
                results[f'{fit} {size}'] = run_list(b, rng, fit, size, windowed, 300, exists)
        b.unload('m0101', True)
    except Fail as e:
        finish(False, f'FAIL: {e}')
    missions = {f'{k[0]} {k[1]}': len(v) for k, v in systems.items()}
    results = {k: hex(v & 0xffffffff) for k, v in results.items()}
    finish(True, f'camera systems the missions name {missions}; lists made {results} (init\'s answers); calls '
                 f'{dict(sorted(b.counts.items()))}; windows {b.windows}; {b.height_aligned_cl} heights within 1e-5: '
                 f'the port matched the original')


if __name__ == '__main__':
    main()
