#!/usr/bin/env python3
"""The platform inventory: every call the game's code makes to Windows, DirectX, MCI and Smacker, with its callers.

    python3 -I tools/analysis/platform.py

Writes analysis-output/platform-calls.tsv (every call site) and the tables of docs/platform.md (between its
`<!-- platform: <group> -->` and `<!-- /platform -->` markers, so the text around them stays).

Two kinds of call:
- imported functions (user32, kernel32, ddraw, winmm, smackw32, ...): every `call [__imp__X]`, every call through a
  register loaded from `__imp__X`, and every call to the import stubs (`_DirectDrawCreate@12` jumps to its import);
- COM methods (DirectDraw, DirectSound, DirectPlay), called through vtables. These are found by following each
  interface pointer from where it is made (DirectDrawCreate, CreateSurface, QueryInterface, CoCreateInstance, ...)
  through the members, globals, locals and parameters that hold it, to the calls made through it. The tracking is
  linear within a function (it ignores branches) and by name across functions (a member `aSystem+0x4ac` is the same
  in every method of aSystem), which is enough for this code; calls it cannot type are listed as unresolved.

Needs analysis-output/mcx.asm (disasm.py) and analysis-output/functions.tsv (DumpAll.java), and docs/symbols.csv.
The DirectX method orders are those of the DirectX SDK headers (ddraw.h, dsound.h, dplay.h, dplobby.h).
"""
import bisect
import collections
import csv
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import exeinfo  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
AO = ROOT / 'analysis-output'

VTABLES = {
    'IDirectDraw2': 'QueryInterface AddRef Release Compact CreateClipper CreatePalette CreateSurface DuplicateSurface '
                    'EnumDisplayModes EnumSurfaces FlipToGDISurface GetCaps GetDisplayMode GetFourCCCodes '
                    'GetGDISurface GetMonitorFrequency GetScanLine GetVerticalBlankStatus Initialize '
                    'RestoreDisplayMode SetCooperativeLevel SetDisplayMode WaitForVerticalBlank '
                    'GetAvailableVidMem'.split(),
    'IDirectDrawSurface': 'QueryInterface AddRef Release AddAttachedSurface AddOverlayDirtyRect Blt BltBatch BltFast '
                          'DeleteAttachedSurface EnumAttachedSurfaces EnumOverlayZOrders Flip GetAttachedSurface '
                          'GetBltStatus GetCaps GetClipper GetColorKey GetDC GetFlipStatus GetOverlayPosition '
                          'GetPalette GetPixelFormat GetSurfaceDesc Initialize IsLost Lock ReleaseDC Restore '
                          'SetClipper SetColorKey SetOverlayPosition SetPalette Unlock UpdateOverlay '
                          'UpdateOverlayDisplay UpdateOverlayZOrder'.split(),
    'IDirectDrawPalette': 'QueryInterface AddRef Release GetCaps GetEntries Initialize SetEntries'.split(),
    'IDirectDrawClipper': 'QueryInterface AddRef Release GetClipList GetHWnd Initialize IsClipListChanged SetClipList '
                          'SetHWnd'.split(),
    'IDirectSound': 'QueryInterface AddRef Release CreateSoundBuffer GetCaps DuplicateSoundBuffer SetCooperativeLevel '
                    'Compact GetSpeakerConfig SetSpeakerConfig Initialize'.split(),
    'IDirectSoundBuffer': 'QueryInterface AddRef Release GetCaps GetCurrentPosition GetFormat GetVolume GetPan '
                          'GetFrequency GetStatus Initialize Lock Play SetCurrentPosition SetFormat SetVolume SetPan '
                          'SetFrequency Stop Unlock Restore'.split(),
    'IDirectPlay3': 'QueryInterface AddRef Release AddPlayerToGroup Close CreateGroup CreatePlayer '
                    'DeletePlayerFromGroup DestroyGroup DestroyPlayer EnumGroupPlayers EnumGroups EnumPlayers '
                    'EnumSessions GetCaps GetGroupData GetGroupName GetMessageCount GetPlayerAddress GetPlayerCaps '
                    'GetPlayerData GetPlayerName GetSessionDesc Initialize Open Receive Send SetGroupData '
                    'SetGroupName SetPlayerData SetPlayerName SetSessionDesc AddGroupToGroup CreateGroupInGroup '
                    'DeleteGroupFromGroup EnumConnections EnumGroupsInGroup GetGroupConnectionSettings '
                    'InitializeConnection SecureOpen SendChatMessage SetGroupConnectionSettings StartSession '
                    'GetGroupFlags GetGroupParent GetPlayerAccount GetPlayerFlags'.split(),
    'IDirectPlayLobby2': 'QueryInterface AddRef Release Connect CreateAddress EnumAddress EnumAddressTypes '
                         'EnumLocalApplications GetConnectionSettings ReceiveLobbyMessage RunApplication '
                         'SendLobbyMessage SetConnectionSettings SetLobbyMessageEvent CreateCompoundAddress'.split(),
}
# Interface IDs and class IDs as the exe names them -> the vtable above that serves them.
IID = {'IID_IDirectDraw2': 'IDirectDraw2', 'IID_IDirectDraw': 'IDirectDraw2', 'IID_IDirectPlay3A': 'IDirectPlay3',
       'IID_IDirectPlay3': 'IDirectPlay3', 'IID_IDirectPlay2A': 'IDirectPlay3',
       'IID_IDirectPlayLobby2A': 'IDirectPlayLobby2', 'IID_IDirectPlayLobbyA': 'IDirectPlayLobby2',
       'IID_IDirectSoundBuffer': 'IDirectSoundBuffer'}
# Methods that hand back a new interface: (interface, method) -> (out-parameter index, counting this as 0, type).
MAKERS = {('IDirectDraw2', 'CreateSurface'): (2, 'IDirectDrawSurface'),
          ('IDirectDraw2', 'CreatePalette'): (3, 'IDirectDrawPalette'),
          ('IDirectDraw2', 'CreateClipper'): (2, 'IDirectDrawClipper'),
          ('IDirectDraw2', 'GetGDISurface'): (1, 'IDirectDrawSurface'),
          ('IDirectDrawSurface', 'GetAttachedSurface'): (2, 'IDirectDrawSurface'),
          ('IDirectDrawSurface', 'GetPalette'): (1, 'IDirectDrawPalette'),
          ('IDirectDrawSurface', 'GetClipper'): (1, 'IDirectDrawClipper'),
          ('IDirectSound', 'CreateSoundBuffer'): (2, 'IDirectSoundBuffer'),
          ('IDirectSound', 'DuplicateSoundBuffer'): (2, 'IDirectSoundBuffer'),
          ('IDirectPlayLobby2', 'Connect'): (2, 'IDirectPlay3')}
# Imported functions that hand back an interface: name -> (out-parameter index, type).
IMPORT_MAKERS = {'DirectDrawCreate': (1, 'IDirectDraw2'), 'DirectSoundCreate': (1, 'IDirectSound'),
                 'DirectPlayLobbyCreateA': (1, 'IDirectPlayLobby2'), 'DirectPlayCreate': (1, 'IDirectPlay3')}
TYPE_ALIASES = {'IDirectDraw': 'IDirectDraw2', 'IDirectDrawSurface2': 'IDirectDrawSurface',
                'IDirectDrawSurface3': 'IDirectDrawSurface', 'IDirectPlay3': 'IDirectPlay3',
                'IDirectPlay2': 'IDirectPlay3', 'IDirectPlayLobby': 'IDirectPlayLobby2',
                'IDirectPlayLobby2': 'IDirectPlayLobby2'}

REGS = ('eax', 'ebx', 'ecx', 'edx', 'esi', 'edi')
LINE = re.compile(r'\s+([0-9a-f]+):\s+(\S+)\s*(.*)$')


def iface_of(t):
    t = t.strip().rstrip('*').strip()
    t = re.sub(r'A$', '', t) if t.startswith('IDirectPlay') else t
    return VTABLES.get(t) and t or TYPE_ALIASES.get(t)


def split_ops(s):
    out, depth, cur = [], 0, ''
    for c in s:
        if c in '[<':
            depth += 1
        elif c in ']>':
            depth -= 1
        if c == ',' and depth == 0:
            out.append(cur.strip())
            cur = ''
        else:
            cur += c
    if cur.strip():
        out.append(cur.strip())
    return out


class Func:
    def __init__(self, va, name, sig):
        self.va, self.name, self.sig = va, name, sig
        self.cls = name.split('::')[0] if '::' in name else None
        self.params = []                      # declared parameter types, this excluded
        m = re.search(r'\((.*)\)\s*$', sig)
        if m and m.group(1).strip() not in ('', 'void'):
            ps = [p.strip() for p in m.group(1).split(',')]
            if ps and ps[0].endswith('this'):
                ps = ps[1:]
            self.params = [re.sub(r'\s*\w+$', '', p) for p in ps]


def main():
    x = exeinfo.Exe(exeinfo.DEFAULT_EXE)
    funcs = []
    with open(AO / 'functions.tsv') as f:
        for r in csv.DictReader(f, delimiter='\t'):
            funcs.append(Func(int(r['address'], 16), r['name'], r['signature']))
    funcs.sort(key=lambda f: f.va)
    starts = [f.va for f in funcs]
    gtype, gname = {}, {}
    with open(ROOT / 'docs' / 'symbols.csv') as f:
        for r in csv.DictReader(f):
            if r['kind'] in ('data', 'vtable'):
                va = int(r['address'], 16)
                gname.setdefault(va, r['name'] or r['decorated'])
                m = re.search(r'@@3PA[UV](\w+?)@@A$', r['decorated'])
                if m:
                    gtype[va] = m.group(1)
    game = [(s, e) for s, e, _, lib, _ in x.cv_module_ranges() if not lib]
    gs = [s for s, _ in game]

    def is_game(va):
        i = bisect.bisect_right(gs, va) - 1
        return i >= 0 and va < game[i][1]

    # Import stubs: functions whose first instruction jumps to an import.
    lines = []
    with open(AO / 'mcx.asm') as f:
        for ln in f:
            m = LINE.match(ln)
            if m:
                lines.append((int(m.group(1), 16), m.group(2), m.group(3)))
    startset = set(starts)
    stubs = {}
    for va, mn, ops in lines:
        m = re.search(r'<__imp__(\w+?)(@\d+)?>', ops)
        if mn == 'jmp' and m and va in startset:
            stubs[va] = m.group(1)

    byfunc = collections.defaultdict(list)
    for va, mn, ops in lines:
        i = bisect.bisect_right(starts, va) - 1
        if i >= 0:
            byfunc[i].append((va, mn, ops))

    calls_imp, com_calls, stores, argpass = [], [], [], []
    for fi, ins in byfunc.items():
        fn = funcs[fi]
        regs = {'ecx': 'this'}
        local = {}
        pushes = []

        def addr(op):
            """The address an operand like 'dword ptr [ebx + 0x4ac]' names, as an expression, or None."""
            m = re.search(r'\[(.*)\]', op)
            if not m:
                return None
            inner = re.sub(r'\s*<[^>]*>', '', m.group(1)).replace(' ', '')
            if '*' in inner:
                return None
            mm = re.fullmatch(r'(0x[0-9a-f]+)', inner)
            if mm:
                v = int(mm.group(1), 16)
                return f'G:{v:x}'
            mm = re.fullmatch(r'(e[a-z]{2})([+-]0x[0-9a-f]+|[+-]\d+)?', inner)
            if not mm:
                return None
            r, off = mm.group(1), mm.group(2) or ''
            off = '' if off in ('+0x0', '+0', '') else ('+' + hex(int(off, 0)) if int(off, 0) > 0 else '-' + hex(-int(off, 0)))
            if r == 'ebp':
                if off.startswith('+') and int(off[1:], 16) >= 8:
                    return f'arg{(int(off[1:], 16) - 8) // 4}@'
                return f'L{off}'
            base = regs.get(r)
            if base is None:
                return None
            # A register holding an address (from lea) is the slot itself; one holding a pointer value points at it.
            return (base[:-1] if base.endswith('&') else base) + off

        def value(op):
            op = op.strip()
            if op in regs:
                return regs.get(op)
            if op in REGS:
                return None
            if '[' in op:
                a = addr(op)
                if a is None:
                    return None
                if a.startswith('L'):
                    return local.get(a, f'[{fn.va:x}:{a}]')
                if a.endswith('@'):
                    return a[:-1]
                return f'[{a}]'
            m = re.match(r'(0x[0-9a-f]+)', op)
            if m:
                return f'G:{int(m.group(1), 16):x}&'      # an address constant
            return None

        for va, mn, ops in ins:
            o = split_ops(ops)
            if mn == 'push':
                pushes.append(value(o[0]) if o else None)
                continue
            if mn == 'call':
                tgt = o[0] if o else ''
                args = list(reversed(pushes))
                pushes = []
                m = re.search(r'<__imp__(\w+?)(@\d+)?>', tgt)
                name = None
                if m and '[' in tgt:
                    name = m.group(1)
                elif tgt in REGS and (regs.get(tgt) or '').startswith('IMP:'):
                    name = regs[tgt][4:]
                else:
                    mm = re.match(r'0x([0-9a-f]+)', tgt)
                    if mm and int(mm.group(1), 16) in stubs:
                        name = stubs[int(mm.group(1), 16)]
                    elif mm and int(mm.group(1), 16) in startset:
                        argpass.append((fi, int(mm.group(1), 16), regs.get('ecx'), args))
                if name:
                    calls_imp.append((fi, va, name, args))
                elif '[' in tgt and '__imp__' not in tgt:
                    mm = re.search(r'\[(e[a-z]{2})(?:\s*\+\s*(0x[0-9a-f]+|\d+))?\]', tgt)
                    if mm and mm.group(1) in regs:
                        vt = regs.get(mm.group(1)) or ''
                        if vt.startswith('[') and vt.endswith(']'):
                            com_calls.append((fi, va, vt[1:-1], int(mm.group(2) or '0', 0), args))
                for r in ('eax', 'ecx', 'edx'):
                    regs.pop(r, None)
                continue
            if mn in ('mov', 'lea') and len(o) == 2:
                dst, src = o
                if mn == 'lea':
                    a = addr(src)
                    if a and a.startswith('L'):
                        local.pop(a, None)      # its address escapes: a callee may write it (an out-parameter)
                    v = (a if not a.startswith('L') else f'{fn.va:x}:{a}') + '&' if a and not a.endswith('@') else None
                else:
                    m = re.search(r'<__imp__(\w+?)(@\d+)?>', src)
                    v = f'IMP:{m.group(1)}' if m and '[' in src else value(src)
                if dst in REGS:
                    if v is None:
                        regs.pop(dst, None)
                    else:
                        regs[dst] = v
                elif '[' in dst and mn == 'mov':
                    a = addr(dst)
                    if a and a.startswith('L'):
                        if v is None:
                            local.pop(a, None)
                        else:
                            local[a] = v
                    if a and v:
                        stores.append((fi, a if not a.startswith('L') else f'{fn.va:x}:{a}', v))
                continue
            if mn in ('add', 'sub') and len(o) == 2 and o[0] in REGS and re.fullmatch(r'-?0x[0-9a-f]+|-?\d+', o[1]):
                v = regs.get(o[0])
                k = int(o[1], 0) * (1 if mn == 'add' else -1)
                if v and not v.startswith(('G:', 'IMP:')):
                    base = v[:-1] if v.endswith('&') else v
                    regs[o[0]] = f'{base}{"+" if k >= 0 else "-"}{abs(k):#x}&'
                else:
                    regs.pop(o[0], None)
                continue
            if mn in ('pop',) and o and o[0] in REGS:
                regs.pop(o[0], None)
                continue
            if o and o[0] in REGS and mn not in ('cmp', 'test'):
                regs.pop(o[0], None)

    # Normalized names: a member is Class+off, the same in every method; a parameter is func:argN.
    def norm(fi, e):
        if e is None:
            return None
        fn = funcs[fi]
        if e.startswith('this'):
            return (fn.cls or f'{fn.va:x}:this') + e[4:]
        m = re.match(r'arg(\d+)(.*)$', e)
        if m:
            k = int(m.group(1))
            t = fn.params[k] if k < len(fn.params) else ''
            cm = re.fullmatch(r'(\w+)\s*\*', t)
            if cm and not iface_of(t):
                return cm.group(1) + m.group(2)
            return f'{fn.va:x}:arg{k}' + m.group(2)
        m = re.match(r'\[G:([0-9a-f]+)\](.*)$', e)
        if m and int(m.group(1), 16) in gtype and m.group(2):
            return gtype[int(m.group(1), 16)] + m.group(2)
        return e

    typed = {}

    def set_type(key, t):
        if key and t and key not in typed:
            typed[key] = t
            return True
        return False

    def val_type(fi, v):
        """The interface a pointer value is: '[S]' is the contents of slot S; argN and this are parameters."""
        if not v or v.endswith('&'):
            return None
        if v.startswith('[') and v.endswith(']'):
            return typed.get(norm(fi, v[1:-1]))
        if re.fullmatch(r'arg\d+', v):
            return typed.get(norm(fi, v))
        if v == 'this':
            return typed.get(f'{funcs[fi].va:x}:this')
        return None
    obj_type = val_type

    # Seeds: globals declared with an interface type, parameters declared with one.
    for va, t in gtype.items():
        if iface_of(t):
            typed[f'G:{va:x}'] = iface_of(t)
    for fi, fn in enumerate(funcs):
        for k, t in enumerate(fn.params):
            if iface_of(t):
                typed[f'{fn.va:x}:arg{k}'] = iface_of(t)

    changed = True
    rounds = 0
    while changed and rounds < 20:
        changed, rounds = False, rounds + 1
        for fi, va, name, args in calls_imp:
            if name in IMPORT_MAKERS:
                k, t = IMPORT_MAKERS[name]
                if k < len(args) and args[k] and args[k].endswith('&'):
                    changed |= set_type(norm(fi, args[k][:-1]), t)
            if name == 'CoCreateInstance' and len(args) >= 5 and args[3] and args[4] and args[4].endswith('&'):
                g = int(args[3][2:-1], 16) if args[3].startswith('G:') else None
                t = IID.get((gname.get(g) or '').lstrip('_')) if g else None
                changed |= set_type(norm(fi, args[4][:-1]), t)
        for fi, va, obj, off, args in com_calls:
            t = obj_type(fi, obj)
            if not t or off % 4 or off // 4 >= len(VTABLES[t]):
                continue
            meth = VTABLES[t][off // 4]
            # args[0] is this
            if meth == 'QueryInterface' and len(args) >= 3 and args[1] and args[2] and args[2].endswith('&'):
                g = int(args[1][2:-1], 16) if args[1].startswith('G:') else None
                nt = IID.get((gname.get(g) or '').lstrip('_')) if g else None
                changed |= set_type(norm(fi, args[2][:-1]), nt)
            mk = MAKERS.get((t, meth))
            if mk and mk[0] < len(args) and args[mk[0]] and args[mk[0]].endswith('&'):
                changed |= set_type(norm(fi, args[mk[0]][:-1]), mk[1])
        for fi, dst, v in stores:
            t = val_type(fi, v)
            if t:
                changed |= set_type(norm(fi, dst), t)
        for fi, callee, ecx, args in argpass:
            ci = bisect.bisect_left(starts, callee)
            if ci >= len(funcs) or funcs[ci].va != callee:
                continue
            # A typed pointer passed by value: the callee's parameter holds it.
            for k, v in enumerate(args):
                t = val_type(fi, v)
                if t:
                    changed |= set_type(f'{callee:x}:arg{k}', t)
                elif v and v.endswith('&'):
                    # The address of a slot: the callee writes or reads through it; type follows the slot.
                    t2 = typed.get(norm(fi, v[:-1]))
                    tcallee = typed.get(f'{callee:x}:arg{k}+deref')
                    if t2:
                        changed |= set_type(f'{callee:x}:arg{k}+deref', t2)
                    elif tcallee:
                        changed |= set_type(norm(fi, v[:-1]), tcallee)
            t = val_type(fi, ecx)
            if t:
                changed |= set_type(f'{callee:x}:this', t)

    out = AO / 'platform-calls.tsv'
    rows = []
    for fi, va, name, args in calls_imp:
        rows.append((va, funcs[fi], 'import', name))
    for fi, va, obj, off, args in com_calls:
        t = obj_type(fi, obj)
        if t and off % 4 == 0 and off // 4 < len(VTABLES[t]):
            rows.append((va, funcs[fi], t, VTABLES[t][off // 4]))
    with open(out, 'w') as f:
        f.write('site\tfunction_address\tfunction\tgame\tinterface\tcall\n')
        for va, fn, kind, name in sorted(rows, key=lambda r: r[0]):
            f.write(f'0x{va:08x}\t0x{fn.va:08x}\t{fn.name}\t{"game" if is_game(va) else "library"}\t{kind}\t{name}\n')
    n = collections.Counter((k, 'game' if is_game(va) else 'library') for va, _, k, _ in rows)
    print(f'{out}: {len(rows)} call sites; {dict(n)}; typed slots {len(typed)}; rounds {rounds}')
    dll = {fn: d.lower() for d, fns in x.imports().items() for fn in fns}
    write_doc([r for r in rows if is_game(r[0])], [r for r in rows if not is_game(r[0])], dll)
    return typed, com_calls, funcs, norm


# What the SDL layer stands in for: each imported function's group. Anything not named falls to its DLL's group.
GROUPS = [
    ('display', 'Display: DirectDraw and GDI', r'^DirectDrawCreate$|^IDirectDraw', ['gdi32.dll']),
    ('window', 'The window and its messages', r'^(CreateWindowExA|RegisterClassA|DefWindowProcA|ShowWindow|SetWindowPos|'
     r'SetWindowLongA|GetWindowPlacement|SetWindowPlacement|AdjustWindowRect|DestroyWindow|FindWindowA|'
     r'SetForegroundWindow|SetFocus|InvalidateRect|BeginPaint|EndPaint|GetDC|ReleaseDC|GetSystemMetrics|'
     r'SystemParametersInfoA|LoadIconA|MapWindowPoints|ClientToScreen|PeekMessageA|TranslateMessage|DispatchMessageA|'
     r'PostMessageA|PostQuitMessage|WaitMessage|RegisterWindowMessageA|GetMessagePos|SetWindowTextA|EnableWindow|'
     r'LoadStringA)$', []),
    ('input', 'Keyboard and mouse', r'^(GetAsyncKeyState|GetKeyState|GetCursorPos|SetCursorPos|ShowCursor|ClipCursor|'
     r'SetCapture|ReleaseCapture|GetCaretBlinkTime)$', []),
    ('dialogs', 'Dialogs and message boxes', r'^(MessageBoxA|DialogBoxParamA|EndDialog|GetDlgItem|SendDlgItemMessageA|'
     r'SetDlgItemTextA|GetDlgItemTextA|MessageBeep)$', ['comdlg32.dll']),
    ('rects', 'Rectangle helpers (plain arithmetic)', r'^(PtInRect|IntersectRect|SetRect)$', []),
    ('sound', 'Sound: DirectSound, MCI, wave out', r'^DirectSoundCreate$|^IDirectSound|^mci|^waveOut', []),
    ('movies', 'Movies: Smacker', r'^Smack', ['smackw32.dll']),
    ('network', 'Network: DirectPlay and its lobby (COM)', r'^IDirectPlay|^DirectPlay|^CoCreateInstance$|'
     r'^CoInitialize$|^CoUninitialize$', ['dplayx.dll', 'ole32.dll']),
    ('time', 'Time and timers', r'^(QueryPerformanceCounter|QueryPerformanceFrequency|GetTickCount|Sleep|'
     r'GetSystemTime|GetLocalTime|GetSystemTimeAsFileTime|FileTimeToSystemTime|FileTimeToLocalFileTime|'
     r'SystemTimeToFileTime|GetTimeZoneInformation)$|^time', []),
    ('threads', 'Threads and locks', r'CriticalSection$|^(CreateEventA|InterlockedExchange)$', []),
    ('files', 'Files, folders and drives', r'^(CreateFileA|ReadFile|WriteFile|SetFilePointer|CloseHandle|GetFileSize|'
     r'GetFileType|DeleteFileA|CopyFileA|MoveFileA|FindFirstFileA|FindNextFileA|FindClose|GetFileAttributesA|'
     r'SetFileAttributesA|CreateDirectoryA|GetCurrentDirectoryA|GetFullPathNameA|GetTempPathA|GetDriveTypeA|'
     r'GetFileTime|SetEndOfFile|FlushFileBuffers|CreateFileMappingA|GetModuleFileNameA|GetWindowsDirectoryA|'
     r'GetSystemDirectoryA)$', []),
    ('registry', 'The registry', r'^Reg|^GetUserNameA$', ['advapi32.dll']),
    ('memory', 'Memory', r'^(VirtualAlloc|VirtualFree|VirtualQuery|HeapAlloc|HeapFree|HeapReAlloc|HeapCreate|'
     r'HeapDestroy|HeapSize|GetProcessHeap|GlobalMemoryStatus|IsBadReadPtr|IsBadWritePtr|IsBadCodePtr)$', []),
    ('system', 'The system, the crash report and the rest', None, ['kernel32.dll', 'user32.dll', 'version.dll']),
]


def group_of(name, d):
    """By name first, then by DLL; 'system' takes the rest."""
    for key, _, pat, _ in GROUPS[:-1]:
        if pat and re.search(pat, name):
            return key
    for key, _, _, dlls in GROUPS:
        if d in dlls:
            return key
    return 'system'


def write_doc(game_rows, lib_rows, dll):
    doc_path = ROOT / 'docs' / 'platform.md'
    sites = collections.defaultdict(list)
    for va, fn, kind, name in game_rows:
        call = name if kind == 'import' else f'{kind}::{name}'
        sites[call].append(fn.name)
    groups = collections.defaultdict(list)
    for call, callers in sites.items():
        d = dll.get(call, '')
        if call.startswith('IDirectDraw'):
            d = 'ddraw (COM)'
        elif call.startswith('IDirectSound'):
            d = 'dsound (COM)'
        elif call.startswith('IDirectPlay'):
            d = 'dplayx (COM)'
        elif not d:     # imported by ordinal (dsound, smackw32, dplayx): name the DLL by the stub's name
            d = next((v for k, v in (('Smack', 'smackw32'), ('DirectSound', 'dsound'), ('DirectPlay', 'dplayx'))
                      if call.startswith(k)), '')
        groups[group_of(call, dll.get(call, ''))].append((call, d.replace('.dll', ''), callers))
    tables = {}
    for key, title, _, _ in GROUPS:
        out = ['| Call | From | Sites | Called from |', '|---|---|--:|---|']
        for call, d, callers in sorted(groups.get(key, []), key=lambda r: (r[0].split('::')[0], -len(r[2]), r[0])):
            c = collections.Counter(callers)
            names = [f'{k}' + (f' ×{v}' if v > 1 else '') for k, v in sorted(c.items(), key=lambda kv: (-kv[1], kv[0]))]
            shown = ', '.join(names[:8]) + (f', and {len(names) - 8} more' if len(names) > 8 else '')
            out.append(f'| {call} | {d} | {len(callers)} | {shown} |')
        n = sum(len(c) for _, _, c in groups.get(key, []))
        out.append(f'| **{len(groups.get(key, []))} calls** | | **{n}** | |')
        tables[key] = '\n'.join(out)
    lib = collections.Counter(name for _, _, kind, name in lib_rows if kind == 'import')
    tables['library'] = (f'The C runtime and the VFX library make {sum(lib.values())} more calls to {len(lib)} '
                         f'functions: ' + ', '.join(sorted(lib)) + '.')
    doc = doc_path.read_text()
    used = set()

    def fill(mt):
        g = mt.group(1)
        used.add(g)
        if g not in tables:
            raise SystemExit(f'docs/platform.md names a group the tool has not: {g}')
        return f'<!-- platform: {g} -->\n{tables[g]}\n<!-- /platform -->'
    doc = re.sub(r'<!-- platform: (.+?) -->.*?<!-- /platform -->', fill, doc, flags=re.S)
    missing = [k for k in tables if k not in used]
    if missing:
        raise SystemExit(f'groups with no place in docs/platform.md: {missing}')
    doc_path.write_text(doc)
    print(f'{doc_path}: {len(sites)} calls in {len([k for k in groups])} groups')


if __name__ == '__main__':
    main()
