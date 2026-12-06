"""The game's built-ins that reach its objects (abl\\Ablxstd's execHb functions: MC1-54's object queries, units'
lists and the mission's own built-ins, MC1-66's units' properties, MC1-67's pilots' orders, targets and radio)
against the original x86, on hand-written scripts. docs/abl.md, "The game's built-ins".

    .venv/bin/python tests/differential/test_abl_game.py

Each case is a script compiled in a session of its own (test_abl_run_cases.py's way), with a world of stand-ins on
both sides: objects (movers, buildings, turrets) whose virtual functions log each call and answer what the case
set, objectList with their lists, MoverRoster, the commanders with their groups, the teams with their rosters, the
pilots, the scenario, the interface, the terrain, the sound system and the timers. On the original's side they are
vtables of stubs and stubs over the exe's own functions; on the port's, tests/probe_ablgame.cpp's objects and
ablGameHooks. The built-ins ported so far run for real on both sides (the others stay test_abl_run.py's
stand-ins). After each run: the calls into the world in order with their arguments, the selected object,
moverList, the strikes, createdPartRoster, each object's awake and side, the fields MC1-66's built-ins write (the
gates' locks, the capture flags, the prisoners, the names, the armor and body, the trains' speeds, the
appearances, the salvage), the pilots' blocks whole and their radios, CurWarrior and CurContact, every ABL global
and the heaps byte for byte (the variables the scripts write their answers to). Every one of the original's
built-ins under test must have run by the end (a code hook on each), all but stopmusic, which no script can call.
Each case names how its run ends (None for a clean run, or text the stop must hold). The three built-ins no key
reaches, and setpilotwounds's (key 0x95, which no name compiles to), run in cases of their own in place of a
reachable one of the same shape (a jump on the original's side).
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
from test_abl import STOPS, Fail, Stop, s32  # noqa: E402
from test_abl_run import ABLMODULE_EXECUTE, APPLICATION, GAME_ROUTINES, MPLAYER, AblRun  # noqa: E402
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_READ_UNMAPPED, UC_HOOK_MEM_WRITE_UNMAPPED, UcError  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP  # noqa: E402
from test_cloadstring import LOADSTRINGA, table as string_table  # noqa: E402
from original import exe_path  # noqa: E402
from winfiles import cstr  # noqa: E402

I32, I64, P = ctypes.c_int32, ctypes.c_int64, ctypes.c_void_p
SIGNATURES = {
    'probe_mv_manager': ([ctypes.c_int32, ctypes.c_void_p, ctypes.c_int32, ctypes.c_uint32, ctypes.c_float, ctypes.c_int32], ctypes.c_int32),
    'probe_ag_real': ([], None), 'probe_ag_is_real': ([I32], I32),
    'probe_ag_world': ([ctypes.POINTER(I32), I32, ctypes.POINTER(I32), ctypes.POINTER(I32)], None),
    'probe_ag_pilots': ([], None), 'probe_ag_pilot_free': ([I32], ctypes.c_uint32),
    'probe_ag_pilot_make': ([I32, I32], ctypes.c_uint32),
    'probe_ag_object': ([ctypes.POINTER(I32), ctypes.POINTER(I32)], P), 'probe_ag_sees': ([P, I32], None),
    'probe_ag_movers': ([I32, ctypes.POINTER(P), I32], None),
    'probe_ag_team': ([I32, I32, ctypes.POINTER(I32), I32, ctypes.POINTER(I32), I32, ctypes.POINTER(I32), I32,
                       ctypes.POINTER(P), I32], None),
    'probe_ag_contacts': ([ctypes.POINTER(P), I32], None), 'probe_ag_sort_list': ([], None),
    'probe_ag_lists': ([ctypes.POINTER(P), I32, ctypes.POINTER(P), I32, ctypes.POINTER(P), I32], None),
    'probe_ag_current': ([P], None), 'probe_ag_state': ([ctypes.POINTER(I32)], None),
    'probe_ag_sensor_ranges': ([I32, ctypes.POINTER(ctypes.c_uint32)], I32),
    'probe_ag_log': ([ctypes.POINTER(I64), I32], I32),
    'probe_ag_pilot_field': ([I32, I32, I32], None),
    'probe_ag_scenario': ([I32, ctypes.POINTER(I32), I32, I32], None),
    'probe_ag_field': ([P, I32, I32, ctypes.POINTER(I32), I32, P], None),
    'probe_ag_requests': ([ctypes.POINTER(I32)], None),
    'probe_ag_members': ([P, ctypes.POINTER(I32)], None),
    'probe_ag_watch': ([P, I32, I32, I32, ctypes.POINTER(I32)], I32),
    'probe_ag_strings': ([ctypes.c_char_p], I32), 'probe_ag_redirect': ([I32, ctypes.c_uint32, I32], I32),
    'probe_ag_pilot_word': ([I32, I32], I32), 'probe_abl_run_server': ([I32], None),
    'probe_ag_pilot_links': ([I32, P, I32, P], None), 'probe_ag_attacker': ([I32, ctypes.c_uint32, I32], None),
    'probe_ag_point': ([I32, I32], None), 'probe_ag_masters': ([ctypes.POINTER(I32), I32], None),
    'probe_ag_selected': ([I32, I32, P, I32, I32, I32, I32], None),
    'probe_ag_pilot_block': ([I32, ctypes.POINTER(I32), ctypes.POINTER(I32)], I32),
    'probe_ag_selection': ([ctypes.POINTER(I32)], None),
    'probe_mw_layout': ([ctypes.POINTER(I32), ctypes.POINTER(I32), ctypes.POINTER(I32)], I32),
}
# MC1-54's built-ins (by the original's function): run for real on both sides.
# stopmusic, the one no script can call: the compiler rejects it every way (docs/discoveries.md).
HB_STOP_MUSIC = 0x00632cb0
REAL = (0x0062f8a0, 0x0062fc10, 0x0062fe10, 0x00630290, 0x00630c30, 0x00630e40, 0x006307b0, 0x00631800, 0x00631890,
        0x00631b20, 0x00631da0, 0x00631f20, 0x00631fb0, 0x006320d0, 0x00632250, 0x006323d0, 0x006324c0, 0x00632530,
        0x006325a0, 0x00632600, 0x00632960, 0x00632a60, 0x00632aa0, 0x00632b10, 0x00632b50, 0x00632ba0, 0x00632be0,
        0x00632c30, 0x00632c70, 0x00632cb0, 0x00632ce0, 0x00632d20, 0x00632e80, 0x00632ec0, 0x00633070, 0x00633140,
        0x00633710, 0x00635ce0, 0x006340e0, 0x00634700, 0x00634f90, 0x006350c0, 0x006360c0, 0x006365c0, 0x006366a0,
        0x00636780, 0x006368d0,
        # MC1-66's.
        0x00633360, 0x00633440, 0x00633570, 0x006335f0, 0x00633670, 0x006337e0, 0x00633950, 0x00633b70, 0x00633d20,
        0x00634180, 0x00634200, 0x00634320, 0x006343a0, 0x00634420, 0x00634530, 0x00634600, 0x006347e0, 0x00634980,
        0x006349c0, 0x00634a60, 0x00634b40, 0x00634c90, 0x00634ce0, 0x00634d80, 0x006352e0, 0x006353f0, 0x00635490,
        0x006354e0, 0x00635530, 0x00635580, 0x00635600, 0x00635dd0, 0x00635f80, 0x00636170,
        # MC1-67's.
        0x0062f950, 0x0062fa30, 0x0062fc80, 0x0062fd60, 0x0062ff40, 0x0062fff0, 0x006300e0, 0x00630110, 0x006301a0,
        0x006303f0, 0x006304f0, 0x00630550, 0x00630680, 0x00630730, 0x00630810, 0x00630890, 0x006308f0, 0x00630940,
        0x00630a20, 0x00630a70, 0x00630ad0, 0x00630b20, 0x00630b80, 0x00630d10, 0x00630d90, 0x00630dc0, 0x00630df0,
        0x00630ff0, 0x006310d0, 0x006311f0, 0x00631290, 0x006312d0, 0x006313a0, 0x00631480, 0x00631510, 0x00631570,
        0x006315d0, 0x00631700, 0x00632d60, 0x00632e00, 0x00632fd0, 0x00633230, 0x006332e0, 0x006348f0, 0x00635220,
        0x00635290)

# The globals.
CUR_OBJECT, MOVER_LIST, MOVER_ROSTER = 0x007d86c8, 0x007d82b8, 0x007dfec0
OBJECT_LIST, CLAN_LIST, IS_LIST = 0x007e3718, 0x007e371c, 0x007e3720
COMMANDER_TABLE, NUM_COMMANDERS = 0x007dd090, 0x007dd08c
CLAN_TEAM, ALLIED_TEAM, IS_TEAM, HOME_TEAM = 0x007e4938, 0x007e493c, 0x007e4940, 0x007e4944
THE_INTERFACE, LAND, SOUND_SYSTEM, SCENARIO = 0x007ab1dc, 0x00809f64, 0x00809454, 0x00809404
CREATED_ROSTER, CREATOR_PART = 0x00808ca8, 0x00809438
# The functions the built-ins call, stood in for.
GROUP_STATUS = 0x00667980
CREATE_SCENARIO_OBJECT, SET_OBJ_TIMER, CHECK_OBJ_TIMER = 0x007379d0, 0x00737dc0, 0x00737e20
SET_OBJ_STATUS, CHECK_OBJ_STATUS, SET_OBJ_TYPE, CHECK_OBJ_TYPE, SET_OBJ_POS = 0x00737eb0, 0x00737ef0, 0x00737f30, \
    0x00737f70, 0x00737fb0
ACTIVATE_MECH, CALL_STRIKE, ELEVATION, MARK_SEEN = 0x006d05a0, 0x006d2990, 0x0073c340, 0x0073c600
MUSIC, STOP_MUSIC, SFX, VIDEO, BETTY = 0x0073af60, 0x0073afd0, 0x0073afe0, 0x0073b000, 0x0073a5d0
ADD_TIMER, REMOVE_TIMER = 0x00615530, 0x006155f0
ORDER_CAPTURE, ORDER_FIXED, ADD_SALVAGE, REMOVE_SALVAGE = 0x006aab20, 0x006aa630, 0x00745b00, 0x00745be0
SENSOR_SIZE = 0x1ec
TACTICAL_MAP, DIFFICULTY = 0x00809ef4, 0x0072fd00
# MC1-67's: the scripts' selections and the orders' globals; the pilots', the groups', the movers', the teams' and
# the sensors' functions.
CUR_WARRIOR, CUR_GROUP, CUR_CONTACT, IS_UNIT_ORDER, CUR_ALARM, TAC_ORDER_ORIGIN = 0x007d86d0, 0x007d86c4, \
    0x007d86d4, 0x007d86c0, 0x007d86b8, 0x0078d324
SCENARIO_TIME, MASTER_LIST, NUM_MASTERS, ASSERT = 0x007f09c4, 0x007dd054, 0x007dd050, 0x00644250
LAST_TARGET, SET_TARGET, SET_MOVE_GOAL, MOVE_PATH, ATTACKER_INFO, ATTACKERS, ALARM, RADIO_MSG, TAC_PARAMS = \
    0x006a3180, 0x006a32e0, 0x006a3410, 0x006a3700, 0x006a30c0, 0x006a3100, 0x006a7410, 0x006a2280, 0x006c5830
ORDER_WAIT, ORDER_MOVE_POINT, ORDER_MOVE_OBJECT, ORDER_POWER_UP, ORDER_POWER_DOWN, ORDER_ATTACK, ORDER_WITHDRAW = \
    0x006a8630, 0x006a8830, 0x006a8ab0, 0x006a9610, 0x006a97f0, 0x006a9a10, 0x006aa100
ORDER_REFIT, ORDER_LOAD, ORDER_DEPLOY = 0x006aa4a0, 0x006aa800, 0x006aa9a0
POINT_PILOT, GROUP_MOVE_POINT, GROUP_MOVE_OBJECT, GROUP_POWER_DOWN, GROUP_POWER_UP, GROUP_ATTACK, GROUP_WITHDRAW = \
    0x00667960, 0x006686f0, 0x00668770, 0x006688f0, 0x00668960, 0x006689d0, 0x00668a70
VISUAL_RANGE, SET_CHALLENGER, CHALLENGER = 0x00688040, 0x00688050, 0x00688060
# The real teams (MC1-89): Team's vtable (0x007841fc), the contact manager (0x007dd0b0), getContacts' sort list.
VT_TEAM, CONTACT_MANAGER, CONTACT_SORT_LIST, TEAM_SIZE = 0x007841fc, 0x007dd0b0, 0x007e4954, 0x818
PILOT_SIZE = 0x1e60  # a MechWarrior's 0x1e5c bytes, rounded up
# MechWarrior::init and destroy (MC1-106: the pilots are real, made on both sides as warrior.py makes them).
PM_NEW, PM_INIT, PATH_MANAGER = 0x006bd0e0, 0x006bd120, 0x00807fe4
PILOT_NEW, PILOT_DELETE, PILOT_INIT, PILOT_DESTROY = 0x006a17d0, 0x006a17f0, 0x006a1850, 0x006a2450
PILOT_TARGET, PILOT_RADIO, PILOT_SORT_LIST = 0x1e28, 0x1e4c, 0x007f04ec
TURN, USE_SOUND = 0x007f09c0, 0x007a5460
# The built-ins no key reaches (preserved): SetBRValue, GetMaxArmor, GetMaxDmg.
PRESERVED = (0x006333d0, 0x006334e0, 0x006339e0)
# The log's codes for the world's calls (tests/probe_ablgame.cpp's); an object's are its vtable slots.
(L_GROUP_MOVERS, L_GROUP_STATUS, L_SET_STRIKES) = range(0x1000, 0x1003)
(L_CREATE, L_SET_OBJ_TIMER, L_CHECK_OBJ_TIMER, L_SET_OBJ_STATUS, L_CHECK_OBJ_STATUS, L_SET_OBJ_TYPE,
 L_CHECK_OBJ_TYPE, L_SET_OBJ_POS, L_ACTIVATE, L_CALL_STRIKE, L_MUSIC, L_STOP_MUSIC, L_SFX, L_VIDEO, L_BETTY,
 L_ADD_TIMER, L_REMOVE_TIMER, L_ELEVATION, L_MARK_SEEN) = range(0x1008, 0x101b)
(L_NEEDS_REFIT, L_ORDER_CAPTURE, L_ORDER_FIXED, L_ADD_SALVAGE, L_REMOVE_SALVAGE, L_SET_RANGE,
 L_SET_TYPE_ID) = range(0x101b, 0x1022)
(L_POINT_PILOT, L_LAST_TARGET, L_SET_TARGET, L_SET_MOVE_GOAL, L_MOVE_PATH, L_ATTACKER_INFO, L_ATTACKERS, L_ALARM,
 L_RADIO_MSG, L_TAC_PARAMS, L_ORDER_WAIT, L_ORDER_MOVE_POINT, L_ORDER_MOVE_OBJECT, L_ORDER_POWER_UP,
 L_ORDER_POWER_DOWN, L_ORDER_ATTACK, L_ORDER_WITHDRAW, L_ORDER_REFIT, L_ORDER_LOAD, L_ORDER_DEPLOY,
 L_GROUP_MOVE_POINT, L_GROUP_MOVE_OBJECT, L_GROUP_POWER_DOWN, L_GROUP_POWER_UP, L_GROUP_ATTACK, L_GROUP_WITHDRAW,
 L_VISUAL_RANGE, L_SET_CHALLENGER, L_CHALLENGER) = range(0x1022, 0x103f)
# The fields' kinds (tests/probe_ablgame.cpp's probe_ag_field).
WORD, PILOTS, ARMOR, BODY, TRAIN, BUILDING_APP, TREE_APP, SENSOR, OBJECT, SOMETHING, SALVAGE, NAME, INVENTORY = \
    0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13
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


# The bytes of a pilot's orders (five, at these bases) that TacticalOrder::init (0x006c5510) never writes: the
# original's copy of an order carries what the stack held there (its writes: +0 to +0x2f, +0xd8, +0xe8 to +0x129,
# +0x12c).
ORDER_BASES = (0x46c, 0x5a4, 0x6dc, 0x814, 0x94c)
ORDER_UNWRITTEN = ((0x30, 0xd8), (0xd9, 0xe8), (0x12a, 0x12c), (0x130, 0x138))


def residue(offset):
    return any(base + lo <= offset < base + hi for base in ORDER_BASES for lo, hi in ORDER_UNWRITTEN)


# ---- The world.
OBJECT_INTS = ('cls', 'part', 'status', 'awake', 'exists', 'disabled', 'destroyed', 'withdrawing', 'commander', 'side',
               'control', 'group', 'team', 'pilot', 'mgroup', 'typenum', 'cv', 'building', 'captured',
               'captureable', 'damage', 'refit', 'need_refit', 'artillery', 't30', 't34', 't38', 't3c', 't40', 't44',
               'fire1', 'fire2', 'optimal', 'facing', 'visual', 'ctype', 'tagged', 'challenger', 'sslot', 'sbroken', 'local', 'arc', 'view', 'canpower', 'nweap', 'edge', 'blocker')


def thing(cls, part, x=0.0, y=0.0, z=0.0, distance=0.0, sees=(), **kw):
    o = dict(cls=cls, part=part, status=0, awake=1, exists=1, disabled=0, destroyed=0, withdrawing=0, commander=0,
             side=0, control=0, group=0, team=-1, pilot=-1, mgroup=-1, typenum=part & 0xff, cv=0, building=0,
             captured=0, captureable=0, damage=0, refit=0, need_refit=0, artillery=0, t30=0, t34=0, t38=0, t3c=0,
             t40=0, t44=0, fire1=0, fire2=0, optimal=0, facing=0, visual=0, ctype=0, tagged=0, challenger=0,
             sslot=0xff, sbroken=0, local=-1, arc=0, view=0, canpower=1, nweap=0, edge=0, blocker=0,
             fields=[], xyz=[bits(x), bits(y), bits(z)], distance=bits(distance), sees=set(sees))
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
        numbers=[1, 2, 0], enemies=[3, 5, 7], sensed=[2, 0, 4], aligns=[-1, 1, 1],
        team_sensors={0: [530, 515], 1: [513], 2: [515, 513, 530]}, allies=0, home=2, commanders=2, fire_word=bits(1500.0), network=0,
        sound=1, strikes=[1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12], created=[(4352, 0), (4353, 1), (4354, 0), (4352, 0)],
        creator=3, pilots=[0, 2, 0, 1, 2] + [0] * 11, elevation=bits(17.75), current=0, server=0, scenario=1,
        warriors=[], tacmap=1, pilot_words={},
        # MC1-67's: the selections (a pilot, a group's key, a part), the orders' globals, the pilots' vehicles,
        # radios (enabled, or absent for none) and targets, getAttackerInfo's records ((pilot, attacker): the time's
        # bits), the groups' point pilots, the master components' short ranges.
        warrior=-1, cur_group=-1, contact=0, unit_order=0, alarm=0, origin=1, time=bits(0.0), vehicles={},
        radios={}, targets={}, attacker_times={}, points={}, masters=[])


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


def armor(*locations):
    """An armor array's values: (current, most) each."""
    return [v for cur, most in locations for v in (bits(cur), most)]


def body(*locations):
    """A body array's values: (current, most, state) each."""
    return [v for cur, most, state in locations for v in (bits(cur), most, state)]


MECH_ARMOR = armor((9.0, 9), (30.5, 32), (20.0, 24), (19.0, 24), (18.0, 20), (17.25, 20), (10.0, 16), (11.0, 16),
                   (12.0, 12), (8.0, 8), (6.5, 8))
MECH_BODY = body((3.0, 3, 0), (20.0, 21, 0), (14.0, 14, 0), (13.5, 14, 0), (10.0, 12, 0), (10.0, 12, 1), (8.0, 10, 0),
                 (2.0, 10, 2))


def mover_fields(armor_values, body_values, top, now, sensor=0):
    return [(0x10c, ARMOR, armor_values), (0x110, WORD, [len(armor_values) // 2]),
            (0xf8, BODY, body_values), (0xfc, WORD, [len(body_values) // 3]),
            (0x144, WORD, [bits(top)]), (0x148, WORD, [bits(now)]), (0x128, SENSOR, [sensor])]


def unit_world(**changes):
    """The default world with MC1-66's: the movers' armor, body, speeds, sensors and pilots' ids and wounds; a
    building, a tree building, a turret, a gate, train cars, terrain pieces, repair bays; the scenario's pilots."""
    w = default_world()
    by = {o['part']: o for o in w['objects']}
    by[512].update(cv=120, need_refit=1, damage=bits(4.5), side=1,
                   fields=mover_fields(MECH_ARMOR, MECH_BODY, 64.0, 32.0, 1))
    by[513].update(cv=80, captured=1, side=1, fields=mover_fields(
        armor((0.0, 9), (0.0, 32), (24.0, 24), (24.0, 24), (20.0, 20), (20.0, 20), (16.0, 16), (16.0, 16),
              (32.0, 32), (8.0, 8), (8.0, 8)),
        body((3.0, 3, 0), (21.0, 21, 0), (1.0, 14, 0), (14.0, 14, 2), (12.0, 12, 0), (0.5, 12, 0), (10.0, 10, 0),
             (10.0, 10, 0)), 50.0, 50.0) + [(0x7cc, SOMETHING, [])])
    by[514].update(captureable=1, side=1, fields=mover_fields(
        armor((10.0, 20), (5.0, 10), (7.5, 15), (0.0, 12), (3.0, 6)), body((4.0, 8, 0), (8.0, 8, 2)), 0.0, 10.0, 3) +
        [(0x8c4, WORD, [1])])
    by[515].update(fields=[(0x128, SENSOR, [4])])
    by[528].update(captured=1, fields=mover_fields(
        armor((9.0, 9), (5.0, 32), (24.0, 24), (24.0, 24), (20.0, 20), (20.0, 20), (16.0, 16), (16.0, 16),
              (2.0, 12), (8.0, 8), (8.0, 8)), body((3.0, 3, 0)), 0.0, 0.0))
    by[529].update(fields=mover_fields(MECH_ARMOR, MECH_BODY, 64.0, 70.0))
    by[530].update(pilot=5, fields=mover_fields(
        armor((10.0, 20), (10.0, 10), (15.0, 15), (6.0, 12), (0.0, 0)), body(), 40.0, 30.0))
    by[4096].update(artillery=1, fields=[(0xac, WORD, [bits(100.0)]), (0xb4, SENSOR, [2])])
    by[4097].update(building=1, captureable=1, damage=bits(50.0), t30=200, fields=[
        (0x88, BUILDING_APP, [4, -1, 3]), (0xdc, SENSOR, [7]), (0xe0, WORD, [1]), (0xf0, PILOTS, [-2, 6, -2, -2])])
    by[4098].update(building=1, damage=bits(100.0), t30=80, fields=[
        (0x88, TREE_APP, [3]), (0x110, WORD, [0]), (0x11c, PILOTS, [-2, -2, -2, 7]), (0, SALVAGE, [1, 2, 5, 6]),
        (0x12c, WORD, [1]), (0x130, WORD, [0])])
    w['objects'] += [
        thing(0x1e, 4101, building=1, damage=bits(41.0), t30=40, captureable=1, fields=[(0x110, WORD, [1])]),
        thing(0x1f, 4102, damage=bits(10.0), t30=50, fields=[(0xe4, WORD, [1]), (0xd8, WORD, [7]),
                                                             (0xdc, WORD, [8])]),
        thing(0x1d, 4103, damage=bits(25.0), t44=100, fields=[(0xd0, TRAIN, [bits(30.0), bits(10.0)])]),
        thing(0x18, 4104, damage=bits(15.0), t3c=60, t30=7, fields=[(0x4c, WORD, [5])]),
        thing(0x18, 4105, damage=bits(0.0), fields=[(0x4c, WORD, [7])]),
        thing(0x18, 4106, damage=bits(2.5), t30=9, fields=[(0x4c, WORD, [3])]),
        thing(0x16, 4107, damage=bits(33.0), t30=100),
        thing(0x1b, 4108, side=1, refit=bits(5.0), building=1, fields=[(0x12c, WORD, [1]), (0x130, WORD, [0])]),
        thing(0x1b, 4109, side=1, refit=bits(5.0), building=1, fields=[(0x12c, WORD, [1]), (0x130, WORD, [1]),
                                                                      (0x134, OBJECT, [514])]),
        thing(0x1b, 4110, side=1, refit=bits(0.0), building=1, fields=[(0x12c, WORD, [1])]),
        thing(0x1b, 4111, side=1, refit=bits(5.0), building=1),
        thing(0x10, 4112, building=1, t30=10, damage=bits(-2.0), fields=[(0x88, BUILDING_APP, [4, 1, 2])]),
        thing(0x1d, 4113, damage=bits(250.0), t44=100, fields=[(0xd0, TRAIN, [bits(30.0), bits(10.0)])]),
        thing(0x1d, 4114, fields=[(0xd0, TRAIN, [bits(30.0), bits(10.0)])]),
        thing(0x1b, 4115, side=1, refit=bits(5.0), building=1, fields=[(0x12c, WORD, [1]), (0x130, WORD, [0]),
                                                                      (0x134, OBJECT, [512])]),
        thing(0x1e, 4116, building=1, damage=bits(1.0), t30=40),
        thing(0x1b, 4117, side=1, refit=bits(5.0), building=1, fields=[(0x12c, WORD, [1]), (0x130, WORD, [1])]),
    ]
    w['misc'] = w['misc'] + list(range(4101, 4118))
    w['warriors'] = [0, 1, -1, 2, 3, 4, 5]
    w['pilot_words'] = {(k, 0x18): 1000 + k for k in range(16)}
    w['pilot_words'].update({(0, 0x2c): bits(0.0), (1, 0x2c): bits(2.7), (2, 0x2c): bits(7.0), (3, 0x2c): bits(8.0),
                             (4, 0x2c): bits(9.6), (5, 0x2c): bits(5.0)})
    for k, v in changes.items():
        if k in w:
            w[k] = v
        else:
            part, field = k.split('_', 1)
            for o in w['objects']:
                if o['part'] == int(part[1:]):
                    o[field] = v
    return w


def pilot_world(words=None, **changes):
    """unit_world with MC1-67's: the pilots' vehicles, radios, targets, attackers, memory and orders' words; the
    movers' fire ranges, current weapons and inventories, contact types, facings, visual ranges, a challenger; the
    groups' point pilots, the master components; the scenario's clock."""
    w = unit_world()
    by = {o['part']: o for o in w['objects']}
    by[512].update(fire1=bits(150.0), fire2=bits(90.0), optimal=bits(140.0), facing=bits(33.5), visual=bits(500.0),
                   ctype=2, tagged=1, challenger=528)
    by[512]['fields'] += [(0x141, WORD, [1]), (0x114, INVENTORY, [3, 1, 4])]
    by[513].update(fire1=bits(-1.0), fire2=bits(60.0), optimal=bits(120.0), facing=bits(-12.0), visual=bits(250.0),
                   ctype=1, tagged=0)
    by[513]['fields'] += [(0x141, WORD, [0xff])]
    by[514].update(fire1=0x7fc00000, fire2=bits(10.0), optimal=bits(80.0), ctype=3, tagged=2)
    by[514]['fields'] += [(0x141, WORD, [0]), (0x114, INVENTORY, [2]), (0x8e8, SOMETHING, [])]
    by[528].update(fire1=bits(200.0), facing=bits(90.0), visual=bits(300.0), ctype=0, tagged=1)
    by[528]['fields'] += [(0x141, WORD, [2]), (0x114, INVENTORY, [5, 5, 0])]
    by[530]['fields'] += [(0x141, WORD, [0xff])]
    w.update(vehicles={0: 512, 1: 513, 2: 514, 3: 528, 4: 529, 5: 530}, radios={0: 1, 1: 0, 3: 1, 5: 0},
             targets={0: 528, 2: 4097, 3: 512}, points={0: 0, 1: 2, 32: 3}, time=bits(100.25),
             attacker_times={(0, 528): bits(12.5), (0, 4096): bits(30.0), (3, 512): bits(99.0)},
             masters=[bits(r) for r in (30.0, 90.0, 120.0, 45.5, 60.0, 300.0)])
    # The NaNs here are quiet: the x87's fld makes a signaling one quiet (the port's x87Copy too), the emulator
    # doesn't, here.
    cells = {(0, 0x2c0 + 4 * k): v for k, v in ((0, 11), (1, -4), (2, bits(2.25)), (9, 0x7fc00005), (1766, 77))}
    w['pilot_words'].update(cells)
    w['pilot_words'].update({(0, 0x2bc): bits(75.0), (0, 0x124): bits(40.0), (0, 0xda4): 5, (0, 0x1e50): 1,
                             (1, 0xdc8): 1, (1, 0xda4): -1, (1, 0x124): bits(-1.0), (2, 0x124): bits(0.0),
                             (3, 0x124): 0x7fc00000, (3, 0x2bc): 0x7fc00007})
    w['pilot_words'].update(words or {})
    for k, v in changes.items():
        if k in w:
            w[k] = v
        else:
            part, field = k.split('_', 1)
            for o in w['objects']:
                if o['part'] == int(part[1:]):
                    o[field] = v
    return w


def sides_world(**changes):
    """pilot_world with MC1-89's: the real teams' lists. The sensors' slots (each mover's own sensor, its slot in its
    inventory: 0xff none; whether broken), what the teams' sight and sensor lists hold (how many: each names the
    objects by their place in the order made), and each team's sensors' owners."""
    w = pilot_world(current=512)
    by = {o['part']: o for o in w['objects']}

    def sensor(part, ident, **kw):
        o = by[part]
        o['fields'] = [f for f in o['fields'] if f[0] != 0x128] + [(0x128, SENSOR, [ident])]
        o.update(kw)
    sensor(512, 1, sslot=0)
    sensor(513, 2, sslot=1, sbroken=1)
    sensor(514, 3, sslot=2)
    sensor(515, 4, sslot=0)
    sensor(528, 5, sslot=1, status=5)
    sensor(529, 6)
    sensor(530, 7, sslot=0)
    by[528]['ctype'] = 2
    by[529]['ctype'] = 1
    by[530]['ctype'] = 2
    by[4096]['ctype'] = 1
    by[4097]['ctype'] = 2
    for k, v in changes.items():
        if k in w:
            w[k] = v
        else:
            part, field = k.split('_', 1)  # (p512_awake: that object's field)
            by[int(part[1:])][field] = v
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




def tmodule(body):
    """pmodule with MC1-106's own arrays for an order's numbers: the original's getParamData writes up to 14 words."""
    return HEAD + VARS + PVARS + ''.join(f'    integer[16] oc{k};\n    integer[16] ol{k};\n' for k in range(5)) + \
        'code\n' + body + 'endmodule.\n'


def smodule(body):
    """module with MC1-89's own array of counts: a team's status counts have nine slots (the original's `c` has 4)."""
    return HEAD + VARS + '    integer[12] sc;\n' + 'code\n' + body + 'endmodule.\n'


POSITION = '    p[0] = 12.3;\n    p[1] = -7.7;\n    p[2] = 99.0;\n'
# MC1-67's scalars (the built-ins that write a scalar variable): their own module, the others' layout kept.
PVARS = '    real d1;\n    real d2;\n    integer t1;\n'


def pmodule(body):
    return HEAD + VARS + PVARS + 'code\n' + body + 'endmodule.\n'


CONTACT_STATUS = pmodule(assign('res', ['getcontactstatus(t1)']) + '    res[1] = t1;\n' +
                         assign('g', ['getcontactrelativeposition(d1, d2)']) + '    rr[0] = d1;\n    rr[1] = d2;\n')
ORDERS = ['orderwait(2.5, true)', 'orderwait(3.5, false)', 'orderwait(-0.5, true)', 'orderwait(3000000000.0, true)',
          'ordermoveto(p, true)', 'ordermoveto(p, false)', 'ordermovetoobject(528, true)',
          'ordermovetoobject(5, false)',
          'ordermovetoobject(9999, true)', 'ordermovetoobject(-1, false)', 'ordermovetocontact(true)',
          'ordermovetocontact(false)', 'orderpowerup', 'orderpowerdown', 'orderattackobject(528, 1, 2, 3, true)',
          'orderattackobject(0, 1, 2, 3, false)', 'orderattackobject(7, 1, 1, 1, true)',
          'orderattackobject(-1, 4, 5, 6, true)', 'orderattackobject(9999, 0, 0, 0, false)',
          'orderattackcontact(7, 8, 9, true)', 'orderattackcontact(0, 0, 0, false)', 'orderwithdraw']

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
    # MC1-66's.
    ('br_armor_pilot', module(assign('res', [f'getcurrentbrvalue({i})' for i in (512, -1, 9999, 4097, 1)] +
                                     [f'getarmorpts({i})' for i in (512, 513, 514, 516, 4097, 9999, 530)] +
                                     [f'getpilotid({i})' for i in (512, 514, 529, 4097, 9999)]) +
                              assign('rr', [f'getpilotwounds({i})' for i in (512, 513, 514, 4097, 9999, 530)])),
     unit_world(current=513), None),
    ('br_none', module(assign('res', ['getcurrentbrvalue(-1)'])), unit_world(), None),
    ('armor_count_negative', module(assign('res', ['getarmorpts(512)'])),
     unit_world(p512_fields=[(0x10c, ARMOR, MECH_ARMOR), (0x110, WORD, [0x80])]), None),
    ('object_damage', module(assign('res', [f'getobjectdamage({i})' for i in (
        4097, 4098, 4101, 4104, 4105, 4106, 4107, 4112, 512, 4099, 9999, 4102, 4103)] +
        [f'getobjectmaxdmg({i})' for i in (4097, 4098, 4101, 4104, 4106, 4107, 512, 4099, 9999)])),
     unit_world(), None),
    ('set_object_damage', module(calls([f'setobjectdamage({i}, {v})' for i, v in (
        (4097, 50), (4097, 10), (4097, 150), (4097, 0), (4097, -5), (4099, 50), (4106, 50), (4107, 60), (4104, 100),
        (4105, 100), (512, 50), (9999, 50), (4101, 99), (4098, 100))])), unit_world(), None),
    ('set_object_damage_server', module(calls(['setobjectdamage(4097, 60)', 'setobjectdamage(4107, 80)'])),
     unit_world(network=1, server=1), None),
    ('set_object_damage_client', module(calls(['setobjectdamage(4097, 60)'])), unit_world(network=1), None),
    ('damage_object', module(assign('res', [f'damageobject({t}, {a}, {w}, {d}, {loc}, 99.0, {ang})'
                                            for t, a, w, d, loc, ang in (
        (1, 512, 3, 12.5, 2, 45.0), (4097, -1, 7, 30.0, 0, 0.0), (9999, 512, 1, 1.0, 1, 1.0),
        (4097, 9999, 1, 1.0, 1, 1.0), (500, 4096, -1, 250.0, -1, 180.0), (-1, 513, 2, 0.5, 4, -90.0),
        (33, 512, 1, 1.0, 1, 1.0), (165, 512, 1, 1.0, 1, 1.0), (512, 512, 6, 3.25, 7, 10.0))])),
     unit_world(current=4096), None),
    ('damage_object_none', module(assign('res', ['damageobject(4097, -1, 1, 1.0, 1, 1.0, 1.0)'])), unit_world(), None),
    ('damage_object_client', module(assign('res', ['damageobject(1, 512, 3, 12.5, 2, 1.0, 45.0)',
                                                   'damageobject(4097, 512, 3, 12.5, 2, 1.0, 45.0)'])),
     unit_world(network=1), None),
    ('damage_object_server', module(assign('res', ['damageobject(1, 512, 3, 12.5, 2, 1.0, 45.0)',
                                                   'damageobject(4097, 512, 3, 12.5, 2, 1.0, 45.0)'])),
     unit_world(network=1, server=1), None),
    ('tonnage_sensors', module(calls(['settonnage(512, 55.5)', 'settonnage(1, 3.0)', 'settonnage(-1, 7.25)',
                                      'settonnage(9999, 1.0)', 'setexplosiondamage(4097, 120.0)',
                                      'setexplosiondamage(500, 1.0)', 'setexplosiondamage(-1, 2.0)',
                                      'setexplosionradius(4097, 33.5)', 'setexplosionradius(165, 1.0)',
                                      'setexplosionradius(9999, 4.0)'] +
                                     [f'setsensorrange({i}, {r})' for i, r in (
                                         (512, 300.0), (513, 50.0), (514, 75.5), (515, 20.0), (516, 1.0),
                                         (4096, 250.0), (4097, 100.0), (4112, 60.0), (4098, 5.0), (1, 5.0),
                                         (9999, 5.0), (-1, 12.0))])), unit_world(current=4101), None),
    ('salvage', module(calls(['setsalvage(4097, 3, 260)', 'setsalvage(4097, -1, 7)', 'setsalvage(4098, 9, 10)',
                              'setsalvage(1, 1, 1)', 'setsalvage(9999, 1, 1)', 'setsalvage(-1, 4, 4)'] +
                             [f'setsalvagestatus({i}, {v})' for i, v in (
                                 (4097, 'true'), (512, 'false'), (516, 'true'), (4099, 'true'), (1, 'true'),
                                 (-1, 'true'), (4098, 'false'), (9999, 'true'))])), unit_world(current=528), None),
    ('salvage_no_map', module(calls(['setsalvagestatus(4097, true)', 'setsalvagestatus(512, false)'])),
     unit_world(tacmap=0), None),
    ('animation', module(calls(['setanimation(4097, 2, 0)', 'setanimation(4112, 4, 1)', 'setanimation(4098, 3, 300)',
                                'setanimation(1, 1, 1)', 'setanimation(512, 1, 1)', 'setanimation(9999, 1, 1)'])),
     unit_world(), None),
    ('animation_minus_one', module(calls(['setanimation(-1, -1, 0)'])), unit_world(current=4112), None),
    ('capture', module(calls(['setcaptured(4097)', 'setcaptured(9999)', 'ordercapture(4097, 5)',
                              'ordercapture(9999, 5)', 'setcaptureable(4097, false)',
                              'setcaptureable(514, true)', 'setcaptureable(4098, true)', 'setcaptureable(4101, false)',
                              'setcaptureable(512, true)', 'setcaptureable(4102, true)',
                              'setcaptureable(9999, true)']) +
                       assign('res', [f'iscaptured({i})' for i in (1, 500, 501, 513, 4097, 9999, 33, 165)]) +
                       assign('bb', [f'iscapturable({i})' for i in (514, 4097, 512, 9999)] +
                              [f'wasevercapturable({i})' for i in (514, 4097, 4098, 4101, 512, 9999)])),
     unit_world(current=512), None),
    ('capture_network', module(calls(['setcaptureable(4097, true)', 'setcaptureable(512, true)'])),
     unit_world(network=1), None),
    # (ordercapture with no mover selected: the original's target is whatever ECX held, FIX (A); not compared.)
    ('building_names', module(calls(['setbuildingname(4097, 411)', 'setbuildingname(4097, 103)',
                                     'setbuildingname(4098, 100)', 'setbuildingname(4101, 60000)',
                                     'setbuildingname(512, 411)', 'setbuildingname(9999, 411)',
                                     'setbuildingname(4108, 102)'])), unit_world(), None),
    # (addprisoner's answer is dropped: the compiler takes it as a statement.)
    ('prisoners', module(calls(['addprisoner(4097, 1001)', 'addprisoner(4098, 1003)', 'addprisoner(4097, 5555)',
                                'addprisoner(4101, 1000)', 'addprisoner(512, 1000)', 'addprisoner(9999, 1000)',
                                'addprisoner(4112, 1005)', 'addprisoner(4112, 1002)'])), unit_world(), None),
    ('prisoners_no_scenario', module(calls(['addprisoner(4097, 1001)'])), unit_world(scenario=0), None),
    ('prisoners_no_pilots', module(calls(['addprisoner(4097, 1001)', 'addprisoner(4098, 1)'])),
     unit_world(warriors=[]), None),
    ('trains_gates', module(calls(['settrainspeed(4103, 12.5)', 'settrainspeed(4113, -40.0)',
                                   'settrainspeed(4114, 40.0)', 'settrainspeed(4097, 1.0)',
                                   'settrainspeed(9999, 1.0)', 'lockgateopen(4102)', 'lockgateopen(4097)']) +
                            assign('bb', ['isgateopen(4102)', 'isgateopen(4097)', 'isgateopen(1)',
                                          'isgateopen(9999)'])), unit_world(), None),
    ('gate_closed', module(calls(['lockgateclosed(4102)', 'lockgateclosed(9999)'])), unit_world(), None),
    ('gate_released', module(calls(['releasegatelock(4102)']) + assign('bb', ['isgateopen(4102)'])),
     unit_world(p4102_fields=[(0xe4, WORD, [0])]), None),
    # (Not a class getunitstatus knows (4099's): the original's answer is its frame's stale words, FIX (A).)
    ('unit_status', module(assign('rr', [f'getunitstatus({i})' for i in (
        512, 513, 514, 528, 529, 530, 4097, 4098, 4101, 4102, 4103, 4104, 4105, 4106, 4107, 4112, 4113, 4116,
        9999)])), unit_world(), None),
    ('unit_status_wounds', module(assign('rr', [f'getunitstatus({i})' for i in (512, 513, 514, 528, 529, 530)])),
     unit_world(pilots=[0] * 16, p512_pilot=2, p513_pilot=3, p514_pilot=4, p528_pilot=0, p529_pilot=1,
                p530_pilot=5), None),
    ('repair', module(calls(['repair(512, 3.5)', 'repair(513, 1000.0)', 'repair(514, 5.0)', 'repair(4097, 5.0)',
                             'repair(9999, 1.0)', 'repair(529, 1.25)', 'repair(528, 0.0)']) +
                      assign('res', [f'getrepairstate({i})' for i in (512, 513, 514, 528, 529, 530, 516, 4097,
                                                                      9999)])), unit_world(), None),
    ('repair_state_first', module(assign('res', [f'getrepairstate({i})' for i in (512, 513, 529)])), unit_world(),
     None),
    ('get_fixed', module(assign('res', [f'getfixed({u}, {b}, {x})' for u, b, x in (
        (512, 4108, 2), (512, 4108, 7), (513, 4108, 1), (514, 4108, 1), (514, 4109, 1), (512, 4109, 1),
        (512, 4110, 1), (512, 4111, 1), (512, 4097, 1), (512, 9999, 1), (516, 4108, 1), (9999, 4108, 1),
        (528, 4108, 1), (512, 4115, 1), (529, 4115, 1), (530, 4109, 1), (512, 4117, 1), (513, 4117, 1))])),
     pilot_world(p529_side=1, p529_need_refit=1, p530_side=1), None),
    ('get_fixed_given', module(assign('res', [f'getfixed({u}, {b}, {x})' for u, b, x in (
        (514, 4108, 3), (514, 4108, 2))])),
     pilot_world(p514_need_refit=1, p514_side=1), None),
    ('get_fixed_mech_given', module(assign('res', [f'getfixed({u}, {b}, {x})' for u, b, x in (
        (512, 4117, 1), (512, 4117, 0))])), pilot_world(), None),
    ('get_fixed_refused', module(assign('res', [f'getfixed({u}, {b}, {x})' for u, b, x in (
        (512, 4117, 1), (514, 4108, 1), (512, 4117, 7), (514, 4108, 0))])),
     pilot_world(p514_need_refit=1, p514_side=1, vehicles={0: 514, 1: 513, 2: 512, 3: 528, 4: 529, 5: 530}), None),
    ('order_capture', module(calls(['ordercapture(528, 0)', 'ordercapture(513, 1)', 'ordercapture(529, 2)',
                                    'ordercapture(514, 3)', 'ordercapture(516, 4)', 'ordercapture(530, 5)',
                                    'ordercapture(9999, 1)'])),
     pilot_world({(0, 0x68): 1}, current=512, p529_blocker=1), None),
    ('order_capture_same_side', module(calls(['ordercapture(528, 0)', 'ordercapture(529, 1)'])),
     pilot_world({(0, 0x68): 0xff}, current=512, p528_captureable=0), None),
    # MC1-67's.
    ('warriors', module(assign('res', [f'selectwarrior({n})' for n in (1, 4, 3, 0, 2, 7, 8, -1, 1, 5)])),
     pilot_world(), None),
    ('targets', module(assign('res', [f'gettarget({i})' for i in (-1, 512, 528, 513, 1, 4097, 9999, 514, 529, 530)]) +
                       calls(['settarget(512, 4097)', 'settarget(1, 528)', 'settarget(-1, -1)', 'settarget(9999, 512)',
                              'settarget(4097, 512)', 'settarget(500, 9999)', 'settarget(165, 512)']) +
                       assign('g', [f'gettarget({i})' for i in (512, 513, 514, 528, 529)])),
     pilot_world(warrior=0, current=512), None),
    ('target_unit', module(assign('res', ['gettarget(1)', 'gettarget(9999)'])),
     pilot_world(unit_order=1, cur_group=1), None),
    ('target_unit_point', module(assign('res', ['gettarget(512)'])), pilot_world(unit_order=1, cur_group=0), None),
    ('target_no_pilot', module(calls(['x = 3', 'x = gettarget(515)', 'x = 4'])), pilot_world(),
     ' execHbGetTarget:No pilot in mover! '),
    ('contacts', module(assign('res', [
        'getcontacts(a, 2, 3)', 'selectcontact(0, 513)', 'getcontactid', 'selectcontact(7, 512)', 'getcontactid',
        'selectcontact(0, 9999)', 'selectcontact(0, -1)', 'iscontact(528, 1, false)', 'getcontactid',
        'iscontact(528, 0, true)', 'iscontact(-1, 0, true)', 'getcontactid', 'iscontact(-1, 1, true)', 'getcontactid'])),
     pilot_world(current=512), None),
    ('contacts_not_mover', module(assign('res', ['getcontacts(a, 1, 1)', 'selectcontact(0, 512)',
                                                 'iscontact(512, 1, true)', 'getcontactid'])),
     pilot_world(current=4097, contact=513), None),
    ('contacts_clans', module(assign('res', ['getcontacts(g, 0, -1)', 'selectcontact(1, 513)',
                                             'iscontact(4097, 0, true)'])), pilot_world(current=529), None),
    ('contact_status', CONTACT_STATUS, pilot_world(current=512, contact=528), None),
    ('contact_status_untagged', CONTACT_STATUS, pilot_world(current=528, contact=513), None),
    ('contact_status_two', CONTACT_STATUS, pilot_world(current=513, contact=514), None),
    ('contact_status_none', CONTACT_STATUS, pilot_world(current=512), None),
    ('contact_position_no_object', pmodule(assign('g', ['getcontactrelativeposition(d1, d2)']) +
                                           '    rr[0] = d1;\n    rr[1] = d2;\n'), pilot_world(contact=528), None),
    ('weapons', module(assign('res', [
        'getweaponsready(a, 4)', 'getweaponslocked(g, 2)', 'getweaponsinrange(h, 3)', 'getweaponshots(2)',
        'getweaponshots(-5)', 'getweaponammo(512, 3)', 'getweaponammo(4097, 1)', 'getweaponammo(9999, 1)',
        'getweaponammo(-1, 1)', 'getweaponammo(513, 16777217)', 'getweaponammo(514, -7)'] +
        [f'getsensorsworking({i})' for i in (512, 514, 515, 513, 4097, 9999, -1, 1)])),
     pilot_world(current=512, warrior=0), None),
    ('weapons_not_mover', module(assign('res', ['getweaponsready(a, 1)', 'getweaponslocked(a, 1)',
                                                'getweaponsinrange(a, 1)', 'getweaponshots(1)'])),
     pilot_world(current=4097, warrior=3), None),
    ('weapons_no_target', module(assign('res', ['getweaponsinrange(a, 1)', 'getweaponsready(a, 0)'])),
     pilot_world(current=513, warrior=1), None),
    ('weapons_target_away', module(assign('res', ['getweaponsinrange(m, 5)'])), pilot_world(current=514, warrior=2),
     None),
    ('weapon_ranges', module(calls(['getweaponranges(512, p)', 'getweaponranges(513, q)', 'getweaponranges(514, u)',
                                    'getweaponranges(528, v)'])), pilot_world(), None),
    ('weapon_ranges_other', module(calls(['getweaponranges(4097, p)', 'getweaponranges(9999, q)',
                                          'getweaponranges(-1, u)', 'getweaponranges(1, v)'])),
     pilot_world(current=530), None),
    ('move_goal', module(POSITION + assign('bb', ['hasmovegoal', 'hasmovepath']) + calls(['setmovegoal(3, p)']) +
                         assign('rr', ['p[0]', 'p[1]', 'p[2]']) +
                         '    bb[2] = hasmovegoal;\n    bb[3] = hasmovepath;\n'),
     pilot_world(warrior=0), None),
    ('move_goal_unset', module(assign('bb', ['hasmovegoal', 'hasmovepath'])), pilot_world(warrior=1), None),
    ('move_goal_none', module(POSITION + calls(['setmovegoal(260, p)']) + assign('bb', ['hasmovegoal', 'hasmovepath'])
                              + assign('rr', ['p[2]'])), pilot_world(), None),
    ('challengers', module(assign('res', [
        'getchallenger(512)', 'getchallenger(-1)', 'getchallenger(1)', 'getchallenger(4097)', 'getchallenger(9999)',
        'setchallenger(513, 512)', 'getchallenger(513)', 'setchallenger(4097, 512)', 'setchallenger(512, 5)',
        'setchallenger(-1, 9999)', 'getchallenger(-1)', 'setchallenger(9999, 512)', 'setchallenger(512, -1)',
        'getchallenger(512)'])), pilot_world(current=528), None),
    ('attackers', module('    x = getattackers(a, 5.5);\n' + assign('rr', [
        'getattackerinfo(528)', 'getattackerinfo(4096)', 'getattackerinfo(512)', 'getattackerinfo(5)',
        'getattackerinfo(-1)', 'gettimewithoutorders'])), pilot_world(warrior=0), None),
    ('attackers_none', module('    x = getattackers(a, 1.0);\n' + assign('rr', ['getattackerinfo(528)',
                                                                             'gettimewithoutorders'])),
     pilot_world(), None),
    ('time_without_orders_negative', module(assign('rr', ['gettimewithoutorders'])), pilot_world(warrior=1), None),
    ('time_without_orders_zero', module(assign('rr', ['gettimewithoutorders'])), pilot_world(warrior=2), None),
    ('time_without_orders_nan', module(assign('rr', ['gettimewithoutorders'])), pilot_world(warrior=3), None),
    ('memory', module(calls(['setintegermemory(0, 7)', 'setintegermemory(5, -3)', 'setrealmemory(6, 2.5)',
                             'setintegermemory(-1, 99)', 'setrealmemory(1766, 1.25)', 'setrealmemory(3, 7.0)']) +
                      assign('res', [f'getintegermemory({k})' for k in (0, 1, 5, 6, -1, 1766, 2)]) +
                      assign('rr', [f'getrealmemory({k})' for k in (6, 1766, 0, 2, 9, 3, -1)])),
     pilot_world(warrior=0), None),
    ('attack_radius', module(assign('rr', ['setattackradius(120.0)', 'setattackradius(-1.0)', 'setattackradius(0.0)'])),
     pilot_world(warrior=0), None),
    ('attack_radius_nan', module(assign('rr', ['setattackradius(5.0)', 'setattackradius(6.0)'])),
     pilot_world(warrior=3), None),
    ('alarm', module(assign('res', ['getalarmtriggers(a)', 'getalarmtriggers(g)'])), pilot_world(warrior=0, alarm=7),
     None),
    ('tac_orders', pmodule(assign('res', [
        'gettacorder(512, d1, a)', 'getlasttacorder(-1, d2, g)', 'gettacorder(1, d1, h)', 'gettacorder(4097, d1, h)',
        'gettacorder(515, d1, h)', 'gettacorder(9999, d1, h)', 'getlasttacorder(529, d1, m)']) +
        '    rr[0] = d1;\n    rr[1] = d2;\n'), pilot_world(current=528), None),
    ('orders', module(POSITION + assign('res', [o for o in ORDERS if o != 'orderwithdraw'])),
     pilot_world(warrior=0, current=512, contact=528, origin=3), None),
    # MC1-138: each of the seven orders through a script, on units whose answers vary (the order's own branches: the unit's
    # status and canPowerUp, its distance from the goal (near, at the margin, past it, NaN), its weapons, the target's
    # state, the waits' target clearing).
    ('order_power', module(assign('res', [e for n in (1, 2, 4, 5, 6, 7) for e in (
        f'selectwarrior({n})', 'orderpowerup', 'orderpowerdown')])),
     pilot_world(warrior=0, origin=1, p512_status=5, p513_status=5, p513_canpower=0, p514_status=4, p528_status=2,
                 p529_status=0, p530_status=5, p530_local=0, p512_local=0), None),
    ('order_power_alarm', module(assign('res', [e for n in (1, 2, 4, 5, 6, 7) for e in (
        f'selectwarrior({n})', 'orderpowerup', 'orderpowerdown')])),
     pilot_world(warrior=0, origin=2, p512_status=5, p513_status=5, p513_canpower=0, p514_status=4, p528_status=2,
                 p529_status=0, p530_status=5), None),
    ('order_move_distances', module(POSITION + assign('res', [e for n in (1, 2, 4, 5, 6, 7) for e in (
        f'selectwarrior({n})', 'ordermoveto(p, true)', 'ordermovetoobject(528, false)')])),
     pilot_world(warrior=0, p512_distance=bits(0.0), p513_distance=bits(5.0), p514_distance=bits(10.0),
                 p528_distance=bits(1e30), p529_distance=0x7fc00000, p530_distance=bits(9.99)), None),
    ('order_attacks', module(assign('res', [e for n in (1, 2, 4) for e in (
        f'selectwarrior({n})', 'orderattackobject(528, 1, 0, 3, false)', 'orderattackobject(529, 1, 2, 3, true)',
        'orderattackobject(530, 0, 1, 5, true)', 'orderattackcontact(2, 2, 1, false)')])),
     pilot_world(warrior=0, contact=530, p529_destroyed=1, p530_disabled=1, p512_nweap=3, p513_nweap=0, p514_nweap=2,
                 p512_local=0), None),
    ('order_attacks_ram', module(assign('res', [e for n in (1, 2, 4) for e in (
        f'selectwarrior({n})', 'orderattackobject(528, 3, 2, 7, true)', 'orderattackobject(530, 1, 2, 3, false)',
        'orderattackcontact(1, 2, 3, true)')])),
     pilot_world(warrior=0, contact=529, p530_disabled=1, p512_nweap=3, p513_nweap=0, p514_nweap=0), None),
    ('order_attack_facing', module(assign('res', [e for n in (1, 2, 4, 5) for e in (
        f'selectwarrior({n})', 'orderattackobject(528, 1, 2, 3, true)')])),
     pilot_world(warrior=0, p512_nweap=3, p513_nweap=3, p514_nweap=3, p515_nweap=3, p512_arc=bits(30.0),
                 p513_arc=bits(30.0), p514_arc=bits(30.0), p515_arc=bits(30.0), p512_view=bits(10.0),
                 p513_view=bits(50.0), p514_view=bits(-50.0), p515_view=bits(30.0)), None),
    ('order_waits', module(assign('res', [
        'selectwarrior(1)', 'orderwait(2.5, true)', 'selectwarrior(4)', 'orderwait(1.0, false)',
        'selectwarrior(5)', 'orderwait(0.0, true)', 'selectwarrior(6)', 'orderwait(3.0, false)'])),
     pilot_world(warrior=0, p512_local=0, p528_local=2, p529_local=-1, targets={0: 528, 2: 529, 3: 512, 4: 528}),
     None),
    ('order_move_contact_run', module(assign('res', ['selectwarrior(1)', 'ordermovetocontact(true)'])),
     pilot_world(warrior=0, contact=528), None),
    ('order_move_contact_walk', module(assign('res', ['selectwarrior(1)', 'ordermovetocontact(false)'])),
     pilot_world(warrior=0, contact=528), None),
    ('order_attack_contact_pursue', module(assign('res', ['selectwarrior(1)', 'orderattackcontact(1, 2, 3, true)'])),
     pilot_world(warrior=0, contact=528, p512_nweap=3), None),
    ('order_attack_contact_stand', module(assign('res', ['selectwarrior(1)', 'orderattackcontact(1, 2, 3, false)'])),
     pilot_world(warrior=0, contact=528, p512_nweap=3), None),
    # (no unit on the side it withdraws from: the escape vector is zero, so the walk over the map, which this world has none of,
    # isn't reached)
    ('withdraw_pilot', module(assign('res', ['orderwithdraw', 'orderwithdraw'])),
     pilot_world(warrior=0, rosters={0: [], 1: [], 2: []}), None),
    ('orders_unit', module(POSITION + assign('res', [o for o in ORDERS if not o.startswith('orderwait')])),
     pilot_world(unit_order=1, cur_group=33, contact=513, origin=2, warrior=0), None),
    ('orders_unit_wait', module(calls(['x = 5', 'x = orderwait(1.0, true)', 'x = 6'])),
     pilot_world(unit_order=1, cur_group=0), ' Team orderwait needs support '),
    ('withdraw_unit_none', module(assign('res', ['orderwithdraw', 'orderwithdraw'])), pilot_world(unit_order=1), None),
    ('radio', module(calls([f'setradio({n}, {v})' for n, v in (
        (1, 'false'), (-1, 'false'), (3, 'true'), (7, 'true'), (2, 'true'), (5, 'false'), (9, 'true'), (6, 'false'),
        (0, 'true'))]) + assign('res', [f'playspeech({n}, {m})' for n, m in (
            (1, 10), (-1, 11), (3, 12), (9, 13), (5, 14), (7, -1), (0, 2))])), pilot_world(warrior=2), None),
    ('radio_warrior', module(calls(['setradio(-1, true)']) + assign('res', ['playspeech(-1, 1)'])),
     pilot_world(warrior=1), None),
    ('radio_no_warrior', module(calls(['setradio(-1, false)']) + assign('res', ['playspeech(-1, 1)'])),
     pilot_world(), None),
    # ---- MC1-106: the pilot's own calls (getLastTarget, setCurrentTarget, setMoveGoal, getMovePath, getAlarmTriggers,
    # radioMessage, TacticalOrder::getParamData) run for real on both sides, on real pilots.
    ('target_released_destroyed', module(assign('res', ['gettarget(512)', 'gettarget(512)'])),
     pilot_world(warrior=0, current=512, targets={0: 529}), None),
    ('target_released_disabled', module(assign('res', ['gettarget(512)', 'gettarget(512)'])),
     pilot_world(warrior=0, current=512, targets={0: 514}), None),
    ('target_kept_disabled', module(assign('res', ['gettarget(512)', 'gettarget(512)'])),
     pilot_world({(0, 0x1e30): 1}, warrior=0, current=512, targets={0: 514}), None),
    ('target_own_side', module(assign('res', ['gettarget(512)', 'gettarget(512)'])),
     pilot_world({(0, 0x68): 0xff}, warrior=0, current=512), None),
    ('target_own_side_kept', module(assign('res', ['gettarget(512)', 'gettarget(512)'])),
     pilot_world({(0, 0x68): 0xff, (0, 0x1e34): 1}, warrior=0, current=512), None),
    ('target_follow_flag', module(assign('res', ['gettarget(512)', 'gettarget(513)', 'gettarget(528)'])),
     pilot_world({(0, 0x1e38): 1, (3, 0x1e38): 1}, warrior=0, current=512), None),
    ('target_set_local', module(calls(['settarget(512, 528)', 'settarget(512, 4097)', 'settarget(512, 513)',
                                        'settarget(528, 512)', 'settarget(512, -1)', 'settarget(514, 528)']) +
                                assign('res', ['gettarget(512)', 'gettarget(528)'])),
     pilot_world(p512_local=0, p528_local=3, p514_local=-1, warrior=0, current=512), None),
    ('move_goal_place', module(POSITION + calls(['setmovegoal(0, p)']) + assign('bb', ['hasmovegoal', 'hasmovepath'])),
     pilot_world(warrior=0), None),
    ('move_goal_object', module(POSITION + calls(['setmovegoal(512, p)']) + assign('bb', ['hasmovegoal'])),
     pilot_world(warrior=0), None),
    ('move_goal_object_missing', module(POSITION + calls(['setmovegoal(9999, p)']) + assign('bb', ['hasmovegoal'])),
     pilot_world(warrior=0), None),
    ('move_path_fresh', module(assign('bb', ['hasmovegoal', 'hasmovepath'])), pilot_world(warrior=0), None),
    ('move_goal_cleared', module(POSITION + calls(['setmovegoal(5, p)', 'setmovegoal(-1, p)']) +
                                 assign('bb', ['hasmovegoal'])), pilot_world(warrior=1), None),
    ('alarm_records', module(assign('res', ['getalarmtriggers(a)']) + assign('rr', [])),
     pilot_world({(0, 0xa84 + 0x2c * 3): 8 << 8, **{(0, 0xa84 + 0x2c * 3 + 4 + 4 * k): 100 + k for k in range(10)}},
                 warrior=0, alarm=3), None),
    ('alarm_records_last', module(assign('res', ['getalarmtriggers(a)'])),
     pilot_world({(0, 0xa84 + 0x2c * 16): 1 << 8, (0, 0xa84 + 0x2c * 16 + 4): 77}, warrior=0, alarm=16), None),
    ('alarm_out_of_range', module(assign('res', ['getalarmtriggers(a)'])), pilot_world(warrior=0, alarm=17), None),
    ('alarm_below', module(assign('res', ['getalarmtriggers(a)'])), pilot_world(warrior=0, alarm=-1), None),
    ('tac_kinds', tmodule(
        'x = gettacorder(528, d1, oc0);\n    rr[0] = d1;\n    x = gettacorder(529, d1, oc1);\n    rr[1] = d1;\n'
        '    x = gettacorder(512, d1, oc2);\n    rr[2] = d1;\n    x = gettacorder(513, d1, oc3);\n    rr[3] = d1;\n'
        '    x = gettacorder(514, d1, oc4);\n    rr[4] = d1;\n'
        '    x = getlasttacorder(528, d2, ol0);\n    rr[5] = d2;\n    x = getlasttacorder(529, d2, ol1);\n'
        '    rr[6] = d2;\n    x = getlasttacorder(512, d2, ol2);\n    rr[7] = d2;\n'
        '    x = getlasttacorder(513, d2, ol3);\n    x = getlasttacorder(514, d2, ol4);\n'),
     pilot_world({
         # pilot 3 (528): a move to a point: code 2, origin 1, unit order, the point; last: an attack (0x10)
         (3, 0x950): bits(12.5), (3, 0x960): 1, (3, 0x95c): 1, (3, 0x964): 2, (3, 0xa24): 1, (3, 0xa38): 2,
         (3, 0x970): bits(3.7), (3, 0x974): bits(-8.2), (3, 0x978): bits(5.5), (3, 0xa6c): 9, (3, 0xa70): -3,
         (3, 0x82c): 0x10, (3, 0x814 + 0x0f8): 1, (3, 0x814 + 0xfc): 2, (3, 0x814 + 0x100): 7, (3, 0x814 + 0x104): -1,
         (3, 0x814 + 0x108): 1, (3, 0x814 + 0x10c): 1, (3, 0x814 + 0xd8): 1,
         # pilot 4 (529): a move to an object: code 3
         (4, 0x964): 3, (4, 0x960): 2, (4, 0xa24): 1, (4, 0xa38): 1, (4, 0xa34): 1, (4, 0x82c): 3, (4, 0x814 + 0xe8): 1,
         # pilot 0 (512): an attack: every field
         (0, 0x964): 0x10, (0, 0x960): 1, (0, 0xa24): 1, (0, 0xa44): 3, (0, 0xa48): 2, (0, 0xa4c): -4, (0, 0xa50): 6,
         (0, 0xa54): 5, (0, 0xa58): 7, (0, 0xa6c): 4, (0, 0xa70): 2,
         # pilot 1 (513): code 10 (a hold: the point's numbers)
         (1, 0x964): 10, (1, 0xa24): 1, (1, 0xa38): 5, (1, 0x970): bits(100.0), (1, 0x974): bits(-0.5), (1, 0x978): bits(1e9),
         # pilot 2 (514): code 1 (a wait: the common numbers only)
         (2, 0x964): 1, (2, 0x960): 3}, current=528), None),
    ('radio_home', module(assign('res', ['playspeech(-1, 20)', 'playspeech(-1, 20)', 'playspeech(-1, 23)',
                                        'playspeech(-1, 23)', 'playspeech(-1, 34)', 'playspeech(-1, 34)',
                                        'playspeech(-1, 35)', 'playspeech(-1, 35)', 'playspeech(-1, 11)',
                                        'playspeech(-1, 11)', 'playspeech(-1, 12)', 'playspeech(-1, 5)',
                                        'playspeech(-1, 5)', 'playspeech(-1, 40)', 'playspeech(-1, -1)',
                                        'playspeech(-1, 39)', 'playspeech(-1, 15)', 'playspeech(-1, 15)'])),
     pilot_world(p512_local=0, warrior=0), None),
    ('radio_status', module(assign('res', ['playspeech(2, 20)', 'playspeech(2, 20)'])),
     pilot_world(p513_local=0, warrior=0, radios={0: 1, 1: 1}, warriors=[0, 1]), None),
    ('refit_elementals', module(calls(['orderrefit(512, 1)', 'orderrefit(4097, 2)', 'orderrefit(9999, 1)',
                                       'orderrefit(-1, 4)', 'orderdeployelementals(5)', 'orderloadelementals(514)'])),
     pilot_world(current=514), None),
    ('load_elementals', module(calls(['orderloadelementals(514)', 'orderloadelementals(530)',
                                      'orderloadelementals(512)',
                                      'orderloadelementals(9999)', 'orderdeployelementals(1)', 'orderrefit(512, 1)'])),
     pilot_world(current=515, p515_pilot=6, vehicles={0: 512, 1: 513, 2: 514, 3: 528, 4: 529, 5: 530, 6: 515}), None),
    ('refit_other_class', module(calls(['orderrefit(513, 1)', 'orderrefit(4117, 1)', 'orderrefit(528, 2)'])),
     pilot_world(current=512), None),
    ('load_given', module(calls(['orderloadelementals(514)'])),
     pilot_world(current=515, p515_pilot=6, vehicles={0: 512, 1: 513, 2: 514, 3: 528, 4: 529, 5: 530, 6: 515}), None),
    ('load_wrong_vehicle', module(calls(['orderloadelementals(514)', 'orderrefit(512, 3)'])),
     pilot_world(current=515, p515_pilot=6, vehicles={0: 512, 1: 513, 2: 514, 3: 528, 4: 529, 5: 530, 6: 514}), None),
    ('deploy_wrong_vehicle', module(calls(['orderdeployelementals(1)', 'orderdeployelementals(2)'])),
     pilot_world(current=514, vehicles={0: 512, 1: 513, 2: 512, 3: 528, 4: 529, 5: 530}), None),
    ('deploy_vehicle_no_carrier', module(calls(['orderdeployelementals(1)'])),
     pilot_world(current=514, vehicles={0: 512, 1: 513, 2: 530, 3: 528, 4: 529, 5: 530}), None),
    ('load_elementals_no_pilot', module(calls(['orderloadelementals(512)', 'orderloadelementals(9999)', 'orderrefit(512, 1)'])),
     pilot_world(current=515), None),
    ('deploy_no_carrier', module(calls(['orderdeployelementals(2)', 'orderrefit(512, 3)'])), pilot_world(current=530),
     None),
    ('elementals_none', module(calls(['orderdeployelementals(2)', 'orderloadelementals(514)', 'orderrefit(512, 3)'])),
     pilot_world(), None),
    ('visual_range', module(assign('rr', [f'getvisualrange({i})' for i in (512, 513, 1, 4097, 9999, -1, 528, 0)])),
     pilot_world(current=513), None),
    ('sort_weapons', module(calls(['sortweapons(a, 1, 2)', 'sortweapons(g, -1, 0)'])), pilot_world(current=512), None),
    ('sort_weapons_not_mover', module(calls(['sortweapons(a, 1, 2)'])), pilot_world(current=4097), None),
    ('sort_weapons_none', module(calls(['sortweapons(a, 1, 2)'])), pilot_world(), None),
]
# The built-ins no key reaches, each run in place of a reachable one of its shape: (name, script, world, the
# original's built-in jumped from, the one it runs, the key, the port's preserved address or 0 with the key it
# takes the routine from).
# MC1-89's: the nine team and sensor calls on the real teams (each built-in's own cases above ran them with the
# world's defaults): rosters with parts the roster table lacks, each side's status counts and targets, the contact
# lists by every filter and sort, who is a contact, the sensors working or not, and the teams' scans.
SIDES_ROSTERS = {0: [528, 529, 530], 1: [516], 2: [512, 513, 9999, 514, 4096, 515]}
CASES += [
    ('sides_roster', module(assign('res', ['getunitmates(500, a)', 'getunitmates(501, g)', 'getunitmates(502, h)',
                                           'getunitmates(500, m)'])),
     sides_world(allies=1, rosters=SIDES_ROSTERS), None),
    ('sides_roster_no_allies', module(assign('res', ['getunitmates(502, a)', 'getunitmates(500, g)'])),
     sides_world(rosters=SIDES_ROSTERS), None),
    ('sides_status', smodule(calls([f'objectstatuscount({i}, sc)' for i in (500, 501, 502, 500)])),
     sides_world(allies=1), None),
    ('sides_status_short', module(calls(['objectstatuscount(500, c)'])), sides_world(), None),
    ('sides_targeting', module(assign('bb', [
        'isteamtargeting(500, 528, 0)', 'isteamtargeting(500, 528, 512)', 'isteamtargeting(500, 4097, 0)',
        'isteamtargeting(500, 4097, 514)', 'isteamtargeting(501, 512, 0)', 'isteamtargeting(501, 512, 528)',
        'isteamtargeting(502, 512, 0)', 'isteamtargeting(502, 7, 7)', 'isteamtargeting(503, 512, 0)'])),
     sides_world(allies=1), None),
    ('sides_targeting_gone', module(assign('bb', ['isteamtargeting(500, 528, 0)', 'isteamtargeting(501, 512, 0)'])),
     sides_world(targets={0: 528, 1: 528, 2: 528, 3: 512, 4: 512}), None),
    ('sides_enemies', module(assign('res', [f'getenemycount({i})' for i in (500, 501, 502, 512, 528, 516, 4096, 4097)])),
     sides_world(allies=1, enemies=[4, 0, 9]), None),
]
for _f, _s, _cur in ((0, 0, 512), (1, 0, 512), (0x10, 1, 512), (8, 2, 512), (0x19, 1, 529), (2, 2, 528),
                     (3, 0, 513), (0x11, 2, 514), (0x1f, 1, 528), (0, 3, 530), (9, 2, 529), (0, -1, 516)):
    CASES.append((f'sides_contacts_{_f}_{_s}_{_cur}', module(assign('res', [f'getcontacts(a, {_f}, {_s})'])),
                  sides_world(current=_cur, enemies=[6, 3, 7], sensed=[5, 2, 6]), None))
CASES += [
    ('sides_contacts_aligns', module(assign('res', ['getcontacts(a, 1, 1)'])),
     sides_world(current=512, aligns=[1, -1, -1], enemies=[5, 5, 5]), None),
    ('sides_contact_kinds', module(assign('res', [
        'selectcontact(0, 513)', 'getcontactid', 'selectcontact(0, 529)', 'getcontactid', 'selectcontact(0, 528)',
        'getcontactid', 'selectcontact(0, 4096)', 'getcontactid', 'selectcontact(0, -1)', 'getcontactid',
        'selectcontact(0, 9999)', 'getcontactid'])), sides_world(current=512), None),
    ('sides_is_contact', module(assign('res', [
        f'iscontact({part}, {how}, false)' for part in (513, 528, 4096, 4097) for how in (0, 1, 2, 3, 8, 10)])),
     sides_world(current=512), None),
    ('sides_is_contact_dead', module(assign('res', [
        f'iscontact(529, {how}, false)' for how in (0, 1, 2, 3, 8, 10)] +
        [f'iscontact(530, {how}, true)' for how in (0, 1, 2, 3, 8, 10)])), sides_world(current=514), None),
    ('sides_is_contact_clans', module(assign('res', [
        f'iscontact({part}, {how}, true)' for part in (512, 513, 529, 4096) for how in (0, 1, 9)] +
        ['getcontactid'])), sides_world(current=529), None),
    ('sides_sensors', module(assign('res', [f'getsensorsworking({i})' for i in (
        512, 513, 514, 515, 516, 528, 529, 530, 4096, 4097, -1, 9999)])), sides_world(), None),
    ('sides_sensors_asleep', module(assign('res', [f'getsensorsworking({i})' for i in (512, 514, 530)])),
     sides_world(p512_awake=0, p514_exists=0, p530_awake=1), None),
    ('sides_scan', module(assign('res', ['objectcreate(4352)', 'objectcreate(4354)'])),
     sides_world(allies=1, team_sensors={0: [530, 528], 1: [513, 512], 2: [515, 513, 512, 514]}), None),
    ('sides_scan_no_allies', module(assign('res', ['objectcreate(4352)'])),
     sides_world(team_sensors={1: [512], 2: [512, 514]}, time=bits(7.5)), None),
]

REDIRECTS = [
    ('max_armor', module(assign('res', [f'getarmorpts({i})' for i in (512, 514, 516, 4097, 9999)])), unit_world(),
     0x00633440, 0x006334e0, 0x91, 0x006334e0, 0),
    ('max_damage', module(assign('res', [f'getobjectdamage({i})' for i in (
        4097, 4098, 4101, 4104, 4105, 4106, 4107, 512, 4099, 9999)])), unit_world(),
     0x006337e0, 0x006339e0, 0x99, 0x006339e0, 0),
    ('set_br', module(calls(['setobjectdamage(512, 77)', 'setobjectdamage(-1, 5)', 'setobjectdamage(9999, 1)'])),
     unit_world(current=4097), 0x00633b70, 0x006333d0, 0x9a, 0x006333d0, 0),
    ('set_pilot_wounds', module(calls(['setobjectdamage(512, 3)', 'setobjectdamage(513, 9)',
                                       'setobjectdamage(4097, 2)', 'setobjectdamage(516, 1)',
                                       'setobjectdamage(9999, 1)'])),
     unit_world(p516_pilot=5), 0x00633b70, 0x00633670, 0x9a, 0, 0x95),
    # getsalvage's compiler skips the token after its second comma, so no script that compiles runs it right (the
    # run reads a pointer one byte off); orderattackcontact(integer, integer, integer, boolean) gives the stream its
    # run reads: two scalar variables, x and flag, for one word each (a count past 1 writes over the heap's blocks
    # after them; an array's element isn't an address it reads). One call a script, last: the carrier's statement
    # doesn't leave the stack as getsalvage's would.
] + [(f'get_salvage_{k}', HEAD + VARS + '    boolean flag;\n' + 'code\n' +
      calls(['x = 77', 'flag = true', f'orderattackcontact({part}, {n}, x, flag)']) + 'endmodule.\n',
      unit_world(), 0x00631700, 0x006347e0, 0x5c, 0, 0xa6)
     for k, (part, n) in enumerate(((4098, 1), (9999, 1), (4097, 1), (4098, 0), (512, 1)))]

# Scripts that call getsalvage by its name (MC1-68): the compiler skips the token after its second comma (any token:
# a comma, a name), so the run reads the first array's symbol pointer one byte off. The original faults reading
# through it in execVariable; the port stops the script with ABL's runtime error there (FIX (A)).
EXEC_VARIABLE = (0x0062e630, 0x0062e780)
GETSALVAGE_STOP = '(type 6) Invalid function argument'
FAULTS = [
    ('getsalvage_by_name', module(calls(['res[0] = 77', 'getsalvage(4098, 5, , a, g)', 'res[1] = 78'])), unit_world()),
    ('getsalvage_by_name_word', module(calls(['getsalvage(4097, 1, x a, g)'])), unit_world()),
    ('getsalvage_by_name_none', module(calls(['getsalvage(9999, 0, , c, h)'])), unit_world()),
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
        # Each of the original's built-ins counted as it runs: every one must have run by the end.
        self.ran = set()
        for address in REAL:
            o.uc.hook_add(UC_HOOK_CODE, lambda uc, at, size, data: self.ran.add(at), begin=address, end=address)
        self.log = []
        self.float_slot = o.alloc(4)
        self.answers, self.part_of, self.deleted = {}, {0: 0}, set()

        def entry(*values):
            self.log.append(tuple(v & M32 for v in values) + (0,) * (10 - len(values)))
        self.entry = entry

        # The objects' vtable.
        vt = self.obj_vtable = o.alloc(0x400)
        for slot in range(0, 0x400, 4):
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

        def capture_blocker(o):
            entry(0x194, a(o)['part'], o.arg(0))
            return o.ecx if a(o)['blocker'] else 0
        o.stub_import(vt + 0x194, capture_blocker, 4)

        # MC1-66's.
        def weapon_hit(o):
            shot = o.arg(0)
            attacker, master, damage, location, angle = struct.unpack('<5I', o.read(shot, 20))
            entry(0x5c, a(o)['part'], self.part_of.get(attacker, -1), master, damage, location, angle, o.arg(1))
            return 0
        o.stub_import(vt + 0x5c, weapon_hit, 8)

        def answer_float(slot, field):
            def fn(o, arg):
                entry(slot, a(o)['part'])
                return a(o)[field]
            o.u32(vt + slot, self.float_code(fn, 0))
        answer_float(0xc0, 'damage')
        answer_float(0x1b0, 'refit')
        simple(0x114, lambda x: x['building'])
        simple(0x120, lambda x: x['captureable'])
        simple(0x13c, lambda x: 0)
        # A unit's: shutDown, startUp, canPowerUp, getFireArc, relViewFacingTo (the original's slots, from the
        # decompilation of orderPowerDown 0x006a97f0, orderPowerUp 0x006a9610 and TacticalOrder::status 0x006c6b80).
        simple(0x310, lambda x: 0)
        simple(0x314, lambda x: 0)
        simple(0x334, lambda x: x['canpower'])
        answer_float(0x348, 'arc')

        def view_facing(o, arg):
            entry(0xec, a(o)['part'], *(arg(k) for k in range(3)))
            return a(o)['view']
        o.u32(vt + 0xec, self.float_code(view_facing, 12))
        simple(0x1b8, lambda x: 0)  # incrementAttackers, decrementAttackers (MechWarrior::setLastTarget's)
        simple(0x1bc, lambda x: 0)
        simple(0x140, lambda x: 0)
        simple(0x144, lambda x: x['captured'])
        for slot in (0x148, 0x178, 0x17c, 0x1a8):
            o.stub_import(vt + slot, lambda o, slot=slot: entry(slot, a(o)['part'], o.arg(0)), 4)

        def set_salvage(o):
            item = o.arg(0)
            first, second = (o.read(item, 2) if item else b'\xff\xff')
            entry(0x184, a(o)['part'], first if item else -1, second if item else -1,
                  1 if item and o.r32(item + 4) else 0)
            a(o)['salvage_head'] = item
        o.stub_import(vt + 0x184, set_salvage, 4)
        simple(0x188, lambda x: x['salvage_head'])
        simple(0x1a0, lambda x: x['cv'])

        def needs_refit(o):
            entry(L_NEEDS_REFIT, a(o)['part'], o.arg(0))
            return a(o)['need_refit']
        o.stub_import(vt + 0x2f8, needs_refit, 4)


        def add_salvage(o):
            part = self.part_of.get(o.arg(0), -1)
            entry(L_ADD_SALVAGE, part)
            return part & 3
        o.stub_function(ADD_SALVAGE, add_salvage, 4)

        def remove_salvage(o):
            part = self.part_of.get(o.arg(0), -1)
            entry(L_REMOVE_SALVAGE, part, o.arg(1))
            return (part & 3) + 4
        o.stub_function(REMOVE_SALVAGE, remove_salvage, 8)
        self.sensor_ids, self.app_ids = {}, {}
        # A tree building's appearance: setTypeId (its vtable +0x34).
        self.app_vtable = o.alloc(0x100)
        for slot in range(0, 0x100, 4):
            o.u32(self.app_vtable + slot, 0x0e0e0000 + slot)
        o.stub_import(self.app_vtable + 0x34,
                      lambda o: entry(L_SET_TYPE_ID, self.app_ids[o.ecx], o.arg(0), o.arg(1) & 0xff), 8)
        self.tactical_map = o.alloc(0x10)
        # damageobject's shots: applyDifficultyWeapon(damage, isPlayer), the damage times 0.75 for the player's side,
        # else 1.5 (test_wchunk.py's).
        factors = o.alloc(8)
        o.write(factors, struct.pack('<ff', 0.75, 1.5))
        o.write(DIFFICULTY, b'\x8b\x44\x24\x08' b'\xd9\x44\x24\x04' b'\x85\xc0' b'\x74\x07'
                b'\xd8\x0d' + struct.pack('<I', factors) + b'\xc3' +
                b'\xd8\x0d' + struct.pack('<I', factors + 4) + b'\xc3')
        # cLoadString's text: LoadStringA's stand-in (test_cloadstring.py's) on the original's side, the exe's
        # table on the port's.
        strings = string_table(self.folder)

        def load_string(o):
            sid, buf, size = o.arg(1), o.arg(2), o.arg(3)
            text = strings.get(sid & 0xffff, b'') if sid < 0x10000 else b''
            n = min(len(text), max(size - 1, 0))
            if size:
                o.write(buf, text[:n] + b'\0')
            return n
        o.stub_import(LOADSTRINGA, load_string, 16)
        if not p.probe_ag_strings(str(exe_path()).encode()):
            raise Fail('the port could not read the exe\'s strings')
        self.warrior_block = o.alloc(4 * 17)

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
        # The teams (the real ones: Team's vtable and functions run in the original, on each team's 0x818 bytes), each
        # with room for 64 roster part ids and three sensors' table; the contact manager's records and getContacts'
        # sort list (made before its first sort, as it makes one from a heap the test has none of).
        self.team_addrs = [o.alloc(TEAM_SIZE) for _ in range(3)]
        self.roster_addrs = [o.alloc(4 * 64) for _ in range(3)]
        self.sensor_tables = [o.alloc(4 * 3) for _ in range(3)]
        self.sort_node, self.sort_array = o.alloc(8), o.alloc(8 * 200)
        o.write(self.sort_array, bytes(8 * 200))
        o.u32(self.sort_node, self.sort_array)
        o.u32(self.sort_node + 4, 200)
        self.manager, self.contact_records = o.alloc(0x1c), o.alloc(0x60 * 64)
        o.write(self.manager, bytes(0x1c))
        self.pilot_addrs = [o.alloc(PILOT_SIZE) for _ in range(16)]
        self.pilots_live = False
        # The pilots' sort list (a pilot's init makes it on its first; the sensor code that uses it isn't run here: an
        # empty one, made on both sides, spares objectCache).
        o.u32(PILOT_SORT_LIST, o.alloc(8))
        self.radio_addrs = [o.alloc(0x10) for _ in range(16)]
        # _atexit (a function-local static's registration in Team::calcEscapeVector, which the orders' status reaches; the
        # runtime's startup table isn't set up here).
        o.stub_function(0x007619c8, lambda o: 0, 4)
        o.stub_function(GROUP_STATUS, lambda o: entry(L_GROUP_STATUS, self.group_of[o.ecx] // 32,
                                                      self.group_of[o.ecx] % 32, o.arg(0)), 4)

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
        self.pilot_stubs()


    def group_key(self, addr):
        return self.group_of.get(addr, -1 if addr == 0 else -2)

    def vector(self, o, k):
        """A vector_3d passed by value from stack argument k: its three words."""
        return o.arg(k), o.arg(k + 1), o.arg(k + 2)

    def pilot_stubs(self):
        """MC1-67's: the pilots', the groups', the movers', the teams' and the sensors' functions (each answering as
        tests/probe_ablgame.cpp's hooks do), the objects' getContactType and relFacingTo, Assert."""
        o, entry, vt = self.o, self.entry, self.obj_vtable
        part = lambda addr: self.part_of.get(addr, -1)  # noqa: E731
        pilot = self.pilot_index

        def a(o):
            return self.answers[o.ecx]

        def contact_type(o):
            x = a(o)
            entry(0x9c, x['part'], o.arg(0))
            o.u32(o.arg(1), x['tagged'] & M32)
            return x['ctype']
        o.stub_import(vt + 0x9c, contact_type, 8)

        def facing(o, arg):
            entry(0xe8, a(o)['part'], *(arg(k) for k in range(4)))
            return a(o)['facing']
        o.u32(vt + 0xe8, self.float_code(facing, 16))

        def assert_(o):
            if o.arg(0):
                return 0
            code = o.arg(1)
            m1, m2 = (self.text(o.arg(k)) if o.arg(k) else None for k in (2, 3))
            line = f'{code:08X} - {m1}' if m1 is not None and len(m1) < 0xf9 else ''
            if m1 is not None and m2 is not None and len(m1) + len(m2) < 0xf9:
                line += m2
            raise Stop(1, line)
        o.stub_function(ASSERT, assert_)

        # The pilots' (MC1-106: getLastTarget, setCurrentTarget, setMoveGoal, getMovePath, getAlarmTriggers,
        # radioMessage and TacticalOrder::getParamData run for real; what is left stood in for is not ported).
        def attacker_info(o):
            entry(L_ATTACKER_INFO, pilot(o.ecx), o.arg(0))
            return self.attacker_recs.get((pilot(o.ecx) - 100, o.arg(0)), 0)
        o.stub_function(ATTACKER_INFO, attacker_info, 4)

        def attackers(o):
            entry(L_ATTACKERS, pilot(o.ecx), o.arg(0), o.arg(1))
            o.u32(o.arg(0), pilot(o.ecx) + 50)
            return 1
        o.stub_function(ATTACKERS, attackers, 8)

        def order(code, pops, answer, objects=(), vector=None):
            def stub(o):
                values = []
                k = 0
                while k < pops // 4:
                    if k == vector:
                        values += self.vector(o, k)
                        k += 3
                        continue
                    values.append(part(o.arg(k)) if k in objects else o.arg(k))
                    k += 1
                entry(code, pilot(o.ecx) if code < L_GROUP_MOVE_POINT else self.group_key(o.ecx), *values)
                return answer(values) & M32
            return stub

        # The groups'.
        def point_pilot(o):
            key = self.group_key(o.ecx)
            entry(L_POINT_PILOT, key)
            k = self.world['points'].get(key, -1)
            return self.pilot_addrs[k] if k >= 0 else 0
        o.stub_function(POINT_PILOT, point_pilot, 0)
        o.stub_function(GROUP_MOVE_POINT, order(L_GROUP_MOVE_POINT, 24, lambda v: 21, vector=2), 24)
        o.stub_function(GROUP_MOVE_OBJECT, order(L_GROUP_MOVE_OBJECT, 16, lambda v: 22, objects=(2,)), 16)
        o.stub_function(GROUP_POWER_DOWN, order(L_GROUP_POWER_DOWN, 4, lambda v: 23), 4)
        o.stub_function(GROUP_POWER_UP, order(L_GROUP_POWER_UP, 4, lambda v: 24), 4)
        o.stub_function(GROUP_ATTACK, order(L_GROUP_ATTACK, 28, lambda v: 25, objects=(1,)), 28)
        o.stub_function(GROUP_WITHDRAW, order(L_GROUP_WITHDRAW, 16, lambda v: 26, vector=1), 16)

        # The movers'.
        def visual(o, arg):
            entry(L_VISUAL_RANGE, a(o)['part'])
            return a(o)['visual']
        self.jump(VISUAL_RANGE, self.float_code(visual, 0))

        def set_challenger(o):
            entry(L_SET_CHALLENGER, a(o)['part'], part(o.arg(0)))
            a(o)['challenger'] = part(o.arg(0))
        o.stub_function(SET_CHALLENGER, set_challenger, 4)

        def challenger(o):
            entry(L_CHALLENGER, a(o)['part'])
            c = a(o)['challenger']
            return self.addr_of.get(c, 0) if c else 0
        o.stub_function(CHALLENGER, challenger, 0)

        def weapons(slot, add, pops):
            def stub(o):
                entry(slot, a(o)['part'], *(o.arg(k) for k in range(pops // 4)))
                return (o.arg(1) + add) & M32
            o.stub_import(vt + slot, stub, pops)
        weapons(0x298, 1, 8)
        weapons(0x29c, 2, 8)
        weapons(0x2a0, 3, 12)

        def shots(o):
            entry(0x2a4, a(o)['part'], o.arg(0))
            return (s32(o.arg(0)) * 2 + 1) & M32
        o.stub_import(vt + 0x2a4, shots, 4)

        def optimal(o):
            entry(0x2b8, a(o)['part'], part(o.arg(0)))
            a(o)['fire1'] = a(o)['optimal']
            return 0
        o.stub_import(vt + 0x2b8, optimal, 4)

        def fire_range(o, arg):
            which = s32(arg(0))
            entry(0x2c0, a(o)['part'], arg(0))
            return a(o)['fire1'] if which == -1 else a(o)['fire2'] if which == -2 else 0
        o.u32(vt + 0x2c0, self.float_code(fire_range, 4))

        def sort_weapons(o):
            entry(0x2fc, a(o)['part'], o.arg(0), o.arg(2), o.arg(3), o.arg(4))
            return 0
        o.stub_import(vt + 0x2fc, sort_weapons, 20)

        # The real Team's getContactType (the object's vtable +0x98: the team's id, the type the world gave it).
        def contact_type_for_team(o):
            x = a(o)
            entry(0x98, x['part'], o.arg(0))
            return x['ctype']
        o.stub_import(vt + 0x98, contact_type_for_team, 4)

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
        self.patch(address, b'\xe9' + struct.pack('<i', to - (address + 5)))

    def patch(self, address, code):
        """Code written over the original's, its translated copy dropped (one already run keeps it otherwise)."""
        self.o.write(address, code)
        self.o.uc.ctl_remove_cache(address, address + len(code))

    def execute_fault(self, what, module):
        """ABLModule::execute on both sides where the original faults: where it faulted (EIP, the address) and how
        the port stopped (its kind and text)."""
        o, p = self.o, self.probe
        faults = []

        def unmapped(uc, access, address, size, value, data):
            faults.append((uc.reg_read(UC_X86_REG_EIP), address))
            return False
        hook = o.uc.hook_add(UC_HOOK_MEM_READ_UNMAPPED | UC_HOOK_MEM_WRITE_UNMAPPED, unmapped)
        try:
            self.call(ABLMODULE_EXECUTE, ecx=module, args=(0,))
            raise Fail(f'{what}: the original didn\'t fault')
        except UcError:
            pass
        finally:
            o.uc.hook_del(hook)
        result = (I32 * 1)()
        kind = p.probe_abl_execute(module, 0, result)
        buf = ctypes.create_string_buffer(0x2000)
        p.probe_abl_stop_text(buf, len(buf))
        return faults, kind, buf.value.decode('latin-1')

    def pilot_index(self, addr):
        """A pilot's pointer as the log shows it: 100 and up its index, -1 the word -1, 0 none."""
        if addr == M32:
            return -1
        return 100 + self.pilot_addrs.index(addr) if addr in self.pilot_addrs else (-2 if addr else 0)

    def put_movers(self, parts, at):
        for k, part in enumerate(parts):
            self.o.u32(at + 4 * k, self.addr_of[part])
        return len(parts)

    def set_sides(self, w):
        """The real teams on both sides: each one's roster (part ids), its sight list and sensor list (records of the
        contact manager, one for each object: where the lists name them), and its sensors (each owned by an object
        of the world); the manager and getContacts' sort list."""
        o, p = self.o, self.probe
        objects = w['objects']
        n = len(objects)
        addrs = [self.addr_of[x['part']] for x in objects]
        o.u32(CONTACT_MANAGER, self.manager)
        o.u32(self.manager + 0x14, self.contact_records)
        for i, addr in enumerate(addrs):
            o.write(self.contact_records + 0x60 * i, bytes(0x60))
            o.u32(self.contact_records + 0x60 * i + 2, addr)
        p.probe_ag_contacts((P * n)(*[self.port_of[x['part']] for x in objects]), n)
        o.u32(CONTACT_SORT_LIST, self.sort_node)
        p.probe_ag_sort_list()
        for t in range(3):
            team = self.team_addrs[t]
            roster = w['rosters'].get(t, [])
            for k, part in enumerate(roster):
                o.u32(self.roster_addrs[t] + 4 * k, part)
            o.u32(team + 0xc, len(roster))
            o.u32(team + 0x10, self.roster_addrs[t])
            sight = [(3 * k + t) % n for k in range(w['enemies'][t])]
            sensed = [(5 * k + t + 1) % n for k in range(w['sensed'][t])]
            o.write(team + 0x28, b''.join(struct.pack('<h', v) for v in sight))
            o.u32(team + 0x410, len(sight))
            o.write(team + 0x414, b''.join(struct.pack('<h', v) for v in sensed))
            o.u32(team + 0x7fc, len(sensed))
            owners = w['team_sensors'].get(t, [])
            for k, part in enumerate(owners):
                sensor = o.alloc(SENSOR_SIZE)
                o.write(sensor, bytes(SENSOR_SIZE))
                o.u32(sensor + 4, self.addr_of[part])
                o.u32(sensor + 8, team)
                o.u32(sensor + 0xc, (1, 2, 0)[t])  # (the team slot: the Inner Sphere 0, the Clans 1, the allies 2)
                o.write(sensor + 0x14, struct.pack('<f', 1.0))
                o.u32(self.sensor_tables[t] + 4 * k, sensor)
            o.u32(team + 0x804, self.sensor_tables[t])
            o.u32(team + 0x808, len(owners))
            o.u32(team + 0x80c, len(owners))
            p.probe_ag_team(t, w['aligns'][t], (I32 * max(1, len(roster)))(*roster), len(roster),
                            (I32 * max(1, len(sight)))(*sight), len(sight), (I32 * max(1, len(sensed)))(*sensed),
                            len(sensed), (P * max(1, len(owners)))(*[self.port_of[part] for part in owners]),
                            len(owners))

    def set_world(self, w):
        """The world on both sides."""
        o, p = self.o, self.probe
        self.world, self.log = w, []
        self.sensor_ids = {}  # (this world's: the port's are made anew with it)
        o.write(MOVER_LIST, bytes(4 * 256))
        o.write(MOVER_ROSTER, bytes(4 * 0xe00))
        o.u32(NUM_COMMANDERS, w['commanders'])
        o.u32(self.scenario + 0x280, w['fire_word'])
        o.u32(MPLAYER, self.mplayer if w['network'] else 0)
        o.u32(self.mplayer + 0x2e8, w['server'])
        p.probe_abl_run_server(w['server'])
        o.u32(SOUND_SYSTEM, self.sound_system if w['sound'] else 0)
        for t in range(3):
            o.write(self.team_addrs[t], bytes(TEAM_SIZE))
            o.u32(self.team_addrs[t], VT_TEAM)
            o.u32(self.team_addrs[t] + 4, w['numbers'][t])
            o.u32(self.team_addrs[t] + 8, w['aligns'][t] & M32)
        o.u32(CLAN_TEAM, self.team_addrs[0])
        o.u32(ALLIED_TEAM, self.team_addrs[1] if w['allies'] else 0)
        o.u32(IS_TEAM, self.team_addrs[2])
        o.u32(HOME_TEAM, self.team_addrs[w['home']])
        for c in range(3):
            o.write(self.commanders[c] + 0x8c, struct.pack('<4i', *w['strikes'][4 * c:4 * c + 4]))
        roster = (w['created'] + [(0, 0)] * 100)[:100]
        o.write(CREATED_ROSTER, b''.join(struct.pack('<ii', *r) for r in roster))
        o.u32(CREATOR_PART, w['creator'])
        # The frame count (radioMessage speaks only after the first) and no sound (a radio's playMessage answers at once).
        o.u32(TURN, 3)
        o.u32(USE_SOUND, 0)
        # The pilots, real on both sides, in systemHeap one at a time: the last world's let go (destroy, then the
        # block), each made again (new, init), its status set.
        if not self.pilots_live:
            # The path manager the move orders ask (real on both sides, its block in systemHeap before the pilots').
            a = self.call(PM_NEW, args=(0x2a3c,)) & M32
            self.call(PM_INIT, ecx=a)
            o.u32(PATH_MANAGER, a)
            self.path_manager = a
            self.check('the path manager\'s block', a, p.probe_mv_manager(0, None, 0, 0, 0.0, 0) & M32)
        for k, status in enumerate(w['pilots']):
            if self.pilots_live:
                self.call(PILOT_DESTROY, ecx=self.pilot_addrs[k])
                self.call(PILOT_DELETE, args=(self.pilot_addrs[k],))
                p.probe_ag_pilot_free(k)
            a = self.call(PILOT_NEW, args=(0x1e5c,)) & M32
            if a == 0:
                raise Fail('systemHeap is full')
            o.write(a, bytes(0x1e5c))
            self.call(PILOT_INIT, ecx=a)
            o.u32(a + 0x34, status)
            self.pilot_addrs[k] = a
            c = p.probe_ag_pilot_make(k, status)
            if c != a:
                raise Fail(f'pilot {k}\'s block: original {a:#x}, port {c:#x}')
        self.pilots_live = True
        ints = [w['commanders'], w['fire_word'], w['network'], w['sound'], w['allies'], w['home'], w['creator']]
        ints += w['numbers'] + w['enemies']
        p.probe_ag_world((I32 * 13)(*[s32(v) for v in ints]), s32(w['elevation']), (I32 * 12)(*w['strikes']),
                         (I32 * 200)(*[v for r in roster for v in r]))
        p.probe_ag_pilots()
        for (k, offset), value in w['pilot_words'].items():
            o.u32(self.pilot_addrs[k] + offset, value)
            p.probe_ag_pilot_field(k, offset, s32(value))
        # The scenario's pilots (from 1) and the tactical map.
        o.u32(SCENARIO, self.scenario if w['scenario'] else 0)
        o.u32(self.scenario + 0x214, len(w['warriors']))
        for i in range(17):
            k = w['warriors'][i - 1] if 0 < i <= len(w['warriors']) else -1
            o.u32(self.warrior_list + 4 * i, self.pilot_addrs[k] if k >= 0 else 0)
        p.probe_ag_scenario(w['scenario'], (I32 * max(1, len(w['warriors'])))(*w['warriors']), len(w['warriors']),
                            w['tacmap'])
        o.u32(TACTICAL_MAP, self.tactical_map if w['tacmap'] else 0)
        # The objects.
        self.addr_of, self.port_of, self.objects = {}, {}, []
        self.answers.clear()
        self.deleted.clear()
        self.part_of = {0: 0}
        for spec in w['objects']:
            x = dict(spec)
            addr = o.alloc(0x900)
            o.write(addr, bytes(0x900))
            o.u32(addr, self.obj_vtable)
            o.u32(addr + 4, x['cls'])
            o.u32(addr + 0xc, x['part'])
            o.u32(addr + 0x30, x['status'])
            o.u32(addr + 0x34, x['side'])
            if x['cls'] in (2, 3, 4, 8):
                # (a mover's sensor slot, +0x137, and its inventory's slots, whose +4 is broken: SensorSystem::enabled's;
                # the other classes keep their own fields there)
                o.write(addr + 0x137, bytes([x['sslot'] & 0xff]))
                o.u32(addr + 0x1d8, x['local'] & M32)  # localMoverId: -1 a mover another machine runs, else this one's
                # (the decompilation's offsets: numWeapons, a byte, at +0x119 (orderAttackObject 0x006a9a10); checkMapEdge
                # at +0x79c (orderWithdraw 0x006aa100, orderStatus's end); status at +0x30)
                o.write(addr + 0x119, bytes([x['nweap'] & 0xff]))
                o.u32(addr + 0x79c, x['edge'] & M32)
                slots = o.alloc(0x1c * 4)
                o.write(slots, bytes(0x1c * 4))
                for k in range(4):
                    o.u32(slots + 0x1c * k + 4, x['sbroken'] & M32)
                o.u32(addr + 0x114, slots)
            if x['mgroup'] >= 0:
                o.u32(addr + 0x188, self.group_addrs[x['mgroup']])
            x['type_addr'] = 0
            if x['typenum'] >= 0:
                x['type_addr'] = o.alloc(0x48)
                o.write(x['type_addr'], bytes(0x48))
                o.u32(x['type_addr'] + 4, x['typenum'])
                o.write(x['type_addr'] + 0x30, struct.pack('<6I', *(x[k] & M32 for k in (
                    't30', 't34', 't38', 't3c', 't40', 't44'))))
            x['salvage_head'] = 0
            if 0x200 <= x['part'] < 0x1000:
                o.u32(MOVER_ROSTER + 4 * (x['part'] - 0x200), addr)
            self.answers[addr] = x
            self.part_of[addr] = x['part']
            self.addr_of[x['part']] = addr
            self.objects.append(addr)
            port = p.probe_ag_object((I32 * len(OBJECT_INTS))(*[s32(x[k]) for k in OBJECT_INTS]),
                                     (I32 * 4)(*[s32(v) for v in x['xyz'] + [x['distance']]]))
            for part in x['sees']:
                p.probe_ag_sees(port, part)
            self.port_of[x['part']] = port
        for key, parts in w['groups'].items():
            p.probe_ag_movers(key, (P * max(1, len(parts)))(*[self.port_of[k] for k in parts]), len(parts))
        self.set_sides(w)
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
        # MC1-66's fields, once every object is made.
        for addr in self.objects:
            for offset, kind, values in self.answers[addr]['fields']:
                self.set_field(addr, offset, kind, values)
        current = self.addr_of[w['current']] if w['current'] else 0
        o.u32(CUR_OBJECT, current)
        p.probe_ag_current(self.port_of[w['current']] if w['current'] else None)
        self.set_pilots(w)

    def set_pilots(self, w):
        """MC1-67's: the pilots' vehicles, radios and targets, getAttackerInfo's records, the groups' point pilots,
        the master components, the selections and the orders' globals."""
        o, p = self.o, self.probe
        for k in range(16):
            vehicle, radio, target = w['vehicles'].get(k, 0), w['radios'].get(k, -1), w['targets'].get(k, 0)
            o.u32(self.pilot_addrs[k] + 0x64, self.addr_of[vehicle] if vehicle else 0)
            # A Radio (0x10 bytes): its pilot (+4) and whether it is on (+0xc).
            o.write(self.radio_addrs[k], struct.pack('<4I', 0, self.pilot_addrs[k], 0, 1 if radio < 0 else radio))
            o.u32(self.pilot_addrs[k] + PILOT_RADIO, self.radio_addrs[k] if radio >= 0 else 0)
            o.u32(self.pilot_addrs[k] + PILOT_TARGET, self.addr_of[target] if target else 0)
            p.probe_ag_pilot_links(k, self.port_of[vehicle] if vehicle else None, radio,
                                   self.port_of[target] if target else None)
        self.attacker_recs = {}
        for (k, attacker), time in w['attacker_times'].items():
            rec = o.alloc(8)
            o.write(rec, struct.pack('<2I', attacker & M32, time))
            self.attacker_recs[(k, attacker & M32)] = rec
            p.probe_ag_attacker(k, attacker & M32, s32(time))
        for key, k in w['points'].items():
            p.probe_ag_point(key, k)
        masters = w['masters']
        table = o.alloc(0x84 * max(1, len(masters)))
        o.write(table, bytes(0x84 * max(1, len(masters))))
        for i, r in enumerate(masters):
            o.u32(table + 0x84 * i + 0x6c, r)
        o.u32(MASTER_LIST, table if masters else 0)
        o.u32(NUM_MASTERS, len(masters))
        p.probe_ag_masters((I32 * max(1, len(masters)))(*[s32(r) for r in masters]), len(masters))
        o.u32(CUR_WARRIOR, self.pilot_addrs[w['warrior']] if w['warrior'] >= 0 else 0)
        o.u32(CUR_GROUP, self.group_addrs[w['cur_group']] if w['cur_group'] >= 0 else 0)
        o.u32(CUR_CONTACT, self.addr_of[w['contact']] if w['contact'] else 0)
        o.u32(IS_UNIT_ORDER, w['unit_order'])
        o.u32(CUR_ALARM, w['alarm'] & M32)
        o.u32(TAC_ORDER_ORIGIN, w['origin'] & M32)
        o.u32(SCENARIO_TIME, w['time'])
        p.probe_ag_selected(w['warrior'], w['cur_group'], self.port_of[w['contact']] if w['contact'] else None,
                            w['unit_order'], s32(w['alarm']), s32(w['origin']), s32(w['time']))

    def set_field(self, addr, offset, kind, values):
        """A field of an object on both sides (tests/probe_ablgame.cpp's probe_ag_field)."""
        o, p = self.o, self.probe
        x = self.answers[addr]
        port, ptr = self.port_of[x['part']], None
        put = None
        if kind == WORD:
            o.u32(addr + offset, values[0] & M32)
        elif kind == PILOTS:
            for i, k in enumerate(values):
                o.u32(addr + offset + 4 * i, M32 if k == -1 else 0 if k < 0 else self.pilot_addrs[k])
        elif kind == ARMOR:
            put = o.alloc(8 * (len(values) // 2) + 8)
            o.write(put, bytes(8 * (len(values) // 2) + 8))
            for i in range(len(values) // 2):
                o.u32(put + 8 * i, values[2 * i])
                o.write(put + 8 * i + 4, bytes([values[2 * i + 1]]))
        elif kind == BODY:
            n = len(values) // 3
            put = o.alloc(0x14 * (n + 16))
            o.write(put, bytes(0x14 * (n + 16)))  # zeros past it: the rear armor's reads (FIX (A)'s 0 on the port)
            for i in range(n):
                o.u32(put + 0x14 * i + 0xc, values[3 * i])
                o.write(put + 0x14 * i + 0x11, bytes([values[3 * i + 1], values[3 * i + 2]]))
        elif kind == TRAIN:
            put = o.alloc(0x20)
            o.write(put, bytes(0x14) + struct.pack('<2I', *values) + bytes(4))
        elif kind == BUILDING_APP:
            put, app_type = o.alloc(0x100), o.alloc(0x40)
            o.write(put, bytes(0x100))
            o.write(app_type, bytes(0x40))
            o.u32(app_type + 0x38, values[0])
            o.u32(put + 0x8c, app_type)
            o.u32(put + 0x94, values[1] & M32)
            o.u32(put + 0x40, values[2] & M32)
        elif kind == TREE_APP:
            put = o.alloc(0x100)
            o.write(put, bytes(0x100))
            o.u32(put, self.app_vtable)
            self.app_ids[put] = values[0]
        elif kind == SENSOR:
            if values[0]:  # (a real SensorSystem's bytes, its owner none: setRange sets its ranges alone)
                put = o.alloc(SENSOR_SIZE)
                o.write(put, bytes(SENSOR_SIZE))
                o.write(put + 0x14, struct.pack('<5fi', -1.0, 0, 0, 0, 0, -1))  # (as the port's starts)
                if offset == 0x128:  # (a mover's: its owner is the mover, its team index 1: enabled() reads both)
                    o.u32(put + 4, addr)
                    o.u32(put + 0x10, 1)
                self.sensor_ids[put] = values[0]
            else:
                o.u32(addr + offset, 0)
        elif kind == OBJECT:
            o.u32(addr + offset, self.addr_of[values[0]])
            ptr = self.port_of[values[0]]
        elif kind == SOMETHING:
            o.u32(addr + offset, self.tactical_map)
        elif kind == INVENTORY:
            put = o.alloc(0x1c * len(values) + 0x1c)
            o.write(put, bytes(0x1c * len(values) + 0x1c))
            for i, v in enumerate(values):
                o.write(put + 0x1c * i, bytes([v & 0xff]))
        elif kind == SALVAGE:
            head = 0
            for i in reversed(range(len(values) // 2)):
                item = o.alloc(8)
                o.write(item, bytes([values[2 * i] & 0xff, values[2 * i + 1] & 0xff, 0, 0]) + struct.pack('<I', head))
                head = item
            x['salvage_head'] = head
        if put is not None:
            o.u32(addr + offset, put)
        p.probe_ag_field(port, offset, kind, (I32 * max(1, len(values)))(*[s32(v) for v in values]), len(values),
                         ptr)

    def watches(self, x):
        """The fields compared after a run: those the case set, and those MC1-66's built-ins write."""
        out = []
        for offset, kind, values in x['fields']:
            if kind in (WORD, TRAIN, BUILDING_APP):
                out.append((offset, kind, 0))
            elif kind == PILOTS:
                out.append((offset, kind, len(values)))
            elif kind in (ARMOR, BODY):
                out.append((offset, kind, len(values) // (2 if kind == ARMOR else 3)))
        out += {0x1f: [(0xd8, WORD, 0), (0xdc, WORD, 0)], 3: [(0x8c4, WORD, 0)],
                0x10: [(0xe0, WORD, 0), (0xf0, PILOTS, 4), (0xec, NAME, 0)],
                0x1b: [(0x110, WORD, 0), (0x11c, PILOTS, 4), (0x118, NAME, 0)],
                0x1e: [(0x110, WORD, 0), (0xf4, NAME, 0)]}.get(x['cls'], [])
        if x['artillery']:
            out.append((0xac, WORD, 0))
        return out + [(0, SALVAGE, 0)]

    def watch(self, addr, offset, kind, n):
        """A field of the original's object as the probe's probe_ag_watch gives it."""
        o = self.o
        word = o.r32(addr + offset)
        if kind == WORD:
            return [s32(word)]
        if kind == PILOTS:
            return [self.pilot_index(o.r32(addr + offset + 4 * i)) for i in range(n)]
        if kind == ARMOR:
            return [s32(o.r32(word + 8 * i)) for i in range(n)]
        if kind == BODY:
            return [s32(o.r32(word + 0x14 * i + 0xc)) for i in range(n)]
        if kind == TRAIN:
            return [s32(o.r32(word + 0x18))]
        if kind == BUILDING_APP:
            return [s32(o.r32(word + 0x94)), s32(o.r32(word + 0x40))]
        if kind == SALVAGE:
            out, item = [], self.answers[addr]['salvage_head']
            while item and len(out) < 64:
                out += list(o.read(item, 2))
                item = o.r32(item + 4)
            return out
        if kind == NAME:
            return [-1] if not word else list(cstr(o, word).encode('latin-1'))[:300]
        raise Fail(f'no watch of kind {kind}')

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
        # The sensors' ranges (setsensorrange's, the real setRange on both sides): the range, the three by skill, the
        # current range, the turn.
        for put, k in self.sensor_ids.items():
            ranges = (ctypes.c_uint32 * 6)()
            if not p.probe_ag_sensor_ranges(k, ranges):
                raise Fail(f'{what}: sensor {k}: the port made none')
            want = list(struct.unpack('<6I', o.read(put + 0x14, 24)))
            if want != list(ranges):
                raise Fail(f'{what}: sensor {k}\'s ranges: original {[hex(v) for v in want]}, port '
                           f'{[hex(v) for v in ranges]}')
        # MC1-66's: the fields, the pilots' words.
        for addr in self.objects:
            x = self.answers[addr]
            if addr in self.deleted:
                continue
            for offset, kind, n in self.watches(x):
                want = self.watch(addr, offset, kind, n)
                buf = (I32 * 400)()
                k = p.probe_ag_watch(self.port_of[x['part']], offset, kind, n, buf)
                if want != list(buf[:k]):
                    raise Fail(f'{what}: object {x["part"]}\'s field +{offset:#x} (kind {kind}): original {want}, '
                               f'port {list(buf[:k])}')
        # The path manager's queue (the orders' requests: MovePathManager's pool, 0x24 bytes a record).
        requests = (I32 * (7 * 16))()
        p.probe_ag_requests(requests)
        for i in range(16):
            want = [s32(w) for w in struct.unpack_from('<7I', o.read(self.path_manager + 0x24 * i, 0x1c))]
            if want != list(requests[7 * i:7 * i + 7]):
                raise Fail(f'{what}: path request {i}: original {want}, port {list(requests[7 * i:7 * i + 7])}')
        # A unit's members the orders read and write: status (+0x30), checkMapEdge (+0x79c), numWeapons (+0x119),
        # localMoverId (+0x1d8).
        for addr in self.objects:
            x = self.answers[addr]
            if addr in self.deleted or x['cls'] not in (2, 3, 4, 8):
                continue
            members = (I32 * 4)()
            p.probe_ag_members(self.port_of[x['part']], members)
            want = [s32(o.r32(addr + 0x30)), s32(o.r32(addr + 0x79c)), o.read(addr + 0x119, 1)[0],
                    s32(o.r32(addr + 0x1d8))]
            if want != list(members):
                raise Fail(f'{what}: unit {x["part"]}: status, checkMapEdge, numWeapons, localMoverId: original '
                           f'{want}, port {list(members)}')
        # The pilots' blocks (the plain data whole, each pointer by what it names), their radios, the selections.
        block, names = (I32 * (PILOT_SIZE // 4))(), (I32 * 32)()
        offs, lens, ptrs = (I32 * 64)(), (I32 * 64)(), (I32 * 64)()
        count = p.probe_mw_layout(offs, lens, ptrs)
        runs = [(offs[i], lens[i], ptrs[i]) for i in range(count)]
        for k in range(16):
            radio = p.probe_ag_pilot_block(k, block, names)
            image = o.read(self.pilot_addrs[k], PILOT_SIZE)
            n = 0
            for off, size, is_pointer in runs:
                if is_pointer:
                    addr = struct.unpack_from('<I', image, off)[0]
                    want = 0 if not addr else -1 if addr == self.radio_addrs[k] else self.part_of.get(addr, -2)
                    if want != names[n]:
                        raise Fail(f'{what}: pilot {k}\'s pointer at +{off:#x}: original names {want}, port {names[n]}')
                    n += 1
                    continue
                mine = bytes(image[off:off + size])
                theirs = struct.pack(f'<{size // 4}i', *block[off // 4:off // 4 + size // 4]) if size % 4 == 0 and off % 4 == 0 \
                    else bytes((block[(off + i) // 4] >> (8 * ((off + i) % 4))) & 0xff for i in range(size))
                differ = [i for i in range(size) if mine[i] != theirs[i] and not residue(off + i)]
                if differ:
                    at = differ[0]
                    raise Fail(f'{what}: pilot {k}\'s +{off + at:#x}: original {mine[at]:#x}, port {theirs[at]:#x}')
            addr = o.r32(self.pilot_addrs[k] + PILOT_RADIO)
            mine = s32(o.r32(addr + 0xc)) if addr else -1
            if mine != radio:
                raise Fail(f'{what}: pilot {k}\'s radio: original {mine}, port {radio}')
        got = (I32 * 2)()
        p.probe_ag_selection(got)
        want = [self.pilot_index(o.r32(CUR_WARRIOR)), self.part_of.get(o.r32(CUR_CONTACT), -1)]
        if want != list(got):
            raise Fail(f'{what}: CurWarrior and CurContact: original {want}, port {list(got)}')
        return len(orig)


def main():
    t = Game()
    calls = 0
    try:
        cases = [c + (None,) for c in CASES] + [(name, text, w, None, r) for name, text, w, *r in REDIRECTS]
        for number, (name, text, w, want, redirect) in enumerate(cases):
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
            if redirect:
                jumped, to, key, address, from_key = redirect
                saved = t.o.read(jumped, 5)
                t.jump(jumped, to)
                if not t.probe.probe_ag_redirect(key, address, from_key):
                    raise Fail(f'{name}: the port has no routine {address:#x}')
            kind, _ = t.execute(f'{name}: the run', module)
            if redirect:
                t.patch(jumped, saved)
                t.probe.probe_ag_real()
            calls += t.compare_world(f'{name}: the run')
            got = t.last_stop if kind else None
            if (want is None) != (got is None) or (want is not None and want not in got):
                raise Fail(f'{name}: ended {STOPS[kind]} ({(got or "").strip()!r}), not {want!r}')
            if kind:
                t.after_stop()
            else:
                t.close()
        # getsalvage by its name: the original faults, the port stops; the calls into the world until then compared.
        for number, (name, text, w) in enumerate(FAULTS, len(cases)):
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
            faults, kind, stop = t.execute_fault(f'{name}: the run', module)
            if not faults or not EXEC_VARIABLE[0] <= faults[0][0] < EXEC_VARIABLE[1]:
                raise Fail(f'{name}: the original faulted at {faults}, not in execVariable')
            if kind != 1 or GETSALVAGE_STOP not in stop:
                raise Fail(f'{name}: the port {STOPS[kind]} ({stop.strip()!r}), not {GETSALVAGE_STOP!r}')
            t.check_records(f'{name}: the run')
            t.compare(f'{name}: at the stop')
            calls += t.compare_world(f'{name}: at the stop')
            t.after_stop()
        never = sorted(set(REAL) - t.ran - {HB_STOP_MUSIC})
        if never:
            raise Fail(f'the original\'s built-ins no script ran: {", ".join(map(hex, never))}')
    except Fail as e:
        finish(False, f'FAIL: {e}')
    os.chdir(t.folder.parent)
    shutil.rmtree(t.folder, ignore_errors=True)
    # The two keys no script runs right (setpilotwounds's 0x95, getsalvage's 0xa6) run in REDIRECTS' cases.
    finish(True, f'ok: {len(cases)} scripts running every one of the {len(REAL)} built-ins with keys but stopmusic '
                 f'(two in other built-ins\' places) and the {len(PRESERVED)} with none, {calls} calls into the world, '
                 f'each ending as the original does, everything compared; {len(FAULTS)} calling getsalvage by name, '
                 f'stopped where the original faults ({t.calls} calls)')


if __name__ == '__main__':
    main()
