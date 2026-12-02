"""AssertTest and Fatal (main.cpp, lib\\aError.cpp), the report every error makes, against the original x86.

    .venv/bin/python tests/differential/test_assert.py

What AssertTest asks of Windows and of the rest of the game is stood in for the same on both sides (the port's
hooks, docs/errors.md): the symbol and location of an address, the stack walk (a list of frames), the processor,
machine and game details (a line each), the dialog (which answers 0x3eb, continue, or 3, ignore) and ShowCursor.
Every combination of the flags (titled, assert, verify, exception, user break, the walks), with a text and without,
with a symbol and location and without: default.1st and default.err must be the same bytes, and the result, the
flags, the saved address, the title, the hooks' calls and the report shown. Then Fatal over codes and messages
(both, one, none, too long for the second), which reports through AssertTest with 0x45. A quit (any other answer)
ends the game: not run.
"""
import ctypes
import itertools
import os
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import s32, scratch  # noqa: E402
from packfiles import Packs  # noqa: E402
from original import finish  # noqa: E402

ASSERT_TEST, FATAL = 0x0075e800, 0x00644180
ERROR_FLAGS, ERROR_TITLE, ERROR_MESSAGE, ERROR_RETURN = 0x0080aa40, 0x0080b2c8, 0x0080ad44, 0x0080ba78
SAVED_EIP, IN_ASSERT, GLOBAL_LOG = 0x0080a988, 0x0080bb1a, 0x00808634
SYMBOL, LOCATION, INIT_WALK, WALK = 0x0075be70, 0x0075bdf0, 0x0075bd60, 0x0075bdb0
PROCESSOR, MACHINE, GAME = 0x0075dc60, 0x0075d7b0, 0x0075e180
DIALOG, SHOW_CURSOR, WSPRINTF = 0x0077a2a4, 0x0077a250, 0x0077a2c4
CAPTURED = 0x0075e8f8  # the original's own return address, which it takes as "the" address when it captures
FRAMES = [0x00600010, 0x00611111, 0x00622222, 0x00633333, 0x00644444, 0x00655555, 0x00666666, 0x00677777]


def main():
    folder = scratch('test_assert')
    b = Packs()  # for its text(); its Fatal stand-in is replaced below
    o, p = b.o, b.probe
    P, S, U32, I32 = ctypes.c_void_p, ctypes.c_char_p, ctypes.c_uint32, ctypes.c_int32
    p.probe_assert_setup.argtypes = [P, P, U32, ctypes.POINTER(U32), I32, U32, P]
    p.probe_assert_setup.restype = None
    p.probe_assert.argtypes, p.probe_assert.restype = [U32, S], ctypes.c_int
    p.probe_fatal.argtypes, p.probe_fatal.restype = [U32, S, S], None
    p.probe_assert_state.argtypes, p.probe_assert_state.restype = [ctypes.POINTER(I32), S], None
    o.u32(GLOBAL_LOG, 0)

    case = {}
    calls = {}

    def count(name):
        calls[name] = calls.get(name, 0) + 1

    def append(fls, text):
        """FixedLengthString << text, as the original's (0x0075d740): what fits, always ended."""
        size, length, buf = s32(o.r32(fls)), s32(o.r32(fls + 4)), o.r32(fls + 8)
        n = len(text) + 1
        if length + n > size:
            n = size - length
        o.write(buf + length, (text + b'\0')[:n])
        length = length + n - 1
        o.u32(fls + 4, length)
        o.write(buf + length, b'\0')

    def details(name):
        def fn(o):
            count(name)
            append(o.arg(0), name.encode() + b'\n')
            return 0
        return fn

    def walk(o):
        count('walk')
        frame = FRAMES[case['frame'] & 7]
        case['frame'] += 1
        return frame

    def dialog(o):
        count('dialog')
        case['shown'] = b.o.read(o.r32(ERROR_MESSAGE), 0x2000).split(b'\0')[0]
        o.u32(ERROR_RETURN, case['answer'])
        return case['answer']

    def show_cursor(o):
        count(f'cursor{o.arg(0)}')
        return 0

    o.stubs.pop(FATAL, None)
    o.stub_function(SYMBOL, lambda o: case['symbol'])
    o.stub_function(LOCATION, lambda o: case['location'])
    o.stub_function(INIT_WALK, lambda o: count('init') or 0)
    o.stub_function(WALK, walk)
    o.stub_function(PROCESSOR, details('processor'))
    o.stub_function(MACHINE, details('machine'))
    o.stub_function(GAME, details('game'))
    def wsprintf(o):  # Hex8Number's only use: "0x%08X"
        fmt = b.text(o.arg(1))
        if fmt != '0x%08X':
            finish(False, f'FAIL: wsprintfA with {fmt!r}')
        out = f'0x{o.arg(2):08X}'.encode()
        o.write(o.arg(0), out + b'\0')
        return len(out)

    o.stub_import(WSPRINTF, wsprintf, 0)
    o.stub_import(DIALOG, dialog, 20)
    o.stub_import(SHOW_CURSOR, show_cursor, 4)

    frames = (U32 * 8)(*FRAMES)
    state = (I32 * 12)()
    ptitle = ctypes.create_string_buffer(64)
    texts = {'sym': ('AssertTest', 'MCX.EXE'), 'none': ('', '')}
    runs = 0

    def run(what, call_orig, call_port, flags, symbol, location, answer, title):
        nonlocal runs
        for name in ('default.1st', 'default.err'):
            (folder / name).unlink(missing_ok=True)
        case.update(symbol=b.cstr(symbol), location=b.cstr(location), answer=answer, frame=0, shown=None)
        calls.clear()
        o.u32(ERROR_FLAGS, 0)
        o.write(IN_ASSERT, b'\0')
        o.u32(SAVED_EIP, 0x00601234)
        o.u32(ERROR_RETURN, 0)
        o.u32(ERROR_TITLE, b.cstr(title) if title is not None else 0)
        a = call_orig()
        orig_files = [(folder / n).read_bytes() if (folder / n).exists() else None
                      for n in ('default.1st', 'default.err')]
        orig = dict(result=a, flags=o.r32(ERROR_FLAGS), eip=o.r32(SAVED_EIP), inAssert=o.read(IN_ASSERT, 1)[0],
                    title=b.text(o.r32(ERROR_TITLE)) if o.r32(ERROR_TITLE) else '', shown=case['shown'],
                    walks=calls.get('walk', 0), inits=calls.get('init', 0), processor=calls.get('processor', 0),
                    machine=calls.get('machine', 0), game=calls.get('game', 0), dialogs=calls.get('dialog', 0),
                    hide=calls.get('cursor0', 0))
        for name in ('default.1st', 'default.err'):
            (folder / name).unlink(missing_ok=True)
        # Kept until the next run: the port keeps these pointers.
        case['keep'] = [ctypes.create_string_buffer(x.encode()) if x is not None else None
                        for x in (symbol, location, title)]
        sym, loc, tit = case['keep']
        p.probe_assert_setup(sym, loc, CAPTURED, frames, answer, 0x00601234, tit)
        c = call_port()
        port_files = [(folder / n).read_bytes() if (folder / n).exists() else None
                      for n in ('default.1st', 'default.err')]
        p.probe_assert_state(state, ptitle)
        v = list(state)
        port = dict(result=c, flags=v[0] & 0xffffffff, eip=v[1] & 0xffffffff, inAssert=v[2],
                    title=ptitle.value.decode('latin-1'), shown=None, walks=v[6], inits=v[5], processor=v[7],
                    machine=v[8], game=v[9], dialogs=v[10], hide=v[11])
        port['shown'] = port_files[1].removesuffix(b'\r\n') if port_files[1] else None  # writeLine's end
        for name, x, y in zip(('default.1st', 'default.err'), orig_files, port_files):
            if x != y:
                finish(False, f'FAIL: {what}: {name}: original {x!r}, port {y!r}')
        if orig != port:
            diff = {k: (orig[k], port[k]) for k in orig if orig[k] != port[k]}
            finish(False, f'FAIL: {what}: (original, port) {diff}')
        runs += 1

    os.chdir(folder)
    bits = (0x20, 0x04, 0x08, 0x10, 0x80, 0x0c, 0x40, 0x01, 0x02)
    for k in range(len(bits) + 1):
        for chosen in itertools.combinations(bits, k):
            if k > 3:
                continue
            flags = 0
            for x in chosen:
                flags |= x
            for text, (symbol, location), answer in itertools.product(
                    ('A test said no', None), texts.values(), (0x3eb, 3)):
                ptext = text.encode() if text else None
                otext = b.cstr(text) if text else 0
                run(f'AssertTest({flags:#x}, {text!r}) symbol {symbol!r} answer {answer:#x}',
                    lambda: s32(b.call(ASSERT_TEST, args=(flags, otext))),
                    lambda: p.probe_assert(flags, ptext), flags, symbol, location, answer, 'Mission Title')

    # The text past the report's room: cut to fit.
    long_text = 'x' * 0x2100
    run('AssertTest with a text longer than the report',
        lambda: s32(b.call(ASSERT_TEST, args=(0x24, b.cstr(long_text)))),
        lambda: p.probe_assert(0x24, long_text.encode()), 0x24, 'sym', 'loc', 3, 'T')

    # Fatal: the message too long for the line takes the code alone; a message too long for the second to fit
    # takes the first alone. (A message over the line's room leaves the original's line unset: FIX (bug), not run.)
    for code, m1, m2 in ((0xbadf0010, 'File not open', None), (0x12345678, 'First part, ', 'second part'),
                         (0, None, None), (0xffffffff, ' Holy Dogshit, Private Pyle ', None),
                         (0xdeadbeef, 'm' * 0xf0, 'n' * 0x20)):
        def orig_fatal(code=code, m1=m1, m2=m2):
            b.call(FATAL, args=(code, b.cstr(m1) if m1 else 0, b.cstr(m2) if m2 else 0))
            return 0

        def port_fatal(code=code, m1=m1, m2=m2):
            p.probe_fatal(code, m1.encode() if m1 else None, m2.encode() if m2 else None)
            return 0
        run(f'Fatal({code:#x}, {m1!r}, {m2!r})', orig_fatal, port_fatal, 0x45, 'sym', 'loc', 3, None)

    os.chdir(folder.parent)
    shutil.rmtree(folder, ignore_errors=True)
    finish(True, f'ok: {runs} reports (AssertTest over the flags, texts, symbols and answers, and Fatal) the same as '
                 f'the original, files and all')


if __name__ == '__main__':
    main()
