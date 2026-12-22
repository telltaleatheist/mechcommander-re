"""The corners of the file list, the generic screen and the splash screen (logistics/loggen.cpp, 0x006e1ae0 to 0x006e6260)
the random rounds of test_logistics_screens.py don't reach (MC1-441), on its heaps and compares: the list drawn with no
parent and on a multiplayer save, displayed with a background and two children, clicked and double-clicked off its rows;
the screen shown with no saves, without the movie, over a multiplayer list and hidden with a name being typed; palettes
that are elsewhere, missing, empty or refused; screens with a count below nothing, types, callbacks and settings they
don't know, tool buttons, splash screens destroyed, and one made with the heap too full for the shared port."""
import ctypes
import os
import random
from pathlib import Path

import port_corners as pc
import test_widgets as tw
from heaps import s32
from test_logistics_panes import LOBJ_NEW, LOBJ_VTABLE, info

I32 = ctypes.c_int32
FSP, GEN, SPL = 47, 48, 49
GENERIC_VTABLE, SPL_VTABLE, FSP_VTABLE = 0x00781be0, 0x00781aac, 0x0078196c
LTOOL_VTABLE, LBUTTON_VTABLE = 0x00781d14, 0x007816f0
SPL_CTOR, SPL_INIT, GEN_INIT, LOBJ_INIT = 0x006e4b70, 0x006e4d90, 0x006e3a10, 0x00710970
FIT_CTOR, FIT_DTOR, FIT_OPEN, FIT_CLOSE = 0x00649090, 0x006490d0, 0x00649ed0, 0x00649f50
TOGGLES = (0x00706170, 0x007061d0, 0x00706230)
NEGATIVE = -0x3fffffff  # four bytes an entry: the original's malloc is asked for 4, the loops see a count below nothing
BUTTON_ART = ('NormalArt|g_up.tga', 'GreyArt|g_gr.tga', 'PressArt|g_dn.tga', 'OverArt|g_ov.tga')
CASES = ('draws', 'displays', 'events', 'selections', 'shows', 'palettes', 'odd screens', 'odd splashes', 'destroyed', 'bare')


class Corners:
    malloc, free, fill, empty = pc.Corners.malloc, pc.Corners.free, pc.Corners.fill, pc.Corners.empty

    def __init__(self, t, write_folder):
        self.t, self.o, self.p, self.write_folder = t, t.o, t.probe, write_folder
        self.said, self.n, self.scripts = [], 0, 0
        for name in ('probe_heap_malloc', 'probe_heap_free', 'probe_ar_fatal_hooks', 'probe_ar_fatals',
                     'probe_write_folder'):
            fn = getattr(self.p, name)
            fn.argtypes, fn.restype = pc.SIGNATURES[name]
        self.p.probe_ls_splash_bare.argtypes, self.p.probe_ls_splash_bare.restype = [], None
        self.p.probe_ls_sized.argtypes, self.p.probe_ls_sized.restype = [I32, ctypes.c_char_p], I32
        o = self.o
        o.stub_function(pc.GENERAL_MSG, lambda o_: (self.said.append(self.text(o_.arg(0))), 0)[1])
        o.stub_function(tw.FATAL, lambda o_: (self.said.append(f'{o_.arg(0):08X} - {self.text(o_.arg(1))}'), 0)[1])
        o.stub_import(tw.GET_CURSOR_POS, lambda o_: (o_.write(o_.arg(0), bytes(8)), 1)[1], 4)
        self.p.probe_ar_fatal_hooks()
        art = Path(t.art_dir.name)
        self.p.probe_write_folder(str(art).encode())  # the error report's files
        (art / 'empty.tga').write_bytes(b'')
        self.away = str(art / 'g_bg.tga').encode()  # not under artPath: opened by its own name
        for case in CASES:
            t.seen.setdefault(case, 0)
        t.vtables[LTOOL_VTABLE] = t.vtables[LBUTTON_VTABLE]  # lToolButton: an lButton to the state compare

    def text(self, at):
        return self.t.ctext(at)

    def want(self, said, what):
        if not said:
            self.t.fail(f'corners {self.n}: {what}')

    def after(self, what):
        """The reports (GeneralMsg's and Fatal's: as many in the port, the last one's text the same), then everything."""
        buf = ctypes.create_string_buffer(1024)
        n = self.p.probe_ar_fatals(buf)
        said, self.said = self.said, []
        if n != len(said) or (said and said[-1] not in buf.value.decode('latin-1')):
            self.t.fail(f'{what}: {n} reports ({buf.value!r}), the original {said}')
        self.t.compare(what, heaps=True)

    def call(self, k, op, *args, text=None, what=''):
        t = self.t
        what = f'corners {self.n}: {what or op} {args}'
        self.n += 1
        got = self.rd.call(op, t.index(t.made[k]) if k >= 0 else -1, *args, text=text, what=what)
        self.after(what)
        return got

    def destroy(self, k):
        """destroy alone, so that what it leaves is compared before the delete runs it again."""
        t = self.t
        what = f'corners {self.n}: destroy {k}'
        self.n += 1
        t.vcall(t.made[k], 'destroy')
        self.p.probe_pc_call(k, 11, 0, 0, 0, 0, b'')
        used = t.blocks_in_use()
        for j, a in enumerate(t.made):
            if a and a not in used:
                t.made[j] = 0
                self.p.probe_wg_forget(j)
        t.walk()
        self.after(what)
        t.seen['destroyed'] += 1

    def delete(self, k):
        self.call(k, 702 if self.o.r32(self.t.made[k]) == SPL_VTABLE else 99, what=f'delete {k}')

    def index_of(self, k):
        return -1 if k is None else self.t.index(self.t.made[k])

    def screens(self, main=None, file_a=None, file_b=None, file_c=None, current=None):
        self.call(-1, 507, *[self.index_of(k) for k in (main, file_a, file_b, file_c, current)], what='the screens')

    def logistics(self, mission=-1, loading=0):
        self.call(-1, 506, mission, 1234, 0, 0, loading, what='the Logistics')

    # --- making ---
    def saves(self, names=('alpha', 'beta', 'gamma'), sols=('delta',), mpks=('beta', 'omega')):
        self.write_folder(self.t, random.Random(441), None)
        for f in os.listdir('s'):
            os.remove(os.path.join('s', f))
        for k, name in enumerate(names):
            self.p.probe_ls_write_save(f's/{name}.sav'.encode(), k % 2, k + 1, 100 * k, 1)
        for name in sols:
            self.p.probe_ls_write_save(f's/{name}.sol'.encode(), 0, 2, 50, 1)
        for name in mpks:
            Path(f's/{name}.mpk').write_bytes(b'x')

    def pane(self, h=80):
        t = self.t
        k = t.make_s(FSP, 10, 8, 120, h)
        self.call(k, 505, 0, what='no save pane')
        self.call(k, 500, text=b's/', what='the start folder')
        return k

    def screen(self, kind, elements, blocks=None, count=None, sized=False, what=''):
        """A generic or splash screen from `elements` (type, extra FIT lines, place), and `blocks` (the count, the lines'
        entries). `count`: the NumElements written when not the elements'.
        `sized`: an lObject of 200 by 150 first, for one with no background."""
        t, o = self.t, self.o
        lines = ['B|Elements', f'L|NumElements|{len(elements) if count is None else count}']
        for n, (typ, extra, place) in enumerate(elements):
            lines += [f'B|Element{n}', f'L|ElementType|{typ}']
            lines += [f'L|{name}|{v}' for name, v in zip(('Left', 'Top', 'Width', 'Height'), place)]
            lines += extra
        if blocks:
            lines += ['B|Blocks', f'L|Block Count|{blocks[0]}']
            lines += [f'U|Block{n}|' + ','.join(str(v) for v in b) for n, b in enumerate(blocks[1])]
        script = f'c{self.scripts}.fit'
        self.scripts += 1
        self.p.probe_ls_write_script(script.encode(), '\n'.join(lines).encode())
        what = f'corners {self.n}: make {script} {what}'
        self.n += 1
        size, vtable = (0x4e4, SPL_VTABLE) if kind == SPL else (0x4dc, GENERIC_VTABLE)
        a = o.call(LOBJ_NEW, stack_args=(size,))
        o.call(tw.OBJ_CTOR, ecx=a)
        o.write(a + 0x4ac, bytes(size - 0x4ac))
        o.u32(a, vtable)
        if kind == SPL:
            o.call(SPL_CTOR, ecx=a)
        fit = o.alloc(0x60)
        o.write(fit, bytes(0x60))
        o.call(FIT_CTOR, ecx=fit)
        self.want(s32(o.call(FIT_OPEN, ecx=fit, stack_args=(t.cstr(script), 1, 0x32))) == 0, f'{script} did not open')
        if sized:  # without a size of its own the original adds it to the screen window through a null frame (0x60f5df)
            o.call(LOBJ_INIT, ecx=a, stack_args=(0, 0, 200, 150, 0, 0))
            port = o.r32(a + 0x4ac)
            o.write(o.r32(o.r32(port + 0xc)), bytes(s32(o.r32(port + 4)) * s32(o.r32(port + 8))))
        o.call(SPL_INIT if kind == SPL else GEN_INIT, ecx=a, stack_args=(fit,))
        o.call(FIT_CLOSE, ecx=fit)
        o.call(FIT_DTOR, ecx=fit)
        o.u32(a + 0x4a0, t.log_event)
        t.made.append(a)
        k = len(t.made) - 1
        if sized:
            got = self.p.probe_ls_sized(int(kind == SPL), script.encode())
        else:
            got = (self.p.probe_ls_splash if kind == SPL else self.p.probe_ls_generic)(script.encode())
        self.want(got == k, f'{script}: the port made {got}, not {k}')
        n, array = s32(o.r32(a + 0x4c0)), o.r32(a + 0x4bc)
        for e in range(max(n, 0)):
            child = o.r32(array + 4 * e)
            if not 0 <= elements[e][0] <= (10 if kind == SPL else 5) or elements[e][0] in (2, 3):
                o.u32(array + 4 * e, 0)  # never written: what the heap held (the port's array is zeroed)
                continue
            vt = o.r32(child)
            if vt == FSP_VTABLE:
                t.fill_headers(child, k, e, 0x4411 + e)
            elif vt in (LBUTTON_VTABLE, LTOOL_VTABLE, LOBJ_VTABLE, 0x00781e5c, 0x00781f9c, 0x007820dc):
                t.fill_own(child, k, e, 0x9441 + e)
            if vt in (0x00781f9c, 0x00781e5c):
                t.fill_tab(child, k, e, 0x5441 + e)
        self.callbacks(k)
        t.walk()
        self.after(what)
        return k

    def callbacks(self, k):
        t, o = self.t, self.o
        a = t.made[k]
        n = max(s32(o.r32(a + 0x4c0)), 0)
        want = []
        for e in range(n):
            child = o.r32(o.r32(a + 0x4bc) + 4 * e)
            which = -1
            if child and o.r32(child) == LTOOL_VTABLE:
                callback = t.vcall_at(child, 0x144)
                routine = o.r32(callback + 4)
                which = 200 + TOGGLES.index(routine) if routine in TOGGLES else -1
            want.append(which)
        got = (I32 * max(n, 1))()
        self.p.probe_ls_callbacks(k, got)
        for e, which in enumerate(want):
            child = o.r32(o.r32(a + 0x4bc) + 4 * e)
            if child and o.r32(child) == LTOOL_VTABLE and got[e] != which:
                t.fail(f'corners {self.n}: tool button {e}: callback {got[e]} in the port, {which} in the original')

    def child(self, k, e):
        a = self.o.r32(self.o.r32(self.t.made[k] + 0x4bc) + 4 * e)
        return self.t.index(a)

    def element(self, k, e, op, *args, text=None, what=''):
        what = f'corners {self.n}: element {e} {what} {args}'
        self.n += 1
        got = self.rd.call(op, self.child(k, e), *args, text=text, what=what)
        self.after(what)
        return got

    # --- the file list ---
    def mouse(self, k, typ, x, y, what=''):
        _, gx, gy, *_ = info(self.t, self.t.made[k])
        self.call(k, 0, typ, gx + x, gy + y, 0, 0, what=f'{what} event {typ:#x} at {x}, {y}')

    def field(self, k, off):
        return self.o.r32(self.t.made[k] + off)

    def lists(self):
        t, seen = self.t, self.t.seen
        self.saves()
        self.logistics()
        k = self.pane()
        self.call(k, 4, 1, what='shown')  # draw does nothing for a list not showing
        self.call(k, 1, what='drawn with nothing selected')
        self.call(k, 502, 0, what='select')
        self.call(k, 1, what='a selection drawn')
        self.call(k, 715, -1, what='no parent')
        self.call(k, 502, -1, what='nothing selected, the headers as they were')
        self.call(k, 1, what='drawn with no parent')
        for index in (-1, 7):
            self.call(k, 502, index, what='nothing selected, no parent')
            seen['selections'] += 1
        self.call(k, 715, 0, what='the parent back')
        self.call(k, 59, what='displayed: the headers where they can be seen')
        seen['draws'] += 1
        # A multiplayer list: a selection drawn, with the save pane and without, before and after a mission is under way.
        self.call(k, 503, 1, what='multiplayer')
        self.call(k, 502, 1, what='select')
        self.call(k, 1, what='a multiplayer selection drawn')
        self.call(k, 505, 1, what='the save pane')
        self.logistics(mission=2)
        self.call(k, 1, what='a multiplayer save drawn in a mission')
        self.logistics()
        self.call(k, 505, 0, what='no save pane')
        self.call(k, 503, 0, what='single player')
        seen['draws'] += 2
        # Events of no kind it knows, a double click off the selection, a click with the name being typed elsewhere.
        self.call(k, 502, 0, what='select')
        for typ in (0, 0x1f, 0x100):
            self.mouse(k, typ, 3, 2, what='unknown')
            seen['events'] += 1
        h = s32(self.field(k, 0x54c))
        self.mouse(k, 0x10, 3, h + 1, what='double-click another row')
        self.want(s32(self.field(k, 0x508)) == 0, 'a double click moved the selection')
        self.call(k, 505, 1, what='the save pane')
        self.mouse(k, 1, 3, h + 1, what='type a name')
        edit = self.field(k, 0x548)
        self.want(edit != 0 and self.o.r32(edit + 0x474) == t.made[k], 'no name box')
        e = t.index(edit)
        self.rd.call(715, e, 0, what='corners: the name box elsewhere')
        self.mouse(k, 1, 3, h + 1, what='click with the name box elsewhere')
        self.want(self.o.r32(edit + 0x474) == t.objs[0], 'the name box came back')
        self.rd.call(715, t.index(edit), t.index(t.made[k]), what='corners: the name box back')
        seen['events'] += 2
        # A background (ScrollPane's own init), and two children.
        self.call(k, 703, 120, 80, 10, 8, text=b'g_bg.tga', what='a background')
        self.want(self.field(k, 0x4f0) != 0, 'no background')
        self.call(k, 715, 0, what='the parent back')  # the init dropped it, the screen still lists the pane
        self.call(k, 4, 1, what='shown')
        self.call(k, 59, what='displayed with a background')
        others = [t.make(0, x, 1, 20, 10, None, 1, 0) for x in (1, 30)]
        for other in others:
            self.call(k, 111, t.index(t.made[other]), what='a child')
        self.want(s32(self.field(k, 0x470)) >= 2, 'fewer than two children')
        self.call(k, 59, what='displayed with two children')
        seen['displays'] += 2
        for other in others:  # before the pane: its destroy would leave them
            self.delete(other)
        self.destroy(k)
        self.delete(k)

    # --- the generic screen ---
    def button(self, callback=None, art=True, place=(5, 5, 40, 20)):
        lines = [f'S|{a}' if art else f'S|{a.split("|")[0]}|NONE' for a in BUTTON_ART]
        lines += ['L|OverSFX|3', 'L|PressSFX|4']
        if callback is not None:
            lines.append(f'L|Callback|{callback}')
        return (1, lines, place)

    def background(self):
        return (0, ['S|NormalArt|g_bg.tga', 'O|UseBackPalette|1'], (0, 0, 200, 150))

    def listed(self, save_pane=None):
        lines = ['S|NormalArt|g_up.tga']
        if save_pane is not None:
            lines.append(f'O|SavePane|{save_pane}')
        return (5, lines, (20, 30, 100, 70))

    def shows(self):
        t, seen = self.t, self.t.seen
        self.saves()
        self.logistics()
        main = self.screen(GEN, [self.background()] + [self.button(None, place=(3 * n, 2 * n, 40, 20))
                                                        for n in range(11)], what='the main screen')
        # No SavePane in its list's element.
        files = self.screen(GEN, [self.background(), self.button(8), self.listed()], what='a file screen')
        self.want(s32(self.o.r32(t.objs[self.child(files, 2)] + 0x544)) == 0, 'a save pane it was not given')
        seen['odd screens'] += 1
        self.screens(main, files, files, None, main)
        self.saves(names=(), sols=())
        self.call(main, 4, 1, what='the main screen with no saves')
        for demo, movie in ((1, 0), (1, 1), (0, 0)):
            if movie:
                Path('mv/opening.smk').write_bytes(b'x')
            elif os.path.exists('mv/opening.smk'):
                os.remove('mv/opening.smk')
            self.call(-1, 509, demo, 64000000, what='demo and memory')
            self.call(main, 4, 1, what=f'the main screen, demo {demo}, movie {movie}')
            seen['shows'] += 1
        self.saves()
        self.screens(main, files, files, None, files)
        for multiplayer in (1, 0):
            self.element(files, 2, 503, multiplayer, what='multiplayer')
            self.call(files, 4, 1, what=f'the file screen shown, multiplayer {multiplayer}')
            seen['shows'] += 1
        # Hidden with a name being typed.
        self.element(files, 2, 505, 1, what='the save pane')
        _, gx, gy, *_ = info(t, t.objs[self.child(files, 2)])
        self.element(files, 2, 0, 1, gx + 3, gy + 1, 0, 0, what='type a name')
        self.want(self.o.r32(t.objs[self.child(files, 2)] + 0x548) != 0, 'no name box')
        self.call(files, 4, 0, what='hidden with a name typed')
        seen['shows'] += 1
        # No event routine.
        self.call(files, 482, 0, what='no event routine')
        for key in (0x1b, 0xd):
            self.call(files, 490, key, what='a key')
            seen['events'] += 1
        # Palettes: elsewhere, missing, empty, and the heap full.
        for name, got in ((self.away, 1), (b'nothing.tga', 0), (b'empty.tga', 0)):
            self.want(self.call(files, 508, text=name, what=f'palette {name!r}') == got, f'palette {name!r}')
            seen['palettes'] += 1
        self.fill(0)
        got = self.rd.call(508, t.index(t.made[files]), text=b'g_bg.tga', what='corners: palette, the heap full')
        self.empty()
        self.after('corners: palette, the heap full')
        self.want(got == 0, 'a palette with the heap full')
        seen['palettes'] += 1
        self.screens()
        for k in (files, main):
            self.destroy(k)
            self.delete(k)

    def unknown(self):
        t, seen = self.t, self.t.seen
        self.saves()
        place = (0, 0, 40, 30)
        art = ['S|NormalArt|g_up.tga']
        # A count below nothing, a type it doesn't know, callbacks it doesn't know.
        for elements, count in (([], NEGATIVE), ([(6, art, place)], None), ([(-1, art, place)], None),
                                ([self.background(), self.button(12), self.button(-1)], None)):
            sized = not elements or elements[0][0] != 0
            k = self.screen(GEN, elements, count=count, sized=sized, what=f'types {[e[0] for e in elements]}')
            self.destroy(k)
            self.delete(k)
            seen['odd screens'] += 1
        for elements in ([(11, art, place)], [(-1, art, place)],
                         [self.background(), self.button(0x2a), self.button(-1), self.button(0x1a)]):
            sized = elements[0][0] != 0
            k = self.screen(SPL, elements, sized=sized, what=f'types {[e[0] for e in elements]}')
            if sized:
                self.destroy(k)
            self.delete(k)
            seen['odd splashes'] += 1
        # A file list with no SavePane.
        k = self.screen(SPL, [self.background(), self.listed()], what='a list with no SavePane')
        self.delete(k)
        seen['odd splashes'] += 1

    def tools(self):
        t, seen = self.t, self.t.seen

        def tool(callback, art, x):
            typ, lines, place = self.button(callback, art, place=(x, 90, 40, 20))
            return (10, lines, place)

        k = self.screen(SPL, [self.background(), tool(0x29, True, 0), tool(0x2a, False, 45), tool(0x2b, True, 90),
                              tool(0, False, 135), tool(None, True, 0)], what='tool buttons')
        for e in range(1, 6):
            _, gx, gy, *_ = info(t, t.objs[self.child(k, e)])
            for typ in (1, 4, 1, 4):
                self.element(k, e, 0, typ, gx + 3, gy + 3, 0, 0, what=f'tool button event {typ}')
            self.element(k, e, 1, what='tool button drawn')
        self.call(k, 1, what='drawn')
        seen['odd splashes'] += 1
        self.delete(k)

    def splashes(self):
        """Splash screens with blocks. Those destroyed have no background: destroy frees the shared port under a screen
        that has it (the game only deletes them, and the destructor lets go of the port first)."""
        t, seen = self.t, self.t.seen
        unknown = [(11, ['S|NormalArt|g_up.tga'], (0, 0, 40, 30))]
        # Blocks of one byte each, shown on a screen with nothing but its first element.
        for elements in ([self.background()], unknown):
            sized = elements is unknown
            k = self.screen(SPL, elements, blocks=(2, [(0,), (1,)]), sized=sized, what='blocks of one element')
            for index in (0, 1):
                self.call(k, 700, index, what='showBlock')
            seen['odd splashes'] += 1
            # As the LAN screen: shown (its timer set), hidden (its timer gone).
            self.call(-1, 701, -1, self.index_of(k), what='the LAN screen')
            self.screens(current=k)  # with none current and no file screens, a null one is read
            for show in (1, 0):
                self.call(k, 4, show, what='the LAN screen shown and hidden')
            self.call(-1, 701, -1, -1, what='no splash screens')
            self.screens()
            if sized:
                self.destroy(k)
            self.delete(k)
        # A block count below nothing, and an element count below nothing: its blocks are refused.
        for blocks, count, elements in (((NEGATIVE, []), None, unknown), ((2, []), NEGATIVE, [])):
            for destroyed in (1, 0):
                k = self.screen(SPL, elements, blocks=blocks, count=count, sized=True,
                                what=f'blocks {blocks[0]}, count {count}')
                if destroyed:
                    self.destroy(k)
                self.delete(k)
                seen['odd splashes'] += 1

    def bare(self):
        """A splash screen made with room for itself alone: no shared port, then deleted."""
        t, o = self.t, self.o
        what = 'corners: a splash screen with no port'
        self.want(o.r32(0x008084f4) == 0, 'a splash screen still lives')
        self.fill((0x4e4 + 0xb) & ~3)
        a = o.call(LOBJ_NEW, stack_args=(0x4e4,))
        self.want(a != 0, 'no room for the screen')
        o.write(a + 0x4ac, bytes(0x4e4 - 0x4ac))
        o.call(SPL_CTOR, ecx=a)
        t.made.append(a)
        self.p.probe_ls_splash_bare()
        self.empty()
        self.want(o.r32(0x008084f0) == 0, 'the port was made')
        t.walk()
        self.after(what)
        self.call(len(t.made) - 1, 702, what='delete the bare splash screen')
        t.seen['bare'] += 1

    def run(self, rd):
        self.rd = rd
        self.screens()
        self.call(-1, 701, -1, -1, what='no splash screens')
        self.call(-1, 509, 0, 64000000, what='no demo')
        self.lists()
        self.shows()
        self.unknown()
        self.tools()
        self.splashes()
        self.bare()
        self.t.compare('corners: the end', heaps=True)
