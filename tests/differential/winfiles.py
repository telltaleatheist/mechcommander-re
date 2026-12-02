"""Stand-ins for what the original's file code calls, so File and FastFile run in the emulator on real files:
the Win32 file calls as Windows answers them (the port's own stand-in, src/Lib/win32file.cpp, answers the same),
and the heaps as a plain bump allocator (nothing is ever freed, so no two blocks share memory).

    from winfiles import install
    files = install(o)        # o: an Original

Names are read relative to the current folder, with '\\' as '/', as the port's do.
"""
import os
import struct
from pathlib import Path

# Import table slots (docs/symbols.csv) and what each callee pops.
IMPORTS = {
    'CreateFileA': (0x0077a0c4, 28),
    'GetFileSize': (0x0077a0c0, 8),
    'SetFilePointer': (0x0077a0bc, 16),
    'ReadFile': (0x0077a0b8, 20),
    'CloseHandle': (0x0077a0a4, 4),
    'GetLastError': (0x0077a080, 0),
    'WriteFile': (0x0077a0cc, 20),
    'GetFileAttributesA': (0x0077a0c8, 4),
    'DeleteFileA': (0x0077a0e4, 4),
    'CopyFileA': (0x0077a0e8, 12),
}
# The exe's own allocators: cdecl, except UserHeap's (thiscall, one argument).
MALLOC, FREE, NEW, DELETE = 0x0075f870, 0x0075f8e4, 0x007602a4, 0x007602b2
HEAP_MALLOC, HEAP_FREE = 0x00648020, 0x00648230

INVALID = 0xffffffff
GENERIC_WRITE = 0x40000000
CREATE_ALWAYS = 2
ERROR_FILE_NOT_FOUND, ERROR_ACCESS_DENIED, ERROR_INVALID_HANDLE = 2, 5, 6
ERROR_INVALID_PARAMETER, ERROR_NEGATIVE_SEEK = 87, 131
ERROR_FILE_EXISTS = 80
FILE_ATTRIBUTE_DIRECTORY, FILE_ATTRIBUTE_NORMAL = 0x10, 0x80


def cstr(o, addr):
    out = bytearray()
    while True:
        b = o.read(addr + len(out), 64)
        i = b.find(b'\0')
        if i >= 0:
            return bytes(out + b[:i]).decode('latin-1')
        out += b


class Files:
    def __init__(self, o):
        self.o = o
        self.handles = {}
        self.next = 0x100
        self.last_error = 0
        self.allocs = 0

    def _fail(self, code, result=INVALID):
        self.last_error = code
        return result

    def create(self, o):
        name, access, disposition = cstr(o, o.arg(0)), o.arg(1), o.arg(4)
        path = name.replace('\\', '/')
        if os.path.isdir(path):
            return self._fail(ERROR_ACCESS_DENIED)
        if access & GENERIC_WRITE:
            mode = 'w+b' if disposition == CREATE_ALWAYS else 'r+b'
        else:
            mode = 'wb' if disposition == CREATE_ALWAYS else 'rb'
        try:
            f = open(path, mode)
        except FileNotFoundError:
            return self._fail(ERROR_FILE_NOT_FOUND)
        except OSError:
            return self._fail(ERROR_ACCESS_DENIED)
        h = self.next
        self.next += 4
        self.handles[h] = f
        return h

    def size(self, o):
        f = self.handles.get(o.arg(0))
        if not f:
            return self._fail(ERROR_INVALID_HANDLE)
        at = f.tell()
        f.seek(0, 2)
        n = f.tell()
        f.seek(at)
        return n

    def seek(self, o):
        h, dist, method = o.arg(0), o.arg(1), o.arg(3)
        f = self.handles.get(h)
        if not f:
            return self._fail(ERROR_INVALID_HANDLE)
        if method > 2:
            return self._fail(ERROR_INVALID_PARAMETER)
        dist = dist - (1 << 32) if dist & 0x80000000 else dist
        base = {0: 0, 1: f.tell(), 2: None}[method]
        if base is None:
            at = f.tell()
            f.seek(0, 2)
            base = f.tell()
            f.seek(at)
        to = base + dist
        if to < 0:
            return self._fail(ERROR_NEGATIVE_SEEK)
        f.seek(to)
        return to

    def read(self, o):
        h, buf, size, got = o.arg(0), o.arg(1), o.arg(2), o.arg(3)
        if got:
            o.u32(got, 0)
        f = self.handles.get(h)
        if not f:
            self.last_error = ERROR_INVALID_HANDLE
            return 0
        data = f.read(size)
        o.write(buf, data)
        if got:
            o.u32(got, len(data))
        return 1

    def write(self, o):
        h, buf, size, done = o.arg(0), o.arg(1), o.arg(2), o.arg(3)
        if done:
            o.u32(done, 0)
        f = self.handles.get(h)
        if not f:
            self.last_error = ERROR_INVALID_HANDLE
            return 0
        try:
            n = f.write(o.read(buf, size))
        except OSError:  # opened for reading only
            self.last_error = ERROR_ACCESS_DENIED
            return 0
        if done:
            o.u32(done, n)
        return 1

    def attributes(self, o):
        path = cstr(o, o.arg(0)).replace('\\', '/')
        if not os.path.exists(path):
            return self._fail(ERROR_FILE_NOT_FOUND)
        return FILE_ATTRIBUTE_DIRECTORY if os.path.isdir(path) else FILE_ATTRIBUTE_NORMAL

    def delete(self, o):
        path = cstr(o, o.arg(0)).replace('\\', '/')
        if os.path.isdir(path):
            return self._fail(ERROR_ACCESS_DENIED, 0)
        try:
            os.remove(path)
        except FileNotFoundError:
            return self._fail(ERROR_FILE_NOT_FOUND, 0)
        except OSError:
            return self._fail(ERROR_ACCESS_DENIED, 0)
        return 1

    def copy(self, o):
        src, dst = (cstr(o, o.arg(i)).replace('\\', '/') for i in (0, 1))
        if o.arg(2) and os.path.exists(dst):
            return self._fail(ERROR_FILE_EXISTS, 0)
        try:
            with open(src, 'rb') as a:
                data = a.read()
            with open(dst, 'wb') as b:
                b.write(data)
        except OSError:
            return self._fail(ERROR_FILE_NOT_FOUND, 0)
        return 1

    def close(self, o):
        f = self.handles.pop(o.arg(0), None)
        if not f:
            return self._fail(ERROR_INVALID_HANDLE, 0)
        f.close()
        return 1

    def alloc(self, size):
        self.allocs += 1
        return self.o.alloc(max(size, 1))


def install(o):
    files = Files(o)
    for name, fn in (('CreateFileA', files.create), ('GetFileSize', files.size), ('SetFilePointer', files.seek),
                     ('ReadFile', files.read), ('CloseHandle', files.close), ('WriteFile', files.write),
                     ('GetFileAttributesA', files.attributes), ('DeleteFileA', files.delete),
                     ('CopyFileA', files.copy),
                     ('GetLastError', lambda o: files.last_error)):
        slot, pops = IMPORTS[name]
        o.stub_import(slot, fn, pops)
    for addr in (MALLOC, NEW):
        o.stub_function(addr, lambda o: files.alloc(o.arg(0)))
    for addr in (FREE, DELETE):
        o.stub_function(addr, lambda o: 0)
    o.stub_function(HEAP_MALLOC, lambda o: files.alloc(o.arg(0)), pop_bytes=4)
    o.stub_function(HEAP_FREE, lambda o: 0, pop_bytes=4)
    return files


def fst_entries(path):
    """An archive's table, as (offset, packed size, size, name)."""
    data = Path(path).read_bytes()
    count = struct.unpack_from('<I', data)[0]
    out = []
    for i in range(count):
        off, packed, size = struct.unpack_from('<III', data, 4 + 262 * i)
        name = data[4 + 262 * i + 12:4 + 262 * (i + 1)].split(b'\0')[0].decode('latin-1')
        out.append((off, packed, size, name))
    return out
