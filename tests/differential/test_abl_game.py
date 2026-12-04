"""The game's built-ins that reach its objects (abl\\Ablxstd's execHb functions, MC1-54's part: the object queries,
the units' lists and the mission's own built-ins) against the original x86, on hand-written scripts. docs/abl.md,
"The game's built-ins".

    .venv/bin/python tests/differential/test_abl_game.py

Each case is a script compiled in a session of its own (test_abl_run_cases.py's way), with a world of stand-ins on
both sides: objects (movers, buildings, turrets) whose virtual functions log each call and answer what the case
set, objectList with their lists, MoverRoster, the commanders with their groups, the teams with their rosters, the
pilots, the scenario, the interface, the terrain, the sound system and the timers. On the original's side they are
vtables of stubs and stubs over the exe's own functions; on the port's, tests/probe_ablgame.cpp's objects and
ablGameHooks. The built-ins MC1-54 ports run for real on both sides (the others stay test_abl_run.py's stand-ins).
After each run: the calls into the world in order with their arguments, the selected object, moverList, the
strikes, createdPartRoster, each object's awake and side, every ABL global and the heaps byte for byte (the
variables the scripts write their answers to). Each case names how its run ends (None for a clean run, or text the
stop must hold).
"""
import ctypes
import math
import os
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from original import finish  # noqa: E402
from test_abl import STOPS, Fail, s32  # noqa: E402
from test_abl_run import APPLICATION, GAME_ROUTINES, MPLAYER, AblRun  # noqa: E402

I32, I64, P = ctypes.c_int32, ctypes.c_int64, ctypes.c_void_p
SIGNATURES = {
    'probe_ag_real': ([], None), 'probe_ag_is_real': ([I32], I32),
    'probe_ag_world': ([ctypes.POINTER(I32), I32, ctypes.POINTER(I32), ctypes.POINTER(I32)], None),
    'probe_ag_pilots': ([ctypes.POINTER(I32)], None),
    'probe_ag_object': ([ctypes.POINTER(I32), ctypes.POINTER(I32)], P), 'probe_ag_sees': ([P, I32], None),
    'probe_ag_movers': ([I32, ctypes.POINTER(P), I32], None),
    'probe_ag_lists': ([ctypes.POINTER(P), I32, ctypes.POINTER(P), I32, ctypes.POINTER(P), I32], None),
    'probe_ag_current': ([P], None), 'probe_ag_state': ([ctypes.POINTER(I32)], None),
    'probe_ag_log': ([ctypes.POINTER(I64), I32], I32),
}
# MC1-54's built-ins (by the original's function): run for real on both sides.
REAL = (0x0062f8a0, 0x0062fc10, 0x0062fe10, 0x00630290, 0x00630c30, 0x00630e40, 0x006307b0, 0x00631800, 0x00631890,
        0x00631b20, 0x00631da0, 0x00631f20, 0x00631fb0, 0x006320d0, 0x00632250, 0x006323d0, 0x006324c0, 0x00632530,
        0x006325a0, 0x00632600, 0x00632960, 0x00632a60, 0x00632aa0, 0x00632b10, 0x00632b50, 0x00632ba0, 0x00632be0,
        0x00632c30, 0x00632c70, 0x00632cb0, 0x00632ce0, 0x00632d20, 0x00632e80, 0x00632ec0, 0x00633070, 0x00633140,
        0x00633710, 0x00635ce0, 0x006340e0, 0x00634700, 0x00634f90, 0x006350c0, 0x006360c0, 0x006365c0, 0x006366a0,
        0x00636780, 0x006368d0)

# The globals.
CUR_OBJECT, MOVER_LIST, MOVER_ROSTER = 0x007d86c8, 0x007d82b8, 0x007dfec0
OBJECT_LIST, CLAN_LIST, IS_LIST = 0x007e3718, 0x007e371c, 0x007e3720
COMMANDER_TABLE, NUM_COMMANDERS = 0x007dd090, 0x007dd08c
CLAN_TEAM, ALLIED_TEAM, IS_TEAM, HOME_TEAM = 0x007e4938, 0x007e493c, 0x007e4940, 0x007e4944
THE_INTERFACE, LAND, SOUND_SYSTEM, SCENARIO = 0x007ab1dc, 0x00809f64, 0x00809454, 0x00809404
CREATED_ROSTER, CREATOR_PART = 0x00808ca8, 0x00809438
# The functions the built-ins call, stood in for.
GROUP_STATUS, TEAM_STATUS, TEAM_TARGETING = 0x00667980, 0x00698180, 0x00697b60
SET_NUM_STRIKES = (0x00658590, 0x006585c0, 0x006585f0, 0x00658620)  # small, large, sensor, camera drones
CREATE_SCENARIO_OBJECT, SET_OBJ_TIMER, CHECK_OBJ_TIMER = 0x007379d0, 0x00737dc0, 0x00737e20
SET_OBJ_STATUS, CHECK_OBJ_STATUS, SET_OBJ_TYPE, CHECK_OBJ_TYPE, SET_OBJ_POS = 0x00737eb0, 0x00737ef0, 0x00737f30, \
    0x00737f70, 0x00737fb0
ACTIVATE_MECH, CALL_STRIKE, ELEVATION, MARK_SEEN = 0x006d05a0, 0x006d2990, 0x0073c340, 0x0073c600
MUSIC, STOP_MUSIC, SFX, VIDEO, BETTY = 0x0073af60, 0x0073afd0, 0x0073afe0, 0x0073b000, 0x0073a5d0
ADD_TIMER, REMOVE_TIMER = 0x00615530, 0x006155f0
# The log's codes for the world's calls (tests/probe_ablgame.cpp's); an object's are its vtable slots.
(L_GROUP_MOVERS, L_GROUP_STATUS, L_SET_STRIKES, L_TEAM_ROSTER, L_TEAM_SCAN, L_TEAM_STATUS,
 L_TEAM_TARGETING) = range(0x1000, 0x1007)
(L_CREATE, L_SET_OBJ_TIMER, L_CHECK_OBJ_TIMER, L_SET_OBJ_STATUS, L_CHECK_OBJ_STATUS, L_SET_OBJ_TYPE,
 L_CHECK_OBJ_TYPE, L_SET_OBJ_POS, L_ACTIVATE, L_CALL_STRIKE, L_MUSIC, L_STOP_MUSIC, L_SFX, L_VIDEO, L_BETTY,
 L_ADD_TIMER, L_REMOVE_TIMER, L_ELEVATION, L_MARK_SEEN) = range(0x1008, 0x101b)
M32 = 0xffffffff
DELETED = -9


def bits(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


def f32(v):
    return struct.unpack('<f', struct.pack('<f', v))[0]


def from_bits(b):
    return struct.unpack('<f', struct.pack('<I', b & M32))[0]


def s16(v):
    v &= 0xffff
    return v - 0x10000 if v & 0x8000 else v


# ---- The world.
OBJECT_INTS = ('cls', 'part', 'status', 'awake', 'exists', 'disabled', 'destroyed', 'withdrawing', 'commander', 'side',
               'control', 'group', 'team', 'pilot', 'mgroup', 'typenum')


def thing(cls, part, x=0.0, y=0.0, z=0.0, distance=0.0, sees=(), **kw):
    o = dict(cls=cls, part=part, status=0, awake=1, exists=1, disabled=0, destroyed=0, withdrawing=0, commander=0,
             side=0, control=0, group=0, team=-1, pilot=-1, mgroup=-1, typenum=part & 0xff,
             xyz=[bits(x), bits(y), bits(z)], distance=bits(distance), sees=set(sees))
    for k, v in kw.items():
        if k not in o:
            raise KeyError(k)
        o[k] = v
    return o


def default_world():
    """Movers 512 to 516 (the Inner Sphere's) and 528 to 530 (the Clans'), buildings and the like from 4096; the
    commanders' groups (commander * 32 + group), the teams' rosters (0 the Clans', 1 the allies', 2 the Inner
    Sphere's)."""
    objects = [
        thing(2, 512, 10.5, 20.25, 3.0, 40.0, (4096,), group=0, control=1, team=2, pilot=0, mgroup=0, side=1),
        thing(2, 513, -40.125, 5.5, 0.0, 150.0, group=0, awake=0, team=2, pilot=1, mgroup=0, side=1),
        thing(3, 514, 100.0, 100.0, 0.0, 2.0, group=1, control=1, disabled=1, status=1, team=2, pilot=2, mgroup=1),
        thing(4, 515, 0.1, 0.2, 0.0, 3.0, group=1, exists=0, team=2, withdrawing=1, typenum=3),
        thing(8, 516, 7.0, 7.0, 0.0, 1.0, team=2, mgroup=3),
        thing(2, 528, -30.75, 15.3, 2.0, 12.0, (512,), team=0, pilot=3, side=-1, commander=1, withdrawing=1,
              mgroup=32),
        thing(2, 529, 1.0, 2.0, 0.0, float('nan'), team=0, pilot=4, side=-1, commander=1, destroyed=1, status=2,
              group=3),
        thing(3, 530, 1e6, 1e6, 0.0, 9.0, group=2, awake=0, team=0, withdrawing=1),
        thing(7, 4096, 33.3, -12.7, 0.0, 0.5, (528,), side=1, commander=2),
        thing(0x10, 4097, -5.0, -5.0, 1.0, 60.0, side=-1),
        thing(0x1b, 4098, 2.0, 3.0, 0.0, 4.0),
        thing(9, 4099, 0.0, 0.0, 0.0, 0.0, side=5, typenum=-1),
        thing(9, 4100, 0.0, 1.0, 2.0, 0.0),
    ]
    objects[-1]['xyz'][0] = 0x7f800001  # a signaling NaN, which the x87 makes quiet
    return dict(
        objects=objects, misc=[4096, 4097, 4098, 4099, 4100], inner=[512, 513, 514, 515], clan=[528, 529, 530],
        groups={0: [512, 513], 1: [514, 515], 3: [516], 32: [528, 529], 34: [530], 35: [529], 65: [513]},
        rosters={0: [528, 529, 530], 1: [516], 2: [512, 513, 514, 515]},
        numbers=[1, 2, 0], enemies=[3, 5, 7], allies=0, home=2, commanders=2, fire_word=bits(1500.0), network=0,
        sound=1, strikes=[1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12], created=[(4352, 0), (4353, 1), (4354, 0), (4352, 0)],
        creator=3, pilots=[0, 2, 0, 1, 2] + [0] * 11, elevation=bits(17.75), current=0)


def world(**changes):
    w = default_world()
    for k, v in changes.items():
        if k not in w:
            raise KeyError(k)
        w[k] = v
    return w


def with_object(part, **kw):
    """The default world with one object's fields changed."""
    w = default_world()
    for o in w['objects']:
        if o['part'] == part:
            o.update(kw)
    return w


# ---- The scripts.
HEAD = 'module Game : integer;\n'
VARS = ('var\n    integer x;\n    integer[24] res;\n    real[24] rr;\n    boolean[24] bb;\n'
        '    real[3] p;\n    real[3] q;\n    real[3] u;\n    real[3] v;\n    real[4] f;\n'
        '    integer[8] a;\n    integer[8] g;\n    integer[8] h;\n    integer[8] m;\n    integer[4] c;\n'
        '    integer after1;\n')


def module(body):
    return HEAD + VARS + 'code\n' + body + 'endmodule.\n'


def assign(target, exprs):
    return ''.join(f'    {target}[{k}] = {e};\n' for k, e in enumerate(exprs))


def calls(statements):
    return ''.join(f'    {s};\n' for s in statements)


POSITION = '    p[0] = 12.3;\n    p[1] = -7.7;\n    p[2] = 99.0;\n'

CASES = [
    # (name, script, world, how the run ends)
    ('getid_select', module(assign('res', ['getid', 'selectobject(512)', 'getid', 'selectobject(9999)', 'getid',
                                           'selectobject(4096)', 'getid', 'selectobject(529)', 'selectobject(-1)',
                                           'getid'])), world(), None),
    ('getid_current', module(assign('res', ['getid'])), world(current=4097), None),
    ('enemy_count', module(assign('res', [f'getenemycount({i})' for i in (500, 501, 502, 503, 1, 512, 528, 4096,
                                                                          4097, 4098, 4099, 9999, -1, 530, 0)])),
     world(current=4097), None),
    ('enemy_count_allies', module(assign('res', ['getenemycount(502)', 'getenemycount(-1)'])), world(allies=1), None),
    ('potential_contact', module(assign('res', [f'setpotentialcontact({i}, {k})' for k, i in enumerate(
        (1, 165, 500, 501, 502, 512, 9999, -1, 329, 33, 4, 330, 0, 511))])), world(current=4096), None),
    ('potential_contact_allies', module(assign('res', ['setpotentialcontact(502, 1)'])), world(allies=1), None),
    ('object_position', module(assign('res', ['getobjectposition(512, p)', 'getobjectposition(1, q)',
                                              'getobjectposition(9999, u)', 'getobjectposition(-1, v)']) +
                               '    x = getobjectposition(4100, p);\n'), world(current=528), None),
    ('object_position_none', module(assign('res', ['getobjectposition(-1, p)'])), world(), None),
    ('unit_mates', module(assign('res', ['getunitmates(1, a)', 'getunitmates(500, g)', 'getunitmates(512, h)',
                                         'getunitmates(165, m)', 'getunitmates(4096, a)', 'getunitmates(515, a)',
                                         'getunitmates(516, h)', 'getunitmates(9999, a)', 'getunitmates(33, a)',
                                         'getunitmates(-1, m)', 'getunitmates(502, a)',
                                         'getunitmates(529, g)'])), world(current=528), None),
    ('change_sides', module(calls(['objectchangesides(4096, -1)', 'objectchangesides(4099, 3)',
                                   'objectchangesides(9999, 1)', 'objectchangesides(-1, 2)',
                                   'objectchangesides(4097, 7)']) +
                            assign('res', ['objectside(4096)', 'objectside(4097)']) +
                            calls(['objectchangesides(5, 1)', 'x = 3'])), world(current=4096),
     ' Cannot ABL:ObjectChangeSides for Mover Units '),
    ('distances', module(POSITION + assign('rr', [f'distancetoobject({i}, {t})' for i, t in (
        (1, 4096), (500, 4096), (165, 512), (3, 4096), (166, 4096), (512, 4096), (4096, 512), (9999, 4096),
        (1, 9999), (-1, 4096), (4097, -1), (530, 512), (501, 4097), (2, 528), (0, 4096))] +
        [f'distancetoposition({i}, p)' for i in (1, 500, 512, 3, 9999, -1, 165, 530, 33)])), world(current=4097),
     None),
    ('suicide', module(calls(['objectsuicide(4096)', 'objectsuicide(1)', 'objectsuicide(9999)', 'objectsuicide(4)',
                              'objectsuicide(-1)', 'objectsuicide(4099)', 'objectsuicide(33)']) +
                       assign('res', ['objectexists(4097)'])), world(), None),
    ('suicide_team', module(calls(['objectsuicide(501)', 'objectsuicide(530)'])), world(), None),
    ('create', module(assign('res', ['objectcreate(4352)', 'objectcreate(4352)', 'objectcreate(4353)',
                                     'objectcreate(4354)', 'objectcreate(9999)', 'objectcreate(0)'])), world(), None),
    ('create_allies', module(assign('res', ['objectcreate(4354)'])), world(allies=1), None),
    ('create_beyond', module(assign('res', ['objectcreate(4354)', 'objectcreate(4352)'])), world(creator=1), None),
    ('exists_status', module(assign('res', [f'objectexists({i})' for i in (1, 3, 500, 33, 512, 9999, -1, 502, 0)] +
                                    [f'objectstatus({i})' for i in (1, 2, 165, 4, 330, 33, 514, 529, 9999, -1, 500,
                                                                    501, 168)])), world(current=4096), None),
    ('status_count', module(calls([f'objectstatuscount({i}, c)' for i in (1, 332, 166, 500, 501, 502, 512, 514, 529,
                                                                          9999, -1, 33, 4098)])),
     with_object(4098, status=3), None),
    ('status_count_allies', module(calls(['objectstatuscount(502, c)', 'objectstatuscount(-1, c)'])),
     world(allies=1), None),
    ('visible', module(assign('res', [f'objectvisible({i}, {t})' for i, t in (
        (1, 4096), (165, 512), (500, 4096), (501, 4096), (502, 4096), (4096, 528), (512, 4097), (9999, 4096),
        (1, 9999), (2, 4096), (33, 4096), (-1, 4096), (512, 4096), (501, 512))])), world(current=4096), None),
    ('side_class_type', module(assign('res', [f'objectside({i})' for i in (4096, 4097, 4099, 9999, 512, -1)] +
                                      [f'objectcommander({i})' for i in (512, 528, 1, -1, 9999)] +
                                      [f'objectclass({i})' for i in (4096, 512, 9999, -1)] +
                                      [f'objecttypeid({i})' for i in (4096, 512, 4099, 9999)])),
     world(current=4096), None),
    ('in_area', module('    p[0] = 10.0;\n    p[1] = 20.0;\n    p[2] = 0.0;\n' + assign('bb', [
        f'inarea({i}, p, {r}, {n})' for i, r, n in (
            (1, 50.0, -1), (1, 30.0, -1), (2, 50.0, -1), (165, 5.0, -1), (166, 50.0, -1), (500, 100.0, 2),
            (500, 100.0, 1), (500, 100.0, 0), (165, 1.0, 1), (168, 1.0, -1), (512, 50.0, 0), (512, 50.0, 1),
            (512, 10.0, 3), (514, 50.0, 1), (529, 50.0, 1), (9999, 50.0, 1), (9999, 50.0, 0), (-1, 50.0, 1),
            (500, 100.0, 5), (33, 1.0, -1))])), world(current=4096), None),
    ('timers', module(assign('res', ['settimer(7, 2.5)', 'settimer(6, 1.0)', 'settimer(14, 0.0015)',
                                     'settimer(65543, 1.0)', 'settimer(15, 1.0)', 'settimer(-65529, 3.25)',
                                     'settimer(8, 10000000000.0)', 'settimer(9, -0.0004)']) +
                      calls(['endtimer(7)', 'endtimer(15)', 'endtimer(65550)', 'endtimer(-1)', 'endtimer(6)'])),
     world(), None),
    ('objectives', module('    rr[23] = 1000000.0;\n'
                          '    rr[23] = rr[23] * rr[23] * rr[23] * rr[23] * rr[23] * rr[23] * 100.0;\n' +
                          assign('res', ['setobjectivetimer(3, 1.5)', 'setobjectivestatus(4, 2)',
                                         'checkobjectivestatus(1)', 'setobjectivetype(5, 1)', 'checkobjectivetype(6)',
                                         'setobjectivetimer(1, rr[23])', 'setobjectivestatus(-2, -7)']) +
                          assign('rr', ['checkobjectivetimer(2)', 'checkobjectivetimer(-4)']) +
                          calls(['setobjectivepos(1, 2.5, 3, -4.0)', 'setobjectivepos(2, 1, 2.0, 3)'])),
     world(), None),
    ('sound', module(assign('res', ['playdigitalmusic(3)', 'playsoundeffect(5)', 'playvideo(2)', 'playbetty(9)',
                                    'playbetty(-3)'])), world(), None),
    ('sound_off', module(assign('res', ['playdigitalmusic(3)', 'playsoundeffect(5)', 'playvideo(2)', 'playbetty(9)'])
                        ), world(sound=0), None),
    ('object_active', module(assign('res', ['setobjectactive(1, true)', 'setobjectactive(1, false)',
                                            'setobjectactive(500, true)', 'setobjectactive(512, false)',
                                            'setobjectactive(512, false)', 'setobjectactive(9999, true)',
                                            'setobjectactive(-1, false)', 'setobjectactive(165, false)',
                                            'setobjectactive(33, true)'] +
                                     [f'getobjectactive({i})' for i in (1, 500, 502, 512, 9999, -1, 33, 501)])),
     world(current=4096), None),
    ('withdrawing', module(assign('res', [f'objectinwithdrawal({i})' for i in (1, 2, 501, 168, 4096, 530, 4099, 9999,
                                                                               -1, 502, 515)])), world(), None),
    ('relative_position', module(calls(['getrelativepositiontoobject(512, 45.0, 100.0, 3, p)',
                                        'getrelativepositiontoobject(9999, 1.0, 2.0, 0, q)',
                                        'getrelativepositiontoobject(-1, 10.0, 0.5, 258, u)',
                                        'getrelativepositiontoobject(4096, 7.0, 3.0, 1, v)'])), world(current=528),
     None),
    ('fire_ranges', module(calls(['getfireranges(f)'])), world(), None),
    ('revealed', module(POSITION + calls(['setrevealed(1, 300, p)', 'setrevealed(2, 5.5, p)',
                                          'setrevealed(-255, 1.0, p)'])), world(), None),
    ('revealed_allies', module(POSITION + calls(['setrevealed(1, 300.0, p)'])), world(allies=1), None),
    ('strikes', module(assign('res', ['getstrikes(0, 1)', 'getstrikes(1, 3)', 'getstrikes(2, 0)', 'getstrikes(-1, 0)',
                                      'getstrikes(0, 4)', 'getstrikes(0, -1)']) +
                       calls(['setstrikes(0, 2, 9)', 'addstrikes(1, 0, 5)', 'x = getstrikes(1, 0)',
                              'setstrikes(2, 1, 4)', 'addstrikes(0, 4, 1)', 'after1 = getstrikes(0, 2)',
                              'addstrikes(1, 3, -20)', 'setstrikes(-1, 0, 3)', 'addstrikes(0, -1, 3)'])),
     world(), None),
    ('call_strike', module(calls(['callstrike(1, 4096, 0.0, 0.0, 0.0, true)',
                                  'callstrike(2, 9999, 10.5, 20.25, 0.0, true)',
                                  'callstrike(2, 0, 1.0, 2.0, 3.0, false)',
                                  'callstrikeex(1, 4096, 0.0, 0.0, 0.0, false, 2.5)',
                                  'callstrikeex(3, 0, 5.0, 6.0, 7.0, true, -1.0)',
                                  'callstrikeex(4, 512, 1.0, 1.0, 1.0, true, 0.0)'])), world(), None),
    ('call_strike_network', module(calls(['x = 2', 'callstrike(1, 4096, 0.0, 0.0, 0.0, true)'])), world(network=1),
     ' ABL: Calling ArtilleryStrike in Multiplayer game '),
    ('call_strike_ex_network', module(calls(['callstrikeex(1, 4096, 0.0, 0.0, 0.0, true, 1.0)'])),
     world(network=1), ' ABL: Calling ArtilleryStrike in Multiplayer game '),
    ('team_targeting', module(assign('bb', ['isteamtargeting(500, 3, 4)', 'isteamtargeting(501, 2, 5)',
                                            'isteamtargeting(502, 1, 1)', 'isteamtargeting(5, 1, 0)'])), world(), None),
    ('team_targeting_allies', module(assign('bb', ['isteamtargeting(502, 1, 2)'])), world(allies=1), None),
    ('home_team', module(assign('res', ['gethometeam', 'gethometeam'])), world(), None),
    ('home_team_clans', module(assign('res', ['gethometeam'])), world(home=0), None),
]


class Game(AblRun):
    def __init__(self):
        super().__init__(real=REAL)
        for name, (args, res) in SIGNATURES.items():
            fn = getattr(self.probe, name)
            fn.argtypes, fn.restype = args, res
        o, p = self.o, self.probe
        # The port's real built-ins are the original's: the same keys.
        real_keys = {k for a in REAL for k in GAME_ROUTINES[a][1]}
        port_keys = {k for k in range(0xc9) if p.probe_ag_is_real(k)}
        if real_keys != port_keys:
            raise Fail(f'the built-ins run for real: the test\'s {sorted(map(hex, real_keys))}, '
                       f'the port\'s {sorted(map(hex, port_keys))}')
        p.probe_ag_real()
        self.log = []
        self.float_slot = o.alloc(4)
        self.answers, self.part_of, self.deleted = {}, {0: 0}, set()

        def entry(*values):
            self.log.append(tuple(v & M32 for v in values) + (0,) * (10 - len(values)))
        self.entry = entry

        # The objects' vtable.
        vt = self.obj_vtable = o.alloc(0x200)
        for slot in range(0, 0x200, 4):
            o.u32(vt + slot, 0x0e0f0000 + slot)  # a slot the test doesn't stand in for faults

        def a(o):
            return self.answers[o.ecx]

        def simple(slot, fn, pops=0):
            def stub(o):
                entry(slot, a(o)['part'])
                return fn(a(o))
            o.stub_import(vt + slot, stub, pops)

        def dtor(o):
            entry(0x0c, a(o)['part'])
            self.deleted.add(o.ecx)
            return o.ecx
        o.stub_import(vt + 0x0c, dtor, 4)
        simple(0x10, lambda x: x['type_addr'])
        simple(0x2c, lambda x: x['control'])
        simple(0x30, lambda x: x['group'])

        def set_awake(o):
            entry(0x38, a(o)['part'], o.arg(0))
            a(o)['awake'] = s32(o.arg(0))
        o.stub_import(vt + 0x38, set_awake, 4)
        simple(0x68, lambda x: self.team_addrs[x['team']] if x['team'] >= 0 else 0)

        def position(o):
            entry(0x6c, a(o)['part'])
            o.write(o.arg(0), struct.pack('<3I', *a(o)['xyz']))
            return o.arg(0)
        o.stub_import(vt + 0x6c, position, 4)

        def relative(o):
            x = a(o)
            angle, distance, flags = o.arg(1), o.arg(2), o.arg(3)
            entry(0x70, x['part'], angle, distance, flags)
            px, py = from_bits(x['xyz'][0]), from_bits(x['xyz'][1])
            o.write(o.arg(0), struct.pack('<3f', f32(px + from_bits(distance)), f32(py + from_bits(angle)),
                                          float(flags & 0xff)))
            return o.arg(0)
        o.stub_import(vt + 0x70, relative, 16)
        o.stub_import(vt + 0x80, lambda o: entry(0x80, a(o)['part'], o.arg(0)), 4)
        simple(0xb8, lambda x: x['disabled'])
        simple(0xbc, lambda x: x['destroyed'])

        def set_alignment(o):
            entry(0xc8, a(o)['part'], o.arg(0))
            a(o)['side'] = s32(o.arg(0))
        o.stub_import(vt + 0xc8, set_alignment, 4)
        simple(0xd0, lambda x: x['commander'])

        def distance(o, arg):
            entry(0xd8, a(o)['part'], *struct.unpack('<3I', o.read(arg(0), 12)))
            return a(o)['distance']
        o.u32(vt + 0xd8, self.float_code(distance, 4))

        def sight(o):
            target = self.part_of.get(o.arg(0), -1)
            entry(0xdc, a(o)['part'], target)
            return 1 if target in a(o)['sees'] else 0
        o.stub_import(vt + 0xdc, sight, 4)
        simple(0x104, lambda x: x['withdrawing'])
        simple(0x110, lambda x: self.pilot_addrs[x['pilot']] if x['pilot'] >= 0 else 0)
        simple(0x128, lambda x: x['awake'])
        simple(0x12c, lambda x: x['exists'])
        simple(0x130, lambda x: 1 if x['exists'] and x['awake'] else 0)
        simple(0x174, lambda x: x['side'])

        # The commanders (getGroup, their vtable +0x18), their groups (getMovers, +0x30), the teams (getRoster
        # +0xc, scanBattlefield +0x2c), the pilots.
        cvt, gvt, tvt = o.alloc(0x40), o.alloc(0x40), o.alloc(0x40)
        self.commanders = [o.alloc(0x100) for _ in range(3)]
        self.group_addrs = {}
        for c in range(3):
            o.write(self.commanders[c], bytes(0x100))
            o.u32(self.commanders[c], cvt)
            o.u32(COMMANDER_TABLE + 4 * c, self.commanders[c])
            for g in range(32):
                addr = o.alloc(8)
                o.u32(addr, gvt)
                o.u32(addr + 4, c * 32 + g)
                self.group_addrs[c * 32 + g] = addr
        self.group_of = {v: k for k, v in self.group_addrs.items()}

        def get_group(o):
            c = self.commanders.index(o.ecx)
            return self.group_addrs[c * 32 + o.arg(0)]
        o.stub_import(cvt + 0x18, get_group, 4)

        def get_movers(o):
            key = self.group_of[o.ecx]
            entry(L_GROUP_MOVERS, key // 32, key % 32)
            return self.put_movers(self.world['groups'].get(key, []), o.arg(0))
        o.stub_import(gvt + 0x30, get_movers, 4)
        self.team_addrs = [o.alloc(0x420) for _ in range(3)]
        for t in self.team_addrs:
            o.write(t, bytes(0x420))
            o.u32(t, tvt)

        def roster(o):
            t = self.team_addrs.index(o.ecx)
            entry(L_TEAM_ROSTER, t)
            return self.put_movers(self.world['rosters'].get(t, []), o.arg(0))
        o.stub_import(tvt + 0xc, roster, 4)
        o.stub_import(tvt + 0x2c, lambda o: entry(L_TEAM_SCAN, self.team_addrs.index(o.ecx)), 0)
        self.pilot_addrs = [o.alloc(0x40) for _ in range(16)]
        o.stub_function(GROUP_STATUS, lambda o: entry(L_GROUP_STATUS, self.group_of[o.ecx] // 32,
                                                      self.group_of[o.ecx] % 32, o.arg(0)), 4)
        o.stub_function(TEAM_STATUS, lambda o: entry(L_TEAM_STATUS, self.team_addrs.index(o.ecx), o.arg(0)), 4)

        def targeting(o):
            entry(L_TEAM_TARGETING, self.team_addrs.index(o.ecx), o.arg(0), o.arg(1))
            return (o.arg(0) + o.arg(1)) & 1
        o.stub_function(TEAM_TARGETING, targeting, 8)
        for kind, address in enumerate(SET_NUM_STRIKES):
            def set_strikes(o, kind=kind):
                c = self.commanders.index(o.ecx)
                entry(L_SET_STRIKES, c, kind, o.arg(0))
                o.u32(o.ecx + 0x8c + 4 * kind, o.arg(0))
            o.stub_function(address, set_strikes, 4)

        # The scenario's, the interface's, the terrain's, the sound system's and the timers' calls.
        def created(o):
            entry(L_CREATE, o.arg(0))
            for i in range(100):
                if o.r32(CREATED_ROSTER + 8 * i) == o.arg(0):
                    o.u32(CREATED_ROSTER + 8 * i + 4, 1)
                    break
        o.stub_function(CREATE_SCENARIO_OBJECT, created, 4)

        def answer(code, fn, pops):
            def stub(o):
                values = [o.arg(k) for k in range(pops // 4)]
                entry(code, *values)
                return fn(*values) if fn else 0
            return stub
        o.stub_function(SET_OBJ_TIMER, answer(L_SET_OBJ_TIMER, lambda ob, ms: ob * 3 + 1, 8), 8)
        o.stub_function(SET_OBJ_STATUS, answer(L_SET_OBJ_STATUS, lambda ob, st: ob + st, 8), 8)
        o.stub_function(CHECK_OBJ_STATUS, answer(L_CHECK_OBJ_STATUS, lambda ob: ob + 7, 4), 4)
        o.stub_function(SET_OBJ_TYPE, answer(L_SET_OBJ_TYPE, lambda ob, t: ob - t, 8), 8)
        o.stub_function(CHECK_OBJ_TYPE, answer(L_CHECK_OBJ_TYPE, lambda ob: ob * 2, 4), 4)
        o.stub_function(SET_OBJ_POS, answer(L_SET_OBJ_POS, None, 16), 16)
        o.stub_function(ACTIVATE_MECH, answer(L_ACTIVATE, None, 4), 4)
        o.stub_function(MUSIC, answer(L_MUSIC, None, 4), 4)
        o.stub_function(STOP_MUSIC, answer(L_STOP_MUSIC, None, 0), 0)
        o.stub_function(SFX, answer(L_SFX, None, 4), 4)
        o.stub_function(VIDEO, answer(L_VIDEO, None, 4), 4)
        o.stub_function(BETTY, answer(L_BETTY, lambda s: s + 100, 4), 4)

        def check_timer(o, arg):
            ob = s32(arg(0))
            entry(L_CHECK_OBJ_TIMER, ob)
            return bits(f32(f32(float(ob) * 1.5) + 0.25))
        self.jump(CHECK_OBJ_TIMER, self.float_code(check_timer, 4))

        def call_strike(o):
            kind, pos, target, a4, a5, a6 = (o.arg(k) for k in range(6))
            xyz = struct.unpack('<3I', o.read(pos, 12)) if pos else (0, 0, 0)
            entry(L_CALL_STRIKE, kind, 1 if pos else 0, *xyz, self.part_of.get(target, -1), a4, a5, a6)
        o.stub_function(CALL_STRIKE, call_strike, 24)

        def elevation(o, arg):
            entry(L_ELEVATION, *struct.unpack('<3I', o.read(arg(0), 12)))
            return self.world['elevation']
        self.jump(ELEVATION, self.float_code(elevation, 4))

        def mark_seen(o):
            pos, facing, arc, radius, who = (o.arg(k) for k in range(5))
            entry(L_MARK_SEEN, *struct.unpack('<3I', o.read(pos, 12)), *struct.unpack('<3I', o.read(facing, 12)),
                  arc, radius, who & 0xff)
        o.stub_function(MARK_SEEN, mark_seen, 20)

        def add_timer(o):
            app, ident, ms, flags, a4, a5 = (o.arg(k) for k in range(6))
            if (app, flags, a4, a5) != (o.r32(APPLICATION), 0x1406, 0, 0):
                raise Fail(f'AddTimer({app:#x}, {ident}, {ms}, {flags:#x}, {a4}, {a5}): not as the test knows it')
            entry(L_ADD_TIMER, s16(ident), ms)
            return 0
        o.stub_function(ADD_TIMER, add_timer, 24)

        def remove_timer(o):
            if o.arg(0) != o.r32(APPLICATION):
                raise Fail(f'RemoveTimer({o.arg(0):#x}, ...): not the application')
            entry(L_REMOVE_TIMER, s16(o.arg(1)))
        o.stub_function(REMOVE_TIMER, remove_timer, 8)
        o.u32(THE_INTERFACE, o.alloc(0x10))
        o.u32(LAND, o.alloc(0x10))
        self.sound_system = o.alloc(0x10)

    # Stand-ins.
    def float_code(self, fn, pops):
        """Code answering a float, fn(o, arg)'s bits (arg(n) its stack argument n): it calls a Python stub that
        leaves them in a slot, then loads them (fld) and returns."""
        o = self.o
        cell = o.alloc(4)

        def run(o):
            o.u32(self.float_slot, fn(o, lambda n: o.arg(n + 1)))
        o.stub_import(cell, run, 0)
        code = b'\xb8' + struct.pack('<I', o.r32(cell)) + b'\xff\xd0' + b'\xd9\x05' + struct.pack('<I', self.float_slot)
        code += (b'\xc2' + struct.pack('<H', pops)) if pops else b'\xc3'
        return o.code(code)

    def jump(self, address, to):
        self.o.write(address, b'\xe9' + struct.pack('<i', to - (address + 5)))

    def put_movers(self, parts, at):
        for k, part in enumerate(parts):
            self.o.u32(at + 4 * k, self.addr_of[part])
        return len(parts)

    def set_world(self, w):
        """The world on both sides."""
        o, p = self.o, self.probe
        self.world, self.log = w, []
        o.write(MOVER_LIST, bytes(4 * 256))
        o.write(MOVER_ROSTER, bytes(4 * 0xe00))
        o.u32(NUM_COMMANDERS, w['commanders'])
        o.u32(self.scenario + 0x280, w['fire_word'])
        o.u32(MPLAYER, self.mplayer if w['network'] else 0)
        o.u32(SOUND_SYSTEM, self.sound_system if w['sound'] else 0)
        for t in range(3):
            o.u32(self.team_addrs[t] + 4, w['numbers'][t])
            o.u32(self.team_addrs[t] + 0x410, w['enemies'][t])
        o.u32(CLAN_TEAM, self.team_addrs[0])
        o.u32(ALLIED_TEAM, self.team_addrs[1] if w['allies'] else 0)
        o.u32(IS_TEAM, self.team_addrs[2])
        o.u32(HOME_TEAM, self.team_addrs[w['home']])
        for c in range(3):
            o.write(self.commanders[c] + 0x8c, struct.pack('<4i', *w['strikes'][4 * c:4 * c + 4]))
        roster = (w['created'] + [(0, 0)] * 100)[:100]
        o.write(CREATED_ROSTER, b''.join(struct.pack('<ii', *r) for r in roster))
        o.u32(CREATOR_PART, w['creator'])
        for k, status in enumerate(w['pilots']):
            o.u32(self.pilot_addrs[k] + 0x34, status)
        ints = [w['commanders'], w['fire_word'], w['network'], w['sound'], w['allies'], w['home'], w['creator']]
        ints += w['numbers'] + w['enemies']
        p.probe_ag_world((I32 * 13)(*[s32(v) for v in ints]), s32(w['elevation']), (I32 * 12)(*w['strikes']),
                         (I32 * 200)(*[v for r in roster for v in r]))
        p.probe_ag_pilots((I32 * 16)(*w['pilots']))
        # The objects.
        self.addr_of, self.port_of, self.objects = {}, {}, []
        self.answers.clear()
        self.deleted.clear()
        self.part_of = {0: 0}
        for spec in w['objects']:
            x = dict(spec)
            addr = o.alloc(0x200)
            o.write(addr, bytes(0x200))
            o.u32(addr, self.obj_vtable)
            o.u32(addr + 4, x['cls'])
            o.u32(addr + 0xc, x['part'])
            o.u32(addr + 0x30, x['status'])
            o.u32(addr + 0x34, x['side'])
            if x['mgroup'] >= 0:
                o.u32(addr + 0x188, self.group_addrs[x['mgroup']])
            x['type_addr'] = 0
            if x['typenum'] >= 0:
                x['type_addr'] = o.alloc(0x48)
                o.write(x['type_addr'], bytes(0x48))
                o.u32(x['type_addr'] + 4, x['typenum'])
            if 0x200 <= x['part'] < 0x1000:
                o.u32(MOVER_ROSTER + 4 * (x['part'] - 0x200), addr)
            self.answers[addr] = x
            self.part_of[addr] = x['part']
            self.addr_of[x['part']] = addr
            self.objects.append(addr)
            port = p.probe_ag_object((I32 * 16)(*[s32(x[k]) for k in OBJECT_INTS]),
                                     (I32 * 4)(*[s32(v) for v in x['xyz'] + [x['distance']]]))
            for part in x['sees']:
                p.probe_ag_sees(port, part)
            self.port_of[x['part']] = port
        for key, parts in w['groups'].items():
            p.probe_ag_movers(key, (P * max(1, len(parts)))(*[self.port_of[k] for k in parts]), len(parts))
        for t, parts in w['rosters'].items():
            p.probe_ag_movers(-1 - t, (P * max(1, len(parts)))(*[self.port_of[k] for k in parts]), len(parts))
        # objectList: the other objects' list, the Inner Sphere's mechs, the Clans'.
        nodes = []
        for name, parts in (('Misc', w['misc']), ('ISMechs', w['inner']), ('ClMechs', w['clan'])):
            node = o.alloc(0x18)
            o.write(node, name.encode().ljust(8, b'\0') + bytes(0x10))
            addrs = [self.addr_of[k] for k in parts]
            for k, addr in enumerate(addrs):
                o.u32(addr + 0x10, addrs[k + 1] if k + 1 < len(addrs) else 0)
            o.u32(node + 0xc, addrs[0] if addrs else 0)
            o.u32(node + 0x10, addrs[-1] if addrs else 0)
            nodes.append(node)
        o.u32(nodes[0] + 8, nodes[1])
        o.u32(nodes[1] + 8, nodes[2])
        queue = o.alloc(8)
        o.u32(queue, nodes[0])
        o.u32(queue + 4, nodes[2])
        o.u32(OBJECT_LIST, queue)
        o.u32(IS_LIST, nodes[1])
        o.u32(CLAN_LIST, nodes[2])

        def ports(parts):
            return (P * max(1, len(parts)))(*[self.port_of[k] for k in parts]), len(parts)
        p.probe_ag_lists(*ports(w['misc']), *ports(w['inner']), *ports(w['clan']))
        current = self.addr_of[w['current']] if w['current'] else 0
        o.u32(CUR_OBJECT, current)
        p.probe_ag_current(self.port_of[w['current']] if w['current'] else None)

    # Comparing.
    def compare_world(self, what):
        o, p = self.o, self.probe
        room = 1 << 16
        out = (I64 * (10 * room))()
        n = p.probe_ag_log(out, room)
        if n > room:
            raise Fail(f'{what}: the port logged {n} calls, past the test\'s room')
        port = [tuple(v & M32 for v in out[10 * i:10 * i + 10]) for i in range(n)]
        orig, self.log = self.log, []
        if orig != port:
            k = next((i for i in range(min(len(orig), len(port))) if orig[i] != port[i]), min(len(orig), len(port)))
            show = lambda rows: [tuple(hex(v) for v in r if v) for r in rows[k:k + 3]]  # noqa: E731
            raise Fail(f'{what}: the calls into the world differ at {k} ({len(orig)} original, {len(port)} port): '
                       f'original {show(orig)}, port {show(port)}')
        state = [self.part_of.get(o.r32(CUR_OBJECT), -1)]
        state += [self.part_of.get(o.r32(MOVER_LIST + 4 * k), -1) for k in range(256)]
        for c in range(3):
            state += [s32(v) for v in struct.unpack('<4I', o.read(self.commanders[c] + 0x8c, 16))]
        state += [s32(v) for v in struct.unpack('<200I', o.read(CREATED_ROSTER, 800))]
        for addr in self.objects:
            x = self.answers[addr]
            state += [DELETED, DELETED] if addr in self.deleted else [x['awake'], x['side']]
        got = (I32 * len(state))()
        p.probe_ag_state(got)
        names = ['the selected object'] + [f'moverList[{k}]' for k in range(256)] + \
            [f'commander {c}\'s strikes {k}' for c in range(3) for k in range(4)] + \
            [f'createdPartRoster[{k // 2}].{("part", "created")[k % 2]}' for k in range(200)] + \
            [f'object {self.answers[a]["part"]}\'s {f}' for a in self.objects for f in ('awake', 'side')]
        for k, (a, b) in enumerate(zip(state, got)):
            if a != b:
                raise Fail(f'{what}: {names[k]}: original {a}, port {b}')
        return len(orig)


def main():
    t = Game()
    calls = 0
    try:
        for number, (name, text, w, want) in enumerate(CASES):
            if os.environ.get('ABL_VERBOSE'):
                print(name, flush=True)
            (t.folder / f'{name}.abl').write_text(text)
            t.init()
            t.session(number + 1)
            result, kind = t.preprocess(f'{name}.abl')
            if not kind:
                kind = t.start_module(name, result, 'Scenario', 1)
            if kind:
                raise Fail(f'{name}: didn\'t compile: {STOPS[kind]} ({t.last_stop.strip()!r})')
            module = t.last_module()
            t.set_world(w)
            kind, _ = t.execute(f'{name}: the run', module)
            calls += t.compare_world(f'{name}: the run')
            got = t.last_stop if kind else None
            if (want is None) != (got is None) or (want is not None and want not in got):
                raise Fail(f'{name}: ended {STOPS[kind]} ({(got or "").strip()!r}), not {want!r}')
            if kind:
                t.after_stop()
            else:
                t.close()
    except Fail as e:
        finish(False, f'FAIL: {e}')
    os.chdir(t.folder.parent)
    shutil.rmtree(t.folder, ignore_errors=True)
    # (stopmusic is the one left: no script can call it, the compiler rejects it every way, docs/discoveries.md)
    finish(True, f'ok: {len(CASES)} scripts reaching {len(REAL) - 1} of MC1-54\'s {len(REAL)} built-ins, {calls} calls '
                 f'into the world, each ending as the original does, everything compared ({t.calls} calls)')


if __name__ == '__main__':
    main()
