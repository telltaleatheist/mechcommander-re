"""The cases the random steps of test_logistics_briefscreen.py leave out, on the briefing screen (0x006da4b0 to 0x006dd760): the
operation's movie started, hidden, over, stopped and cut off by the screen's end; the picture kept from the last movie, with
the voice still speaking and a network game joined during the wait; a movie asked for; the lobby's and the chat's timers; the
launch with a required mech left behind and with more than 50 units; slots with a mech, a vehicle or neither; a network
game's tonnages with an index past the end of its list; the empty lists; and the screen destroyed twice. Run after a round's
steps, before the boxes go.
"""
import ctypes
import random
import shutil
import struct
from pathlib import Path

import test_logistics_brief as tbr
import test_widgets as tw
from brief_corners import ART, BriefCorners, DIALOG_VTABLE, INTERSECT_RECT
from brief_corners import SIGS as BRIEF_SIGS
from heaps import s32
from test_logistics_panes import LOBJ_NEW, PANE_INIT0, PANE_INIT5, PANE_NEW, PANE_VTABLE
from test_widgets import u

I32, S = ctypes.c_int32, ctypes.c_char_p
MPLAYER, MOVIE_OVER, IN_DEMO, UPDATE_DISPLAY, IS_CHANNEL = 0x007a9e2c, 0x007ab294, 0x00808798, 0x0061e2e0, 0x0073a6c0
MOVIE_PATH, REMOVE_TIMERS = 0x0079447c, 0x00615640
DRAW_BG, DISPLAY, DESTROY, MP_CALC, CALC, DRAW_BAR, SET_OP, STOP, SET_DEPLOY = (
    0x006da9c0, 0x006db5b0, 0x006db6e0, 0x006db880, 0x006dbb10, 0x006dbee0, 0x006dcf30, 0x006dd3b0, 0x006dd410)
PANE_DTOR, PANE_DELETE = 0x006da980, 0x007275a0
SMACK = {0x77a34c: 12, 0x77a348: 4, 0x77a344: 16}  # SmackOpen, SmackClose, SmackColorRemap: what each pops
SIGS = {k: BRIEF_SIGS[k] for k in ('probe_load_strings', 'probe_lb_font', 'probe_bc_dialog', 'probe_bc_pixels', 'probe_bc_deactivate')}
SIGS.update({'probe_bsc_dialog': ([], None), 'probe_bsc_set': ([I32, I32], None), 'probe_bsc_get': ([I32], I32),
             'probe_bsc_movie': ([S, S], None), 'probe_bsc_movie_end': ([I32, I32, S], None),
             'probe_bsc_deploy': ([I32] * 3, None), 'probe_bsc_pane': ([], None)})
LAUNCH = (0x210, 0x150)
CASES = ('movies', 'movies over', 'movies stopped', 'movie ends', 'joins', 'requests', 'timers', 'lobby timers', 'hovers', 'slots',
         'launches', 'refused', 'too many', 'stray', 'tonnages', 'empty lists', 'panes', 'destroyed')


class ScreenCorners:
    slot, limit, set_field, item = BriefCorners.slot, BriefCorners.limit, BriefCorners.set_field, BriefCorners.item
    port_pixels, count = BriefCorners.port_pixels, BriefCorners.count

    def corner_setup(self):
        """The refusal dialog on both sides, the exe's own texts, and a movie of the game's."""
        o, p, lg = self.o, self.probe, self.logistics
        for name, (args, res) in SIGS.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = args, res
        install = tw.ROOT / 'game' / 'install'
        exe = next(f for f in install.iterdir() if f.name.upper() == 'MCX.EXE')
        if not p.probe_load_strings(str(exe).encode()):
            raise SystemExit('FAIL: the port could not read the exe\'s strings')
        art, made = Path(self.art_dir.name), random.Random(1409)
        for name, (w, h) in ART.items():
            self.tga(art / f'{name}.tga', w, h, made)
        for addr, k in ((0x7ab1b8, 0), (0x7ab1c0, 1), (0x7ab1a0, 1), (0x7ab198, 0), (0x7ab1a4, 0), (0x7ab1b0, 1)):
            o.u32(addr, self.fonts_at[k])
        p.probe_lb_font()
        o.stub_import(tw.GET_CURSOR_POS, lambda o_: (o_.write(o_.arg(0), bytes(8)), 1)[1], 4)
        o.stub_import(INTERSECT_RECT, BriefCorners.intersect, 12)
        dialog = o.call(LOBJ_NEW, stack_args=(0x4ec,))
        o.call(tw.OBJ_CTOR, ecx=dialog)
        o.write(dialog + 0x4ac, bytes(0x4ec - 0x4ac))
        o.u32(dialog, DIALOG_VTABLE)
        self.vc(dialog, 0x04, 0, 0, 0, 0, 0)
        o.u32(lg + 0x18a8, dialog)
        self.dialog = dialog
        p.probe_bsc_dialog()
        # The movie.
        movie = next(f for f in install.rglob('*') if f.name.upper() == 'PILOT00D.SMK')
        shutil.copyfile(movie, art / 'opmovie.smk')
        self.movie_path = (str(art) + '/').encode()
        if len(self.movie_path) > 79:
            raise SystemExit('FAIL: the temporary folder\'s path is too long for moviePath')
        o.write(MOVIE_PATH, self.movie_path + b'\0')
        self.smack = o.alloc(0x400)
        o.write(self.smack, movie.read_bytes()[:16])
        self.open = 0
        for at, pops in SMACK.items():
            o.stub_import(at, {12: self.smack_open, 4: self.smack_close}.get(pops, lambda o_: 0), pops)
        self.joins = 0
        o.stub_function(IS_CHANNEL, self.channel_playing, 4)
        o.stub_function(UPDATE_DISPLAY, self.update_display, 0)
        o.stub_function(REMOVE_TIMERS, self.remove_timers, 4)
        self.cases = {}
        self.compare_heap(self.lheap, 'logisticsHeap', 'the dialog')

    # --- the stand-ins ---
    def smack_open(self, o_):
        name, at = b'', o_.arg(0)
        while o_.read(at + len(name), 1) != b'\0':
            name += o_.read(at + len(name), 1)
        if name != self.movie_path + b'opmovie.smk' or (o_.arg(1), o_.arg(2)) != (0xfe000, 0xffffffff):
            self.fail(f'{self.case}: the original opens {name!r}, {o_.arg(1):#x}, {o_.arg(2):#x}')
        self.open += 1
        return self.smack

    def smack_close(self, o_):
        self.open -= int(o_.arg(0) == self.smack)
        return 0

    def channel_playing(self, o_):
        self.l12log += [67, s32(o_.arg(0))]
        self.channel, was = max(self.channel - 1, 0), self.channel
        return was

    def remove_timers(self, o_):
        if o_.arg(0) == self.fs:
            self.timers = []
        return 0

    def update_display(self, o_):
        self.l12log.append(68)
        if self.joins:
            o_.u32(MPLAYER, self.mp)
        return 0

    # --- helpers ---
    def both(self, off, what, value):
        self.o.u32(self.fs + off, u(value))
        self.probe.probe_bsc_set(what, value)

    def net(self, on):
        self.o.u32(MPLAYER, self.mp if on else 0)
        self.probe.probe_bsc_set(9, int(on))

    def voice(self, times, joins=0):
        self.channel, self.joins = times, joins
        self.probe.probe_bsc_set(0, times)
        self.probe.probe_bsc_set(1, joins)

    def movie(self, on):
        self.o.u32(self.logistics + 0x18b8, self.string('opmovie') if on else 0)
        self.probe.probe_bsc_movie(self.movie_path, b'opmovie' if on else None)

    def start(self, case):
        """A solo game with nothing playing, asked for or limited; no unit in a slot."""
        self.case = f'{self.where}, {case}'
        self.net(0)
        self.movie(0)
        self.voice(0)
        self.scall(6, 'StopSmackerMovies', STOP)
        fs, lg = self.fs, self.logistics
        for what, value, addr in ((1, 0, MOVIE_OVER), (2, 0, IN_DEMO), (3, 0, fs + 0x4c8), (5, 0, lg + 0x18c0), (6, 0, fs + 0x5c8),
                                  (7, 0, fs + 0x4c4), (8, 0, fs + 0x4cc)):
            self.misc(what, value, addr)
        self.both(0x54, 3, -1)
        self.both(0x4d0, 4, 0)
        self.both(0x4d4, 10, 0)
        for s in range(12):
            self.slot(s)
        self.limit(1000, 0)
        self.set_global(tbr.CUR_TON, 100, 0)
        self.required(1)
        self.cmp12(self.case)

    def required(self, value):
        self.o.u32(self.logistics + 0x18f4, value)
        self.probe.probe_bsc_set(8, value)

    def want(self, said, what):
        if not said:
            self.fail(f'{self.case}: {what}')

    def done(self, case, what=''):
        self.count(case)
        self.cmp12(f'{self.case}: {what or case}', heap=True)

    def play(self):
        """The operation again, with its movie."""
        o, fs = self.o, self.fs
        self.misc(7, -1, fs + 0x4c4)
        self.movie(1)
        self.scall(5, 'setUpOperation', SET_OP)
        window = o.r32(fs + 0x4f8)
        self.want(window and self.open == 1, 'the original plays no movie')
        got = [self.probe.probe_bsc_get(k) for k in (4, 5, 2)]
        want = [o.r32(self.smack + 4), o.r32(self.smack + 8), o.r32(fs + 0x470)]
        self.want(got == want, f'the movie\'s size and the screen\'s children: port {got}, original {want}')
        got = [self.probe.probe_bsc_get(k) for k in range(7, 11)]
        want = [s32(o.r32(window + off)) for off in (0xc, 0x10, 0x14, 0x18)]
        self.want(got == want, f'the movie\'s window: port {got}, original {want}')
        return window

    def children(self):
        port, original = self.probe.probe_bsc_get(2), self.o.r32(self.fs + 0x470)
        self.want(port == original, f'the screen\'s children: port {port}, original {original}')

    def show_movie(self, on):
        self.vc(self.o.r32(self.fs + 0x4f8), 0xfc, on)
        self.probe.probe_bsc_set(6, on)

    # --- the cases ---
    def corners(self, rnd):
        """False when the round has no mech or no vehicle."""
        if not self.nm or not self.nv:
            return False
        self.where, self.was = f'round {rnd} corners', self.o.r32(MPLAYER)
        self.movies()
        self.movie_end()
        self.timers_of()
        self.hover_cases()
        self.launches()
        self.tonnages()
        self.empty_lists()
        self.a_pane()
        self.start('the end')
        self.net(self.was != 0)
        self.count('rounds')
        return True

    def movies(self):
        for how in ('stopped', 'over', 'over in the demo', 'escape'):
            self.start(f'a movie, {how}')
            self.play()
            self.done('movies')
            self.show_movie(0)
            self.cmp12(f'{self.case}: hidden')
            if how == 'escape':
                self.misc(1, 1, MOVIE_OVER)
                self.ev12(8, 5, 5, 0x1b, 0, 1)
                self.want(self.open == 1, 'escape stopped a movie that is over')
                self.cmp12(f'{self.case}: escape, over')
                self.misc(1, 0, MOVIE_OVER)
                self.ev12(8, 5, 5, 0x1b, 0, 1)
            elif how == 'stopped':
                self.scall(1, 'display', DISPLAY)
                self.cmp12(f'{self.case}: display')
                self.scall(6, 'StopSmackerMovies', STOP)
            else:
                self.misc(1, 1, MOVIE_OVER)
                self.misc(2, int(how != 'over'), IN_DEMO)
                self.scall(1, 'display', DISPLAY)
                self.children()
                self.want((s32(self.o.r32(self.fs + 0x4c4)) == 0) == (how == 'over'), 'the wrong end of a movie')
                self.done('movies over')
                self.scall(6, 'StopSmackerMovies', STOP)
            self.want(self.open == 0 and not self.o.r32(self.fs + 0x4f8), 'the original left the movie open')
            self.done('movies stopped')
        self.start('a screen that is not showing')
        self.both(0x54, 3, 0)
        self.misc(1, 1, MOVIE_OVER)
        self.scall(1, 'display', DISPLAY)
        self.cmp12(self.case)
        self.start('a movie asked for')
        self.movie(1)
        self.misc(7, -1, self.fs + 0x4c4)
        self.misc(5, 1, self.logistics + 0x18c0)
        for playing in (0, 1):
            self.scall(1, 'display', DISPLAY)
            self.want(self.open == playing, f'{self.open} movies open, not {playing}')
            self.done('requests')

    def movie_end(self):
        """The picture kept from the last movie, with the voice on for 0, 2 and 1 checks; a network game joined in the last."""
        o, made = self.o, random.Random(self.where)
        self.start('the picture kept from a movie')
        port = self.new_lport()
        o.call(tbr.LPORT_INIT, ecx=port, stack_args=(0xb0, 0x84, u(-1)))
        pixels = bytes(made.randrange(256) for _ in range(0xb0 * 0x84))
        o.write(o.r32(o.r32(port + 0xc)), pixels)
        o.u32(self.fs + 0x4e0, port)
        self.probe.probe_bsc_movie_end(0xb0, 0x84, pixels)
        for times, joins in ((0, 0), (2, 0), (1, 1)):
            self.start(f'the voice on {times} times, {joins} joined')
            self.voice(times, joins)
            if joins:
                self.movie(1)
                self.misc(7, -1, self.fs + 0x4c4)
                self.scall(5, 'setUpOperation', SET_OP)
                self.want(self.open == 0 and o.r32(MPLAYER), 'a movie after joining')
                self.want(self.probe.probe_bsc_get(0) == 1, 'the port has not joined')
                self.count('joins')
            else:
                self.play()
            self.want(self.l12log.count(68) == times, f'the original waited {self.l12log.count(68)} times')
            self.done('movie ends')

    def timers_of(self):
        o, lg = self.o, self.logistics
        self.start('the timers')
        for blinking in (0, -1):
            self.both(0x4d0, 4, blinking)
            self.ev12(0x13, 5, 5, 0, 5)
            self.want(s32(o.r32(self.fs + 0x4d0)) == -1 - blinking, 'the chat did not blink')
            self.done('timers')
        self.ev12(0x13, 5, 5, 0, 7)
        self.done('timers')
        for flags in range(4):
            self.start(f'a network operation, lobby timers {flags}')
            self.net(1)
            for k, off in enumerate((0x4e4, 0x4e8)):
                o.u32(o.r32(lg + off) + 0x4c0, flags >> k & 1)
            self.probe.probe_bsc_set(5, flags)
            if flags & 1:
                self.misc(8, 1, self.fs + 0x4cc)
                self.both(0x4d4, 10, 1)
                self.timers.append(5)
                self.probe.probe_bsc_set(11, 5)
            self.scall(5, 'setUpOperation', SET_OP)
            self.want(self.l12log.count(76) == bin(flags).count('1') and 5 not in self.timers, 'the wrong timers went')
            self.done('lobby timers')
        self.probe.probe_bsc_set(5, -1)

    def hover_cases(self):
        o, lg = self.o, self.logistics
        self.start('another screen on')
        o.u32(lg + 0x4b4, 0)
        self.probe.probe_bsc_set(2, 0)
        for typ, x, y in ((7, 5, 0x14), (1, *LAUNCH)):
            self.ev12(typ, x, y)
        self.want(not self.l12log, 'the screen answers with another one on')
        self.done('hovers')
        o.u32(lg + 0x4b4, self.fs)
        self.probe.probe_bsc_set(2, 1)
        for ready in (0, -1):
            self.start(f'hovers, ready {ready}')
            self.misc(3, ready, self.fs + 0x4c8)
            self.scall(0, 'drawBackground', DRAW_BG)  # (no hover picture left on it)
            for x, y in ((2, 2), (0xcf, 0xc), (5, 0x3a), (5, 0x4c)):
                self.ev12(7, x, y)
                self.done('hovers', f'at {x}, {y}')
            self.ev12(0x14, 0x300, 0x1b0)
            self.done('hovers', 'an event past the last kind')
        for s in (0, 5, 11):
            for mech, vehicle in ((-1, -1), (0, -1), (-1, 0)):
                self.start(f'slot {s} with {mech}, {vehicle}')
                self.slot(s, mech, vehicle)
                left, top = (o.r32(self.fs + 0x500 + 16 * s + 4 * k) for k in (0, 1))
                self.ev12(7, left + 5, top + 5)
                self.want(self.l12log, 'no tip')
                self.done('slots')

    def launch(self, case, code):
        self.ev12(1, *LAUNCH)
        self.want((66 in self.l12log) == (code == 66), f'the original {"did not launch" if code else "launched"}: {self.l12log}, {self.blog}, '
                  f'{s32(self.o.call(0x006fb420, ecx=self.logistics))}')
        self.done(case)

    def launches(self):
        o = self.o
        kept = s32(o.r32(self.mech(0) + 0x78))
        lists = [self.mlists[h] for h in self.mech_handles[:2]] + [self.lists[1][h] for h in self.vehicle_handles[:2]]
        for k, a in enumerate(lists):  # no other unit is required
            unit = o.r32(a)
            while unit:
                o.u32(unit + 0x7c, 0)
                unit = o.r32(unit + (0x254, 0xcc)[k // 2])
        self.probe.probe_bsc_set(12, 0)
        for deployed, off, tons in ((1, 0, 100), (1, 0, 1000), (1, 0, 1001), (0, 0, 100), (0, 1, 100), (0, 0, 1000), (0, 0, 1001), (0, 1, 1001), (0, 1, 0)):
            self.start(f'launch: the required mech deployed {deployed}, no limit {off}, {tons} tons')
            self.required(0)
            self.set_field(0, 0, 0x7c, 1)
            self.set_field(0, 0, 0x78, deployed)
            self.limit(1000, off)
            self.set_global(tbr.CUR_TON, tons, 0)
            self.scall(9, 'drawTonnageBar', DRAW_BAR)
            self.cmp12(f'{self.case}: the bar')
            goes = tons and (off or (deployed and tons <= 1000))
            self.launch('launches' if goes else 'refused', 66 if goes else 0)
        self.set_field(0, 0, 0x78, kept)
        self.set_field(0, 0, 0x7c, 0)
        was = s32(o.r32(lists[1] + 4))
        others = sum(s32(o.r32(a + 4)) for a in lists) - was
        for force in (0x32, 0x33, 0x40):
            self.start(f'launch with {force} units')
            o.u32(lists[1] + 4, force - others)
            self.probe.probe_bsc_set(7, force - others)
            self.launch('launches' if force == 0x32 else 'too many', 66 if force == 0x32 else 0)
            o.u32(lists[1] + 4, was)
            self.probe.probe_bsc_set(7, was)
            if force > 0x32:
                self.refusal(force)

    def refusal(self, force):
        buf = ctypes.create_string_buffer(0x400)
        self.probe.probe_cloadstring(0x373, buf, 0xfe)
        said = buf.value % (force, 0x32, force - 0x32)
        self.text = lambda number: said  # (what answer() looks for)
        try:
            BriefCorners.answer(self, 0x373)
        finally:
            del self.text

    def tonnages(self):
        """A group's search looks up the first group's vehicle in that slot (0x006db92b), not its own."""
        o = self.o
        tons = s32(struct.unpack('<f', struct.pack('<I', o.r32(self.vehicle(0) + 0x24)))[0].__int__())
        past = self.nv + 3
        for i in range(4):
            for what, first, other, total in (
                    ('an index past the end in the first group', (-1, past), (-1, 0), 0),
                    ('one beside a mech', (0, past), (-1, 0), None),
                    ('a good one', (-1, 0), (-1, 0), 2 * tons),
                    ('none in the first group', (-1, -1), (-1, 0), tons),
                    ('a mech past the end', (self.nm + 2, -1), (-1, -1), 0)):
                self.start(f'network tonnages, slot {i}: {what}')
                self.net(1)
                self.slot(i, *first)
                self.slot(8 + i, *other)
                self.scall(3, 'mpCalcTonnages', MP_CALC)
                got = s32(o.r32(tbr.CUR_TON))
                if total is None:
                    self.want(got == int(struct.unpack('<f', struct.pack('<I', o.r32(self.mech(0) + 0x24)))[0]), f'{got} tons')
                else:
                    self.want(got == total, f'{got} tons, not {total}')
                self.done('stray' if past in first else 'tonnages')
        for rows in (1, 2, 3):
            self.start(f'solo tonnages, {rows} groups')
            for s in range(12):
                self.slot(s, 0 if s % 2 else -1, 0, int(s < 4 * rows))
            self.scall(8, 'calcTonnages', CALC)
            self.done('tonnages')

    def empty_lists(self):
        """setUpDeploy with no mech, no vehicle and neither: on the boxes' own screen, then (neither) on the whole one."""
        o, p = self.o, self.probe
        ends = [self.mlists[self.mech_handles[1]], self.lists[1][self.vehicle_handles[1]]]
        self.start('empty lists')
        for which, empty in ((0, (1, 0)), (0, (0, 1)), (0, (1, 1)), (0, (0, 0)), (1, (1, 1))):
            kept = [o.read(a, 8) for a in ends]
            for a, off in zip(ends, empty):
                if off:
                    o.write(a, bytes(8))
            o.call(SET_DEPLOY, ecx=(self.scr, self.fs)[which])
            for a, data in zip(ends, kept):
                o.write(a, bytes(data))
            p.probe_bsc_deploy(which, *empty)
            self.case = f'{self.where}, no mechs {empty[0]}, no vehicles {empty[1]}, screen {which}'
            self.done('empty lists')
            self.check(self.case)
        self.want(o.r32(self.fs + 0x4c0), 'the original\'s screen keeps no list')

    def a_pane(self):
        """A pane's deleting destructor told not to free it, then freed."""
        o = self.o
        pane = o.call(PANE_NEW, stack_args=(0x508,))
        o.call(tw.OBJ_CTOR, ecx=pane)
        o.u32(pane, PANE_VTABLE)
        o.call(PANE_INIT0, ecx=pane)
        o.call(PANE_INIT5, ecx=pane, stack_args=(0x20, 0x20, 3, 3, 0))
        o.call(PANE_DTOR, ecx=pane, stack_args=(0,))
        o.call(PANE_DELETE, stack_args=(pane,))
        self.probe.probe_bsc_pane()
        self.case = f'{self.where}, a pane'
        self.done('panes')

    def closing(self):
        """The screen destroyed with its movie on, its last movie's picture and its list, and again when it is deleted."""
        self.start('destroyed')
        self.play()
        self.scall(2, 'destroy', DESTROY)
        self.want(self.open == 0 and not self.o.r32(self.fs + 0x4c0) and not self.o.r32(self.fs + 0x4e0), 'something is left')
        self.done('destroyed')
        self.net(self.was != 0)
