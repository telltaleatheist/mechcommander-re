"""A whole mission's start and end through the port (MC1-187, docs/mission.md): Mission::StartScenario, run and the
results screen's end (its timer's 10, then EndScenario), on test_scninit_finish.py's world.

    .venv/bin/python tests/differential/test_mission_run.py

The world first loads mis0101 through Scenario::init on both sides and compares it (test_scninit_finish.py's run).
Then, on the port alone, that scenario is let go and each case below runs StartScenario, which loads mis0101 again
through the whole of Scenario::init (as "bridge", the logistics' copy, or by its name in a game segment), run's state
7 with no result and then with one, the results screen's timer 10 and so its destroy and EndScenario, which lets the
whole world go. Each case's ending, and what the hooks were called with, is checked against the original's code
(the asm, docs/mission.md's table), not run against it: the original side needs the interface's screens and the
loading world together (MC1-212). With the ASan probe (docs/testing.md), the same run checks the memory.

Cases: a solo mission (Solo: a .sol save, LoadGame 0x702cb7) won (logistics' main screen), lost (the campaign's
start1) and neither; a campaign mission won, lost, and the last one won (game over: the movie, or the demo's end);
a game segment; a network game, held or not.
"""
import ctypes
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import test_scninit_finish as tf  # noqa: E402
import test_scninit_parts as tp  # noqa: E402
import test_scninit_world as sw  # noqa: E402
from fastfiles import archives  # noqa: E402
from original import finish  # noqa: E402
from test_widgets import Fail  # noqa: E402

I32 = ctypes.c_int32
PI32 = ctypes.POINTER(I32)
ROOT = Path(__file__).resolve().parents[2]
SIGNATURES = {
    'probe_si_env': ([I32], None), 'probe_si_destroy_loaded': ([], None),
    'probe_ms_setup': ([], None), 'probe_ms_next_logistics': ([I32, I32, I32, ctypes.c_char_p], None),
    'probe_ms_results': ([I32, I32, I32], None), 'probe_ms_global': ([I32, I32], None),
    'probe_ms_mission': ([PI32], I32), 'probe_ms_log': ([PI32, I32], I32), 'probe_ms_text': ([ctypes.c_char_p, I32], I32),
    'probe_ms_clear_log': ([], None), 'probe_ms_callbacks': ([PI32], I32), 'probe_ms_call': ([I32, ctypes.c_char_p, I32], I32),
    'probe_ms_set': ([I32, I32], None), 'probe_ms_make_logistics': ([], None),
    'probe_mrun_gui': ([ctypes.c_char_p, ctypes.c_char_p], I32), 'probe_mrun_start': ([ctypes.c_char_p], I32),
    'probe_tables_count': ([], ctypes.c_uint32), 'probe_mrun_text_window': ([I32], None), 'probe_mrun_timer10': ([], I32), 'probe_mrun_net': ([I32, I32], None),
    'probe_mrun_scenario': ([ctypes.c_char_p], I32), 'probe_mrun_state': ([PI32], I32),
    'probe_mrun_paused': ([I32], None), 'probe_mrun_noise': ([I32], None), 'probe_ot_fastfile_slot': ([], None),
    'probe_fastfile_init': ([ctypes.c_char_p], I32), 'probe_res_artpath': ([ctypes.c_char_p], None), 'probe_ar_fatal_report': ([I32, ctypes.c_char_p, I32], I32),
}
# probe_ms_global's numbers.
SOLO, GAME_OVER, NEXT_STATE, SEGMENT, IN_DEMO, LAST, RESULT, IS_MP, PLANET = 0, 2, 3, 4, 5, 7, 8, 19, 22
WAIT = struct.unpack('<i', struct.pack('<f', 37.5))[0]
PLANET_ID, SENTINEL_NEXT = 3, 0x55
# (what, Solo, result, ScenarioId, LastScenario, game segment, InDemo, network: None or held)
CASES = [('a solo mission won', 1, 4, 2, 9, 0, 0, None),
         ('a solo mission lost', 1, 2, 2, 9, 0, 0, None),
         ('a solo mission neither won nor lost (3)', 1, 3, 2, 9, 0, 0, None),
         ('a campaign mission won', 0, 5, 2, 9, 0, 0, None),
         ('a campaign mission lost', 0, 1, 2, 9, 0, 0, None),
         ('the campaign\'s last mission won', 0, 4, 9, 9, 0, 0, None),
         ('the demo\'s last mission won', 0, 4, 9, 9, 0, 1, None),
         ('a game segment', 0, 4, 2, 9, 1, 0, None),
         ('a network game', 0, 4, 2, 9, 0, 0, 0),
         ('a network game held', 0, 4, 2, 9, 0, 0, 1)]


class MissionRun(tf.Finish):
    def __init__(self):
        super().__init__()
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        self.mr_cases = 0

    def after_f(self):
        try:
            super().after_f()
        except sw.Done:
            pass
        p = self.probe
        p.probe_si_env(1)
        try:
            p.probe_si_destroy_loaded()
            self.fatals_seen = 0
            self.check_reports('the loaded scenario let go')
            art = next(f for f in (ROOT / 'game' / 'install' / 'data' / 'art').iterdir() if f.name.upper() == 'ART.PAK')
            r = p.probe_mrun_gui(str(art).encode(), str(self.folder).encode())
            if r != 0:
                raise Fail(f'the screen and its windows: {r}')
            p.probe_mrun_text_window(1)
            p.probe_ot_fastfile_slot()  # ART.FST, the results screen's pictures (the game opens every .fst)
            if p.probe_fastfile_init(str(archives()['ART.FST']).encode()) != 1:
                raise Fail('ART.FST')
            p.probe_res_artpath(b'data\\art\\')
            (self.folder / 'data' / 'missions' / 'bridge.fit').write_bytes(self.last_files['data/missions/mis0101.fit'])
            self.tables_at_start = p.probe_tables_count()
            for case in CASES:
                self.mr_one(*case)
        finally:
            p.probe_si_env(0)
        raise sw.Done()

    def check_reports(self, what):
        p, buf, k, out = self.probe, ctypes.create_string_buffer(512), 0, []
        while p.probe_ar_fatal_report(k, buf, 512) >= 0:
            out.append(buf.value.decode('latin-1'))
            k += 1
        if len(out) > self.fatals_seen:
            raise Fail(f'{what}: reported: {out[self.fatals_seen:]}')

    def mr_taken(self):
        p = self.probe
        big = (I32 * 4096)()
        n = p.probe_ms_log(big, 4096)
        s = ctypes.create_string_buffer(0x1000)
        p.probe_ms_text(s, 0x1000)
        p.probe_ms_clear_log()
        return list(big[:n]), s.value.decode('latin-1')

    def mr_expect(self, what, got, want):
        if got != want:
            raise Fail(f'{self.mr_case}: {what}: {got}, the original\'s code gives {want}')

    def mr_words(self):
        buf = (I32 * 64)()
        n = self.probe.probe_ms_mission(buf)
        m = list(buf[:n])
        state = (I32 * 32)()
        n = self.probe.probe_mrun_state(state)
        return m, list(state[:n])

    def mr_callbacks(self):
        buf = (I32 * 64)()
        n = self.probe.probe_ms_callbacks(buf)
        return [v for v in buf[:n] if v in (2, 3)]

    def mr_one(self, what, solo, result, sid, last, segment, demo, net):
        p = self.probe
        self.mr_case = what
        p.probe_ms_setup()
        for k, v in ((SOLO, solo), (GAME_OVER, 0), (NEXT_STATE, SENTINEL_NEXT), (SEGMENT, segment), (IN_DEMO, demo),
                     (LAST, last), (RESULT, 0), (IS_MP, 1), (PLANET, PLANET_ID)):
            p.probe_ms_global(k, v)
        p.probe_mrun_net(0, 0)
        p.probe_ms_results(0, 0, 0)
        p.probe_ms_set(0, 11), p.probe_ms_set(2, sid), p.probe_ms_set(4, WAIT), p.probe_ms_set(1, 7)
        p.probe_ms_next_logistics(0, 0, sid, b'')
        p.probe_ms_make_logistics()

        # StartScenario.
        if p.probe_mrun_start(b'mis0101') != 1:
            raise Fail(f'{what}: StartScenario: no scenario')
        self.check_reports(f'{what}: StartScenario')
        log, text = self.mr_taken()
        want = ([14, PLANET_ID, 0] if solo == 0 else []) + ([5] if segment == 0 else []) + [4, 10]
        self.mr_expect('StartScenario\'s calls', log, want)
        self.mr_expect('StartScenario\'s names given', text, 'mis0101|bridge|' if segment == 0 else '')
        m, st = self.mr_words()
        self.mr_expect('StartScenario: state, results screen, logistics, globalLogPtr, +0x34 == +0x38, +0x44',
                    [m[0], m[10], m[14], m[15], m[6] == m[7], m[9]], [7, 1, 0, 1, True, 0])
        self.mr_expect('StartScenario: scenarioCallback, interfaceUpdateCallback, a scenario, scenarioResult, '
                    'StartingResourcePoints == ResourcePoints, application +0x4c8, the main window',
                    [st[0], st[1], st[2], st[9], st[8], st[13], st[15]], [1, 1, 1, 0, 1, 1, 1])
        cb = self.mr_callbacks()
        self.mr_expect('the callbacks after StartScenario: playScenario\'s, the mouse\'s', [cb.count(2), 3 in cb], [1, True])
        script = ctypes.create_string_buffer(0x50)
        noise = p.probe_mrun_scenario(script)
        script = script.value.decode('latin-1')

        # run's state 7: no result yet, then the result.
        p.probe_ms_call(5, b'', 0)
        self.mr_expect('run with no result: state', self.mr_words()[0][0], 7)
        p.probe_ms_global(RESULT, result)
        p.probe_ms_call(5, b'', 0)
        self.mr_expect(f'run with result {result}, the noise on ({noise}): state', self.mr_words()[0][0], 7 if noise else 6)
        p.probe_mrun_noise(0)  # (the scenario's run turns it off)
        p.probe_ms_call(5, b'', 0)
        self.mr_expect(f'run with result {result}, the noise off: state', self.mr_words()[0][0], 6)
        self.check_reports(f'{what}: run')
        self.mr_taken()

        # The results screen's timer 10: the screen let go, EndScenario, then the screen's ending.
        if net is not None:
            p.probe_mrun_net(1, net)
        p.probe_ms_global(SOLO, solo)
        p.probe_mrun_paused(1)
        if p.probe_mrun_timer10() != 1:
            raise Fail(f'{what}: no results screen')
        self.check_reports(f'{what}: the end')
        self.mr_expect('the shape tables registered after EndScenario (a freed block still registered: MC1-221)',
                       p.probe_tables_count(), self.tables_at_start)
        log, text = self.mr_taken()
        m, st = self.mr_words()
        won, lost = result > 3, result < 3
        game_over = won and not solo and sid == last
        checks = [] if (solo or net is not None) else [14, PLANET_ID, 0]
        bridge = segment == 0 and net is None
        want = checks + ([9] if bridge else []) + [11]
        want_text = script + '|' if bridge else ''
        # (state, movieId, scenarioId, logistics' mission or None, Solo, gameOver, nextGameState, the logistics made)
        if won and solo:
            want += [1, 21, 0, 3, 1, 1]
            end = (3, 7, sid, sid, 0, 0, SENTINEL_NEXT, True)
        elif lost and solo:
            want += [1, 6, 1, 0, 7, 0, 3, 1, 0]
            want_text += 'start1|.pkk|'
            end = (3, 1, 0, 0, 1, 0, SENTINEL_NEXT, True)
        elif segment or game_over:
            if segment:
                end = (0x10, 7, -1, None, solo, 0, SENTINEL_NEXT, False)
            elif demo:
                end = (0x14, 2, -1, None, solo, 1, 0x14, False)
            else:
                end = (0xa, 3, -1, None, solo, 1, 0xa, False)
        elif net is not None:
            want += [1, 21, 0, 3, 1, 1] + ([15, 13] if net else [])
            end = (3, 7, sid, sid, solo, 0, SENTINEL_NEXT, True)
        else:
            nxt = sid + 1 if won else sid
            want += [1, 2, 6, 0 if won else 1, 0, 7, 0, 3, 1, 0]
            want_text += f'start{nxt if won else nxt + 1}|.pkk|'
            end = (3, nxt + 1, nxt, nxt, solo, 0, SENTINEL_NEXT, True)
        self.mr_expect('EndScenario\'s calls', log, want)
        self.mr_expect('EndScenario\'s names given', text, want_text)
        state, movie, scenario, mission, solo_after, over_after, next_state, made = end
        self.mr_expect('the end: state, SmackerMovieId, ScenarioId, results screen, +0x44',
                    [m[0], m[2], m[4], m[10], m[9]], [state, movie, scenario, 0, 0])
        self.mr_expect('the end: logistics made, globalLogPtr its', [m[14], m[15]], [int(made), 1])
        if made:
            self.mr_expect('the end: logistics\' mission', m[18], mission)
            on_main = int(bool(won and solo) or net is not None)
            self.mr_expect('the end: logistics on its main screen, +0x224', [m[17], m[19]], [on_main, on_main])
            self.mr_expect('LastLogisticsMissionState', st[7], 0)
        if segment or game_over:
            self.mr_expect('the end: +0x34 == +0x38', m[6] == m[7], True)
        self.mr_expect('the end: scenarioCallback, a scenario, gamePaused, nextGameState, Solo, gameOver',
                    [st[0], st[2], st[3], st[4], st[5], st[6]], [0, 0, 0, next_state, solo_after, over_after])
        self.mr_expect('the end: EventsToMissionResultsScreen, application +0xae0', [st[10], st[14]], [0, 0])
        if net is not None:
            self.mr_expect('the end: MPlayer\'s chat callback, MPlayer kept', [st[11], st[12]], [1, int(not net)])
        cb = self.mr_callbacks()
        self.mr_expect('the callbacks after the end (activate took both): playScenario\'s, the mouse\'s, '
                       'interfaceUpdateCallback', [cb.count(2), 3 in cb, st[1]], [0, False, 0])
        p.probe_mrun_net(0, 0)
        self.mr_cases += 1


def main():
    try:
        tp.run_one(0, False, MissionRun, lambda every: [('mis0101', 'mis0101', (), ())])
    except Fail as e:
        finish(False, f'FAIL: {e}')
    finish(True, f'OK: mis0101 loaded on both sides, then {len(CASES)} missions started and ended through the port')


if __name__ == '__main__':
    main()
