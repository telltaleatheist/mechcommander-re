"""Mover's move goals, paths and path locks (MC1-88) against the original in Unicorn.

On test_mover.py's worlds (the teams, the commander, the real pilots, the groups and 1 to 8 movers), each world
adds the real object map with the movers on it, the overlay weights, steps at random in each pilot's own two paths
(the MovePaths its init made, in systemHeap), the pilots' goals, orders, teams and last targets, and the groups'
movers; then each step calls one of the functions on both sides and compares the movers, the pilots (the real
getMovePath and onHomeTeam run on both sides, getMovePath moving on to the next path when one is done), the heaps,
the map's cells (the lock bits) and goalMap. The long-range map is the mission's own (its .gmm read on both sides):
the pilots' routes (GlobalMap::calcPath), door points and route steps (the units' slot 0x280, Mover::calcMovePath's
door overload, also called by itself) run on it, its areas closed and doors opened at random.

The arguments are kept where the original stays inside its memory: the cells it reads or locks on the map, a
mover's own cell and its neighbors on it, the walks of calcOffsetMoveGoal (to as far past start as goal is from
it) and calcMoveGoal's 13 by 13 tiles inside it; at most ten locked steps (pathLockList's room); a pilot whenever
the original reads one (the path locks and the path searches ask the pilot for its path, or its team). The port's
guards past those are tests/test_mover_bounds.cpp's and tests/test_warrior_bounds.cpp's. docs/movers.md.
"""
import ctypes
import math
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fastfiles import s32  # noqa: E402
from objtypes import GameEnded  # noqa: E402
from original import finish  # noqa: E402
from packfiles import FILE_CLOSE, FILE_CTOR  # noqa: E402
from terrain import FILE_OPEN, GAME_MAP, Fail, bits, f32  # noqa: E402
from test_gameobj import OBJECT_MAP, close  # noqa: E402
from test_move import (CALC_MOVE_PATH, CFLTCVT_INIT, MPWU, NUM_PATHS, OM_ADD, OM_DELETE, OM_DESTROY,  # noqa: E402
                       OM_INIT, OM_NEW, OM_REMOVE, PATH_MANAGER, PM_DELETE, PM_DESTROY, PM_INIT, PM_NEW, PM_REMOVE,
                       SIGNATURES as MOVE_SIGNATURES, WEIGHT_INDEX, WEIGHT_TABLE, WUPM)
from test_mover import Movers  # noqa: E402
from test_movemap import (CELL_DISTANCE, CLEAR_BRIDGE, DEBUG_TYPE, DOOR_STATE, FINDING_ESCAPE,  # noqa: E402
                          GET_PATH_COST, GOAL_IS_DOOR, GLOBAL_MOVE_MAP, JUMP_ON_BLOCKED, MAX_HPRIME, MM_DELETE,
                          MM_DESTROY, MM_INIT, MM_NEW, MM_SIZE, MOVING, NODE, OPEN_LIST, PQ_DESTROY, RAM,
                          SIGNATURES as MM_SIGNATURES, args)
from test_globalmap import GM, GM_DELETE, GM_NEW, GM_SIZE, SIGNATURES as GM_SIGNATURES  # noqa: E402
from test_teams import BUILD_ROSTER, COMPONENT_COUNT, COMPONENTS  # noqa: E402
from sides import ALLIED_TEAM, CLAN_TEAM, IS_TEAM  # noqa: E402
from warrior import (EXECUTE, IN_COMBAT, PILOT_PATHS, PILOT_RADIO, PILOT_TEAM, PLAY_MESSAGE,  # noqa: E402
                     SIZE as PILOT_SIZE, STATUS, TAC_ORDER_QUEUE_POS, PILOT_QUEUE, PILOT_QUEUED, TAC_ORDER_QUEUE,
                     UNSET_ORDER_BYTES, unset_order_bytes)
from unicorn import UC_HOOK_CODE  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_EBX, UC_X86_REG_EIP  # noqa: E402

I32, U32, U64, F, P, S = ctypes.c_int32, ctypes.c_uint32, ctypes.c_uint64, ctypes.c_float, ctypes.c_void_p, \
    ctypes.c_char_p
PI32 = ctypes.POINTER(I32)
METERS_PER_WORLD_UNIT, METERS_PER_VERTEX = 0x007a1c20, 0x00809f2c
SIGNATURES = {
    'probe_sh_set_cell': ([I32, U32], None),
    'probe_el_set_item': ([P, I32, ctypes.c_char_p], None), 'probe_el_set_ammo_word': ([P, I32, I32], None),
    'probe_mo_path_hooks': ([], None), 'probe_mm_goal': ([P, ctypes.POINTER(F), I32], None),
    'probe_mo_path_find_map': ([P], None), 'probe_mo_sector_dim': ([I32], None),
    'probe_mo_goal_map': ([PI32], None), 'probe_mo_set_goal_map': ([PI32], None),
    'probe_mo_simple_range': ([I32], None), 'probe_mo_group_movers': ([P, I32, ctypes.POINTER(P)], None),
    'probe_mo_debug_take': ([S, S, I32], I32), 'probe_mc_list': ([], P), 'probe_gm_global': ([P], None),
}
PATH_FIND_MAP, SIMPLE_RANGE = 0x007e36f0, 7  # (SimpleMovePathRange, 0x0079482c, as the exe holds it)
MM_GLOBALS = (CLEAR_BRIDGE, JUMP_ON_BLOCKED, FINDING_ESCAPE, DEBUG_TYPE, GOAL_IS_DOOR, MAX_HPRIME)
GOAL_MAP, GOAL_CELLS = 0x007de670, 39 * 39
# The slots (as test_mover's SPEC: arguments, answer).
PATH_SPEC = {
    0x20c: ('iiiii', 'i'), 0x210: ('iiiiii', None), 0x214: ('iiiii', 'i'), 0x218: ('i', None),
    0x21c: ('ir', 'i'), 0x220: ('ii', 'i'), 0x224: ('ir', 'i'), 0x22c: ('', None), 0x238: ('', 'i'),
    0x2c0: ('i', 'f'),
}
# The long-range map's calls (MC1-72's), stood in for on the original's side as the port's hooks
# (tests/probe_warrior.cpp): GlobalMap::calcPath, getDoorWorldPos, and the vehicles' long-way step (vt 0x280).
ROUTE_STEP_PATH = 0x0068b110  # (Mover::calcMovePath's door overload, the movers' slot 0x280)
# (the searches that leave items on the open list: GlobalMap's, MoveMap's two)
SEARCHES = {0x006bfef0: 'global', 0x006c2b10: 'move', 0x006c3fb0: 'move'}
# (the long-range map's calls the pilots make, counted: GlobalMap::calcPath, getDoorWorldPos, the slot 0x280)
LONG_CALLS = {0x006bfef0: 'calcPath', 0x006bf830: 'getDoorWorldPos', 0x0068b110: 'calcMovePath 0x280'}
LONG_RANGE = 0x007dfe98  # LongRangeMovementEnabled[3]
AREA_SIZE, AREA_TYPE, AREA_CLOSED, DOOR_SIZE, DOOR_OPEN = 0x29, 8, 0x19, 0x3b, 7
STEP_SIZE = 0x30
GROUP_TRAIL_LEN = 0x007932fc  # (GroupMoveTrailLen[2]: the cells taken off, per this many in the group)
# The pilot's move orders (docs/pilots.md).
(GOAL_TYPE, GOAL_OBJECT, GOAL_LOCATION, PATH_TYPE, ORIGINAL_GOALS, GLOBAL_PATH, NUM_STEPS, CUR_STEP, MOVE_STATE_GOAL,
 WAIT_FOR_POINT, RUN) = (0xda4, 0xda8, 0xdb8, 0xe83, 0xe84, 0xea8, 0x1da8, 0x1da9, 0x1dbc, 0x1dcc, 0x1dd0)
MM_GOAL = 0x48  # (a MoveMap's goal)
# (the heights calcMoveGoal's pick reaches: the order's first way point, the goal, routeGoals[2], pathEnd; the alarm
# order's first way point, calcMovePath's -13)
PILOT_GOAL_HEIGHTS = (0x978, 0xdc0, 0xe8c, 0xe98, 0xea4, 0x708)
PILOT_VEHICLE, ORDER_ORIGIN, ORDER_CODE, ORDER_ATTACK_METHOD, ORDER_TARGET = 0x64, 0x960, 0x964, 0xa48, 0xa68
CLASSES = (4, 8, 9)  # (2's and 3's slots reach the mechs' and vehicles' own: test_refit.py; a class 4 target of code 0x10 only in a real elemental)
MAX_LOCKS = 10
# MechWarrior's functions (its core and movement) and TacticalOrder's ported subset.
MW_LOBOTOMY, MW_GET_GROUP, MW_GET_POINT, MW_ON_HOME, MW_UNDER_HOME = 0x006a1810, 0x006a2b10, 0x006a2b30, 0x006a2b50, 0x006a2b70
MW_SET_TEAM, MW_SET_VEHICLE, MW_VEHICLE_STATUS, MW_GET_VEHICLE = 0x006a2e00, 0x006a2e20, 0x006a3050, 0x006a36d0
MW_IS_JUMPING, MW_CLEAR_MOVE, MW_SET_GOAL, MW_PAUSE, MW_RESUME = 0x006a36e0, 0x006a3380, 0x006a3410, 0x006a3520, 0x006a3540
MW_RETHINK, MW_DISTANCE_LEFT, MW_GET_PATH, MW_SET_WAY_PATH = 0x006a3560, 0x006a3660, 0x006a3700, 0x006a38c0
MW_ADD_WAY_POINT, MW_SET_GLOBAL_PATH, MW_REQUEST, MW_NEXT_WAY_POINT = 0x006a3940, 0x006a39a0, 0x006a3a00, 0x006a4ce0
MW_VECTOR_OFFSET, MW_WITHDRAW, MW_BLOWN_BRIDGE = 0x006a55a0, 0x006a5840, 0x006a5b40
MW_SPEED_TYPE, MW_SPEED_VELOCITY = 0x006a84f0, 0x006a8500
TO_INIT, TO_INIT3, TO_GET_WAY_POINT, TO_SET_WAY_POINT = 0x006c54e0, 0x006c5510, 0x006c5650, 0x006c5690
TO_IS_MOVE, TO_IS_WAY_PATH, TO_COPY, TO_DESTROY = 0x006c5780, 0x006c57a0, 0x00602ea0, 0x006c7a30
MWM_INIT, MWM_DESTROY, MWM_SET, MWM_GET = 0x006ab610, 0x006ab560, 0x006ab660, 0x006ab680
# Part 2a's (MC1-98): the queue, the orders, the alarms, the target, the rank, the radio, the unit's fate.
MW_ENABLE_QUEUE, MW_PEEK_QUEUED, MW_CLEAR_QUEUE, MW_CLEAR_CUR = 0x006a25a0, 0x006a27f0, 0x006a2890, 0x006a66e0
MW_SET_GENERAL, MW_SET_ALARM_ORDER, MW_TRIGGER_ALARM, MW_HANDLE_ALARM = 0x006a6ed0, 0x006a7160, 0x006a72c0, 0x006a7310
MW_ALARM_TRIGGERS, MW_CLEAR_ALARM, MW_GET_LAST_TARGET, MW_SET_LAST_TARGET = 0x006a7410, 0x006a7440, 0x006a3180, 0x006a3240
MW_CLEAR_ATTACK, AO_INIT, MW_CALC_RANK, MW_RADIO = 0x006a3350, 0x006a2250, 0x006ab190, 0x006a2280
MW_INCAPACITATED, MW_DESTROYED, MW_WITHDRAWN = 0x006aada0, 0x006aae60, 0x006aae90
# Part 2d's (MC1-104): checkAlarms and each alarm's own handler (6 and 7 take a cause; 11, the collision alert, is
# never called by checkAlarms).
MW_CHECK_ALARMS = 0x006a7460
ALARM_HANDLERS = (0x006aace0, 0x006aad00, 0x006aad40, 0x006aad50, 0x006aad80, 0x006aad90, MW_INCAPACITATED,
                  MW_DESTROYED, MW_WITHDRAWN, 0x006aaec0, 0x006aad20, 0x006aaf20, 0x006aaf30, 0x006ab080, 0x006ab090,
                  0x006ab0c0, 0x006ab0f0)
KILL_SKILL = 0x007e36d0  # float[6], loadMoverGameSystem's (not ported): set by the test
# The brain's selection: IsUnitOrder, CurGroup, CurObject, CurObjectClass, CurWarrior, CurContact; CurAlarm.
IS_UNIT_ORDER, CUR_GROUP, CUR_OBJECT, CUR_OBJECT_CLASS, CUR_WARRIOR, CUR_CONTACT, CUR_ALARM = \
    0x007d86c0, 0x007d86c4, 0x007d86c8, 0x007d86cc, 0x007d86d0, 0x007d86d4, 0x007d86b8
ROSTER_IDS = 0x007df6c0 + 4 * 0x200  # MoverRoster's ids 0x200 to 0xfff
# Part 2b's (MC1-99): the orders and their setters, by name: (address, probe_mw_call's number).
ORDER_FUNCTIONS = {
    'setAttackTarget': (0x006a3160, 49), 'setAttackTargetPoint': (0x006aa0d0, 50),
    'closeStatusWindow': (0x006a8610, 51), 'orderWait': (0x006a8630, 52), 'orderStop': (0x006a87c0, 53),
    'orderMoveToPoint': (0x006a8830, 54), 'orderMoveToObject': (0x006a8ab0, 55),
    'orderJumpToPoint': (0x006a8d40, 56), 'orderJumpToObject': (0x006a8f80, 57),
    'orderTraversePath': (0x006a9220, 58), 'orderPatrolPath': (0x006a9420, 59), 'orderPowerUp': (0x006a9610, 60),
    'orderPowerDown': (0x006a97f0, 61), 'orderUseSpeed': (0x006a9990, 62), 'orderAttackObject': (0x006a9a10, 63),
    'orderAttackPoint': (0x006a9d90, 64), 'orderWithdraw': (0x006aa100, 65), 'orderEject': (0x006aa2e0, 66),
    'orderUseFireRange': (0x006aa450, 67), 'orderUseFireOdds': (0x006aa480, 68), 'orbit': (0x006a99e0, 69),
}
ORBIT_OBJECT, ORBIT_RANGE = 0x006a99f0, 0x006a9a00
WAY_PATH_SIZE = 0xcc
TO_NEW, TO_DELETE, TO_ASSIGN, TO_INIT_WAY_PATH, TO_ADD_WAY_POINT = 0x006c54a0, 0x006c54c0, 0x006a6b50, 0x006c55e0, 0x006c56c0
TO_SET_ID, TO_PARAM_DATA, TO_PACK, TO_UNPACK, TO_SET_GROUP_FLAG = 0x006c57e0, 0x006c5830, 0x006c59a0, 0x006c5c50, 0x006c5f60
TO_GET_GROUP, TO_RAM_TARGET, TO_JUMP_TARGET = 0x006c5fa0, 0x006c5720, 0x006c5740
TO_IS_GROUP, TO_IS_COMBAT, TO_IS_JUMP = 0x006c5750, 0x006c5760, 0x006c57c0
SKILL_WEIGHTINGS, WARRIOR_RANK_SCALE = 0x007932dc, 0x007932ec
OBJECT_CODES = (3, 5, 0x10, 0x15, 0x16, 0x17)  # (pack and unpack's object targets; 0xa an object or a place)
ALARM_FNS, ALARMS, ALARM_SIZE, ALARM_PRIORITY = 0x38c, 0xa84, 0x2c, 0xd70
ORDERS = (0x46c, 0x5a4, 0x6dc, 0x814, 0x94c)  # tacOrder[3], lastTacOrder, curTacOrder
INIT_WAY_PATH = 0x00793310
# MC1-152's: setCurTacOrder, setPlayerTacOrder, removeQueuedTacOrder, executeTacOrderQueue, runBrain, updateActions,
# the attack params' copy; the two decision trees updateActions calls (stood in for on both sides, logged 63 and 64).
MW_SET_CUR, MW_SET_PLAYER, MW_REMOVE_QUEUED, MW_EXECUTE_QUEUE = 0x006a6c70, 0x006a7010, 0x006a26f0, 0x006a28a0
MW_RUN_BRAIN, MW_UPDATE_ACTIONS, ATTACK_PARAMS_COPY = 0x006a2fd0, 0x006a7640, 0x006a8130
MW_DECIDE, MW_WEAPONS_STATUS, MW_AGGRESSIVENESS, DUH = 0x006a7690, 0x006a4d60, 0x006a2560, 0x007ab0fc
CLIENT_ASSERT = ' MechWarrior.mainDecisionTree: client! '
SCENARIO_TIME = 0x007f09c4
# Their basic blocks (a jump's target and the instruction after a conditional one), each to be reached but these.
ORDER_BLOCKS = {
    'combatDecisionTree': (
        0x6a5000, 0x6a5050, 0x6a505e, 0x6a506d, 0x6a507c, 0x6a507e, 0x6a5085, 0x6a50b5, 0x6a50d2, 0x6a50ff, 0x6a5109,
        0x6a5110, 0x6a5117, 0x6a5126, 0x6a514a, 0x6a515e, 0x6a516b, 0x6a5174, 0x6a51a8, 0x6a51b2, 0x6a51c3, 0x6a51cc,
        0x6a5200, 0x6a520a, 0x6a5218, 0x6a5222, 0x6a522b, 0x6a525f, 0x6a5269, 0x6a5276, 0x6a5284, 0x6a52b6, 0x6a52c5,
        0x6a52d1, 0x6a52d8, 0x6a52f9, 0x6a531a, 0x6a5334, 0x6a5351, 0x6a535a, 0x6a5361, 0x6a5364, 0x6a5369, 0x6a536c,
        0x6a5371, 0x6a5374, 0x6a5379, 0x6a537c, 0x6a5381, 0x6a5384, 0x6a5389, 0x6a538a, 0x6a5396, 0x6a53d1, 0x6a53e6,
        0x6a53ed, 0x6a53f5, 0x6a53fe, 0x6a5405, 0x6a540d, 0x6a5414, 0x6a541e, 0x6a5433, 0x6a543f, 0x6a5446, 0x6a5458,
        0x6a5466, 0x6a546d, 0x6a5478, 0x6a5490, 0x6a5499, 0x6a54ac, 0x6a54b2, 0x6a54c4, 0x6a54e7, 0x6a54ea, 0x6a5506,
        0x6a550d, 0x6a5514, 0x6a552a, 0x6a553c, 0x6a554b, 0x6a5562, 0x6a5585),
    'movementDecisionTree': (
        0x6a5c70, 0x6a5c8e, 0x6a5ca7, 0x6a5cbd, 0x6a5cc8, 0x6a5ce1, 0x6a5cf7, 0x6a5d02, 0x6a5d12, 0x6a5d20, 0x6a5d2f,
        0x6a5d41, 0x6a5d57, 0x6a5d6d, 0x6a5d73, 0x6a5d78, 0x6a5d7e, 0x6a5dc9, 0x6a5de0, 0x6a5df7, 0x6a5e3b, 0x6a5e48,
        0x6a5e5c, 0x6a5e5e, 0x6a5e71, 0x6a5e74, 0x6a5e85, 0x6a5e94, 0x6a5e98, 0x6a5e9d, 0x6a5ea8, 0x6a5ebf, 0x6a5ec3,
        0x6a5ece, 0x6a5ed0, 0x6a5ed4, 0x6a5ee9, 0x6a5ef2, 0x6a5f05, 0x6a5f12, 0x6a5f1c, 0x6a5f2e, 0x6a5f45, 0x6a5f65,
        0x6a5f6e, 0x6a5f77, 0x6a5f7d, 0x6a5f8c, 0x6a5f91, 0x6a5fe2, 0x6a5ff7, 0x6a6007, 0x6a6025, 0x6a6032, 0x6a6057,
        0x6a6060, 0x6a6099, 0x6a60a5, 0x6a60b4, 0x6a60bc, 0x6a60c1, 0x6a60c6, 0x6a60ca, 0x6a60e2, 0x6a60f2, 0x6a60fe,
        0x6a6101, 0x6a6143, 0x6a6154, 0x6a615f, 0x6a6167, 0x6a616f, 0x6a6187, 0x6a618f, 0x6a6196, 0x6a6197, 0x6a619c,
        0x6a619d, 0x6a61a2, 0x6a61a5, 0x6a61ab, 0x6a61ae, 0x6a61bd, 0x6a61c4, 0x6a61c7, 0x6a61d1, 0x6a61d5, 0x6a61d9,
        0x6a61dd, 0x6a61e6, 0x6a61f4, 0x6a61fe, 0x6a6208, 0x6a6213, 0x6a6224, 0x6a6259, 0x6a6263, 0x6a6267, 0x6a6269,
        0x6a6273, 0x6a627b, 0x6a6283, 0x6a628b, 0x6a6297, 0x6a629b, 0x6a62a3, 0x6a62d3, 0x6a62e0, 0x6a62e5, 0x6a62ed,
        0x6a6304, 0x6a6315, 0x6a6323, 0x6a633a, 0x6a634c, 0x6a635a, 0x6a637b, 0x6a6383, 0x6a63e4, 0x6a641d, 0x6a6451,
        0x6a6459, 0x6a6467, 0x6a6477, 0x6a647c, 0x6a6481, 0x6a6486, 0x6a649e, 0x6a64ac, 0x6a64bc, 0x6a64ce, 0x6a6520,
        0x6a6531, 0x6a653c, 0x6a6548, 0x6a6550, 0x6a656c, 0x6a6574, 0x6a657b, 0x6a657f, 0x6a6584, 0x6a658e, 0x6a6593,
        0x6a6596, 0x6a659c, 0x6a659f, 0x6a65b1, 0x6a65b8, 0x6a65bb, 0x6a65c5, 0x6a65c9, 0x6a65cd, 0x6a65d1, 0x6a65da,
        0x6a65e8, 0x6a65f2, 0x6a65fc, 0x6a6607, 0x6a664e, 0x6a6658, 0x6a665c, 0x6a6664, 0x6a666c, 0x6a6675, 0x6a6683,
        0x6a668b, 0x6a6693, 0x6a669b, 0x6a66a7, 0x6a66ab, 0x6a66b7, 0x6a66c2, 0x6a66cc),
    'setCurTacOrder': (0x6a6c70, 0x6a6eb2, 0x6a6eb8), 'setPlayerTacOrder': (0x6a7010, 0x6a7147, 0x6a714e),
    'removeQueuedTacOrder': (0x6a26f0, 0x6a2706, 0x6a2714, 0x6a2721, 0x6a272f, 0x6a2762, 0x6a276b, 0x6a278f, 0x6a279a,
                             0x6a27a9, 0x6a27b2),
    'executeTacOrderQueue': (0x6a28a0, 0x6a28b6, 0x6a28dd, 0x6a28fa, 0x6a290a), 'runBrain': (0x6a2fd0, 0x6a2fde, 0x6a2fe3),
    'updateActions': (0x6a7640, 0x6a7652, 0x6a766c, 0x6a767f, 0x6a7686), 'attack params\' copy': (0x6a8130,),
    'mainDecisionTree': (0x6a7690, 0x6a76c6, 0x6a76d0, 0x6a76da, 0x6a76e4, 0x6a76ee, 0x6a76f8, 0x6a76ff, 0x6a7709,
                         0x6a771a, 0x6a7723, 0x6a772d, 0x6a7731, 0x6a7736, 0x6a7752, 0x6a775c, 0x6a7763, 0x6a776e,
                         0x6a7779, 0x6a7783, 0x6a7796, 0x6a77a2, 0x6a77b5, 0x6a77c8, 0x6a77db, 0x6a77e6, 0x6a77f2,
                         0x6a77fb, 0x6a7823, 0x6a7830, 0x6a7843, 0x6a7849, 0x6a7852, 0x6a7859, 0x6a786b, 0x6a7878,
                         0x6a788b, 0x6a78a2, 0x6a78c4, 0x6a78cb, 0x6a78d2, 0x6a78dc, 0x6a78f1, 0x6a78ff, 0x6a7a20,
                         0x6a7a2e, 0x6a7b67, 0x6a7b75, 0x6a7b7b, 0x6a7ca1, 0x6a7cab, 0x6a7cbb, 0x6a7cc9, 0x6a7e0d,
                         0x6a7e1b, 0x6a7f37, 0x6a7f48, 0x6a7f58, 0x6a7f5d, 0x6a7f62, 0x6a7f70, 0x6a7f80, 0x6a7f82,
                         0x6a7f8d, 0x6a7f95, 0x6a7f98, 0x6a7fa4, 0x6a8022, 0x6a802f, 0x6a80f3),
    'calcWeaponsStatus': (0x6a4d60, 0x6a4d7f, 0x6a4d8b, 0x6a4d94, 0x6a4d9f, 0x6a4daa, 0x6a4de0, 0x6a4dee, 0x6a4e23,
                          0x6a4e29, 0x6a4e47, 0x6a4e52, 0x6a4e62, 0x6a4e6d, 0x6a4e80, 0x6a4e8b, 0x6a4ecb, 0x6a4edd,
                          0x6a4ef2, 0x6a4efb, 0x6a4f59, 0x6a4f64, 0x6a4f82, 0x6a4f85, 0x6a4f88, 0x6a4f98, 0x6a4fa5,
                          0x6a4fb5, 0x6a4fb7, 0x6a4fbd, 0x6a4fda, 0x6a4fe6),
    'getAggressiveness': (0x6a2560, 0x6a256d, 0x6a257c, 0x6a2593), 'getWeaponAmmoLevel': (0x68b7d0, 0x68b7e7, 0x68b7f3),
}
ORDER_NOT_REACHED = {0x6a2fe3: 'runBrain with a brain: test_abl_run.py runs the brains through it',
                     0x6a4d7f: 'a unit that can\'t fire: only an elemental in a jump (these units are plain movers)',
                     0x68b7e7: 'not a weapon: its one caller, calcWeaponsStatus, asks only the weapons'}
_DROPPED = 'a destroyed target, or a disabled one not kept: getLastTarget, just before, drops it'
_ELEMENTAL = 'a unit of class 4: these are plain movers, given class 2, 3 or 8 for the trees (test_warrior_bounds)'
ORDER_NOT_REACHED.update({a: _DROPPED for a in (0x6a51c3, 0x6a51cc, 0x6a5200, 0x6a5222, 0x6a522b, 0x6a525f)})
ORDER_NOT_REACHED[0x6a5284] = 'a unit that can\'t fire: only an elemental in a jump (these units are plain movers)'
ORDER_NOT_REACHED.update({a: _ELEMENTAL for a in (0x6a5d12, 0x6a5d20, 0x6a5d2f, 0x6a5d41, 0x6a5d57, 0x6a5d6d,
                                                  0x6a5d73, 0x6a5d78, 0x6a5d7e, 0x6a61c7, 0x6a61d1, 0x6a61d5,
                                                  0x6a61d9, 0x6a61dd, 0x6a65bb, 0x6a65c5, 0x6a65c9, 0x6a65cd,
                                                  0x6a65d1)})
ORDER_NOT_REACHED.update({0x6a5e5c: 'a bridge in no area: the original reads before the area table (FIX (A))',
                          0x6a5e71: 'a bridge in no area: the original reads before the area table (FIX (A))',
                          0x6a5e5e: 'the long-range map\'s word table: Achilles\' map has the byte table'})
MOVER_SPRITE_SPEED = 0x0065bae0  # (Mover::calcSpriteSpeed, these movers' slot 0x358)
PILOT_CALLS = ('lobotomy', 'getters', 'setTeam', 'setVehicle', 'isJumping', 'clearMoveOrders', 'setMoveGoal',
               'setMoveGoal', 'setMoveGoal', 'pause', 'resume', 'rethinkPath', 'rethinkPath', 'distanceLeft', 'getMovePath',
               'setMoveWayPath', 'addMoveWayPoint', 'setMoveGlobalPath', 'requestMovePath', 'nextWayPoint',
               'vectorOffset', 'withdraw', 'withdraw', 'withdraw', 'blownBridge', 'blownBridge', 'setMoveSpeedType',
               'setMoveSpeedVelocity', 'order', 'order', 'order', 'order', 'order', 'order', 'queue', 'queue',
               'clearCurTacOrder', 'clearCurTacOrder', 'setOrder', 'alarm', 'alarm', 'alarm', 'target', 'target',
               'target', 'rank', 'radio', 'radio', 'radio', 'fate', 'fate', 'orderNew', 'brain', 'actions', 'actions',
               'actions') + ('setOrder',) * 12 + ('queue',) * 24 + ('orders',) * 24 + \
    ('carry',) * 60 + ('alarms',) * 40 + ('decide',) * 60 + ('weaponsStatus',) * 60 + ('order',) * 8 + ('trees',) * 200


class LocationNode(ctypes.Structure):
    """The port's LocationNode (warrior.h): a point, its run flag, the next."""
    _fields_ = [('x', ctypes.c_float), ('y', ctypes.c_float), ('z', ctypes.c_float), ('runFlag', ctypes.c_int32),
                ('nextNode', ctypes.c_void_p)]


def u(v):
    return v & 0xffffffff


class MoverPaths(Movers):
    # What a test built on this one steers carry_call by: the codes drawn from, the function (execute or status), the
    # pool a target comes from (none: the movers inside the map), and whether the playMessage side step is left out.
    carry_codes = tuple(range(1, 0x15))
    carry_fn = None
    carry_pool = None
    carry_forced = False
    carry_states = (0, 1, 2, 3, 0xff)  # an order's state byte (+0x128)
    carry_nonnull = False  # (a target the original reads through: none would be a read through 0)
    extra_targets = ()

    def __init__(self):
        super().__init__()
        o, p = self.o, self.probe
        for name, (a, res) in {**MOVE_SIGNATURES, **MM_SIGNATURES, **GM_SIGNATURES, **SIGNATURES}.items():
            fn = getattr(p, name)
            fn.argtypes, fn.restype = a, res
        self.spec = {**self.spec, **PATH_SPEC}
        # The original's float formatting (updateObject's assert text) set up, as the CRT's startup does.
        self.call(CFLTCVT_INIT)
        # getPathCost (the long-range map's, an escape's goal cells): a table's answers, the areas logged.
        rng = random.Random(8801)
        self.costs, self.orig_cost_calls = [rng.choice((0, 0, -1, rng.randrange(1, 60))) for _ in range(64)], []
        o.stub_function(GET_PATH_COST, self.path_cost, 8)
        p.probe_mm_setup((I32 * 64)(*self.costs), 64)
        p.probe_mo_path_hooks()
        # The last search to leave items on the open list: GlobalMap's carry what the original's stack held after
        # their key and id (the port's zeros), left out of the heap comparison as test_globalmap.py leaves them.
        self.last_search = None
        for at, kind in SEARCHES.items():
            o.uc.hook_add(UC_HOOK_CODE, lambda uc, a, n, k: setattr(self, 'last_search', k), kind, begin=at, end=at)
        self.long_calls = {}
        self.order_reached = set()
        self.next_row_points = 0  # getGroup's point found in the next commander's row
        for blocks in ORDER_BLOCKS.values():
            for at in blocks:
                o.uc.hook_add(UC_HOOK_CODE, lambda uc, a, n, _: self.order_reached.add(a), None, begin=at, end=at)
        # A ram at a point with no target (an order the tree takes on from the queue): the original reads the target
        # through 0 at 0x6a6060; it goes on at 0x6a6099 as the port's FIX (A) does, counted.
        self.ram_at_point = 0
        # (this test's own world, not a subclass's: full range ratings, no plain class 4 target to attack)
        self.own_world = False

        def ram_at_point(uc, a, n, _):
            if uc.reg_read(UC_X86_REG_EBX) == 0:
                self.ram_at_point += 1
                uc.reg_write(UC_X86_REG_EIP, 0x6a6099)
        o.uc.hook_add(UC_HOOK_CODE, ram_at_point, None, begin=0x6a6060, end=0x6a6060)
        # (the gate check's read of an elemental's +0x8cc: never on a plain mover, past its 0x8a0 bytes)
        self.gate_plain = []

        def gate(uc, a, n, _):
            unit = uc.reg_read(UC_X86_REG_EAX)
            if not self.real_class_4(unit):
                self.gate_plain.append(unit)
        o.uc.hook_add(UC_HOOK_CODE, gate, None, begin=0x6a5d12, end=0x6a5d12)

        def count(uc, a, n, k):
            self.long_calls[k] = self.long_calls.get(k, 0) + 1
        for at, name in LONG_CALLS.items():
            o.uc.hook_add(UC_HOOK_CODE, count, name, begin=at, end=at)
        # The pilots' long routes on the real map: what each route was when its last step's path was found.
        self.routed = {}
        self.order_answers = {}
        self.carry_answers = {}  # (TacticalOrder's execute and status by code: their answers)
        self.carriers = 0  # (status asked of a class 4 target)
        self.refits = 0  # (execute with a refit partner)
        self.manager = 0
        self.move_answers = {}
        self.pilot_calls, self.bridge_answers, self.manager_runs = {}, {}, 0
        self.alarm_kinds = {}
        self.weapons_answers = {}  # (calcWeaponsStatus's answers on its own: how often each)
        self.decide_kinds = {}
        self.trees_kinds = {}  # the current order's code in the trees' rounds
        # (the orders the original makes on its stack: the queue's, an alarm's, a general one such as orderEject's)
        self.stack_orders = {MW_EXECUTE_QUEUE: 0, MW_SET_ALARM_ORDER: 0, MW_SET_GENERAL: 0}
        for at in self.stack_orders:
            o.uc.hook_add(UC_HOOK_CODE, lambda uc, a, n, k: self.stack_orders.__setitem__(k, self.stack_orders[k] + 1),
                          at, begin=at, end=at)
        self.rosters_world = None

        # The components' long ranges (weapon.range[3], +0x74), on both sides' lists (test_teams made them).
        rng = random.Random(8802)
        table, port = o.r32(COMPONENTS), p.probe_mc_list()
        for i in range(COMPONENT_COUNT):
            v = struct.pack('<f', f32(rng.choice((0.0, rng.uniform(30, 900), rng.uniform(30, 900)))))
            o.write(table + 0x84 * i + 0x74, v)
            ctypes.memmove(port + 0x84 * i + 0x74, v, 4)
        self.gm = self.height = self.width = 0  # (the map's, once loaded: main)
        self.objmap, self.fake_objmap, self.paths = 0, o.r32(OBJECT_MAP), []
        self.path_calls = {}
        self.mm = self.mm_port = self.gmm = 0
        self.answers = {}

    def path_cost(self, o):
        a, b = s32(o.arg(0)), s32(o.arg(1))
        self.orig_cost_calls += [a, b]
        return u(self.costs[(u(a) * 7 + u(b) * 13) % len(self.costs)])

    # PathFindMap and the long-range map (main makes them once, as Scenario::init does).
    def make_move_map(self, rng):
        o, p = self.o, self.probe
        H, W = self.height, self.width
        # GlobalMoveMap: the mission's long-range map, read from its .gmm on both sides as Scenario::init makes and
        # reads it (the constructor it inlines; +0x48 and +0x4c, which it leaves, 0 as the port's FIX (A)).
        g = self.call(GM_NEW, args=(GM_SIZE,)) & 0xffffffff
        c = p.probe_gm_new()
        self.check('the long-range map\'s block', hex(g), hex(p.probe_gm_block(c)))
        words = [0] * 22
        words[4] = 12
        o.write(g, struct.pack('<22I', *words))
        name = f'data\\terrain\\{self.map_name}.gmm'
        f = o.alloc(0x60)
        self.call(FILE_CTOR, ecx=f)
        a = s32(self.call(FILE_OPEN, ecx=f, args=(self.cstr(name), 1, 50)))
        if a == 0:
            a = s32(self.call(GM[1], ecx=g, args=(f,)))
            self.call(FILE_CLOSE, ecx=f)
        r = p.probe_gm(1, c, (U64 * 8)(), (ctypes.c_uint8 * 16)(), (U64 * 8)(), name.encode())
        self.check(f'{name}: GlobalMap::init', a, r)
        if a != 0:
            raise Fail(f'{name}: not read ({a})')
        self.saved_gmm, self.gmm, self.gmm_port = o.r32(GLOBAL_MOVE_MAP), g, c
        o.u32(GLOBAL_MOVE_MAP, g)
        p.probe_gm_global(c)
        self.num_areas, self.num_doors = s32(o.r32(g + 0x1c)), s32(o.r32(g + 0x20))
        self.area_table, self.door_table = o.r32(g + 0x34), o.r32(g + 0x38)
        self.real_sector = self.sector = s32(o.r32(g + 0x10))
        # each area's doors (DoorInfo: the door, its side), for the made-up steps of a route
        self.area_doors = []
        for k in range(self.num_areas):
            rec = self.area_table + k * AREA_SIZE
            n, at = struct.unpack('<b', o.read(rec + 0xc, 1))[0], o.r32(rec + 4)
            self.area_doors.append([struct.unpack('<h', o.read(at + 3 * j, 2))[0] for j in range(max(n, 0))])
        self.closed = [s32(o.r32(self.area_table + k * AREA_SIZE + AREA_CLOSED)) for k in range(self.num_areas)]
        self.opened = [s32(o.r32(self.door_table + k * DOOR_SIZE + DOOR_OPEN)) for k in range(self.num_doors)]
        # The MoveMap, as Scenario::init makes it: init(15, 15), its nodes' costs what earlier searches left.
        self.mm = self.call(MM_NEW, args=(MM_SIZE,)) & 0xffffffff
        self.mm_port = p.probe_mm_new()
        self.check('the MoveMap\'s block', self.mm, p.probe_mm_block(self.mm_port))
        ctor = [0] * 34
        ctor[16:18] = [u(-1)] * 2
        ctor[21:26] = [u(-1)] * 5
        ctor[26:29] = [0xc97423f0] * 3
        ctor[29], ctor[31] = 1, 8
        o.write(self.mm, struct.pack('<34I', *ctor))
        self.call(MM_INIT, ecx=self.mm, args=(15, 15))
        p.probe_mm(0, self.mm_port, None, args([15, 15]), (U64 * 8)(), None)
        self.seed_costs(rng)
        o.u32(PATH_FIND_MAP, self.mm)
        p.probe_mo_path_find_map(self.mm_port)
        # The path manager (calcMovePath asks it again when a door shuts; clearMoveOrders takes a pilot's request
        # out). It keeps its image in its block, compared with systemHeap.
        a = self.call(PM_NEW, args=(0x2a3c,)) & 0xffffffff
        self.call(PM_INIT, ecx=a)
        self.check('the path manager\'s block', a, u(p.probe_mv_manager(0, None, 0, 0, 0.0, 0)))
        o.u32(PATH_MANAGER, a)
        self.manager = a
        self.compare_move_map('the MoveMap made')

    def seed_costs(self, rng):
        """The nodes' costs positive, as test_movemap's seed_costs (a block's cells off the map keep them; a
        negative one makes propogateCost recurse without end on both sides: docs/pathfinding.md)."""
        o = self.o
        nodes, n = o.r32(self.mm + 0x30), s32(o.r32(self.mm + 0x18)) * s32(o.r32(self.mm + 0x1c))
        raw = bytearray(o.read(nodes, n * NODE))
        for j in range(n):
            struct.pack_into('<i', raw, j * NODE, rng.choice((rng.randrange(1, 100), 10000, 20000,
                                                              rng.randrange(1, 15000))))
        self.write_both(nodes, self.probe.probe_mo_heap_at(self.sys_port, nodes), bytes(raw))

    def set_sector(self, dim):
        """The long-range map's sector side (its word in its block on both sides, and the port's field)."""
        self.sector = dim
        self.write_both(self.gmm + 0x10, self.probe.probe_mo_heap_at(self.sys_port, self.gmm + 0x10),
                        struct.pack('<i', dim))
        self.probe.probe_mo_sector_dim(dim)

    def set_record(self, at, data):
        """A long-range map record's bytes (in systemHeap), the same on both sides."""
        self.write_both(at, self.probe.probe_mo_heap_at(self.sys_port, at), data)

    def set_flags(self, rng, closed_odds, open_odds):
        """Each area closed and each door open at random, on both sides (only the flags that change written)."""
        for k in range(self.num_areas):
            v = int(rng.random() < closed_odds)
            if v != self.closed[k]:
                self.set_record(self.area_table + k * AREA_SIZE + AREA_CLOSED, struct.pack('<i', v))
                self.closed[k] = v
        for k in range(self.num_doors if open_odds is not None else 0):
            v = int(rng.random() < open_odds)
            if v != self.opened[k]:
                self.set_record(self.door_table + k * DOOR_SIZE + DOOR_OPEN, struct.pack('<i', v))
                self.opened[k] = v

    def drop_move_map(self):
        o, p = self.o, self.probe
        self.call(MM_DESTROY, ecx=self.mm)
        self.call(MM_DELETE, args=(self.mm,))
        p.probe_mm(16, self.mm_port, None, args([]), (U64 * 8)(), None)
        p.probe_mm_delete(self.mm_port)
        ol = o.r32(OPEN_LIST)
        if ol:
            self.call(PQ_DESTROY, ecx=ol)
            o.u32(OPEN_LIST, 0)
        p.probe_mm_drop_open_list()
        self.call(PM_DESTROY, ecx=self.manager)
        self.call(PM_DELETE, args=(self.manager,))
        p.probe_mv_manager(6, None, 0, 0, 0.0, 0)
        o.u32(PATH_MANAGER, 0)
        self.manager = 0
        o.u32(PATH_FIND_MAP, 0)
        p.probe_mo_path_find_map(None)
        self.call(GM[40], ecx=self.gmm)
        self.call(GM_DELETE, args=(self.gmm,))
        p.probe_gm(40, self.gmm_port, (U64 * 8)(), (ctypes.c_uint8 * 16)(), (U64 * 8)(), None)
        p.probe_gm_delete(self.gmm_port)
        o.u32(GLOBAL_MOVE_MAP, self.saved_gmm)
        p.probe_gm_global(None)
        self.mm = self.mm_port = 0
        self.compare_move_map('the MoveMap let go')

    def set_globals(self, m, flags):
        """MovingObject (the mover), no RamObject, and the module's six flags, on both sides."""
        o = self.o
        o.u32(MOVING, m)
        o.u32(RAM, 0)
        for addr, v in zip(MM_GLOBALS, flags):
            o.u32(addr, u(v))
        self.probe.probe_mm_set_globals(self.ports[m] if m else None, None, (I32 * 6)(*flags))

    # Places.
    def cell_size(self):
        return self.mpv() / 3

    def center(self, R, C):
        """A movement cell's middle (R, C counted from the map's top left)."""
        h, cs = self.half(), self.cell_size()
        return f32((C + 0.5) * cs - h), f32(h - (R + 0.5) * cs)

    def inside(self, R, C, margin):
        """Whether movement cell (R, C)'s tile is margin tiles or more inside the map."""
        r, c = R // 3, C // 3
        return margin <= r < self.height - margin and margin <= c < self.width - margin

    def cell_of(self, x, y):
        """The movement cell under (x, y) (as worldToMapPos, away from the cells' edges)."""
        h, cs = self.half(), self.cell_size()
        return int((h - y) // cs), int((x + h) // cs)

    def area_of(self, r, c):
        """The long-range map's area of cell (r, c), as calcArea reads it (-1 none)."""
        o, g = self.o, self.gmm
        k = r * s32(o.r32(g + 0xc)) + c
        if o.r32(g + 0x2c):
            v = o.read(o.r32(g + 0x2c) + k, 1)[0]
            return -1 if v == 0xff else v
        return max(-1, struct.unpack('<h', o.read(o.r32(g + 0x30) + 2 * k, 2))[0])

    def mover_cell(self, m):
        x, y = struct.unpack('<2f', self.o.read(m + 0x18, 8))
        return self.cell_of(x, y)

    def point_near(self, rng, R, C, reach):
        """A point in a movement cell within reach cells of (R, C) (anywhere in it, not only its middle)."""
        R2, C2 = R + rng.randrange(-reach, reach + 1), C + rng.randrange(-reach, reach + 1)
        x, y = self.center(R2, C2)
        cs = self.cell_size()
        return f32(x + rng.uniform(-0.45, 0.45) * cs), f32(y + rng.uniform(-0.45, 0.45) * cs), \
            f32(rng.uniform(0, 300))

    def tile_word1(self, row, col):
        return self.o.r32(self.o.r32(self.gm) + 8 * (row * self.width + col) + 4)

    def own_cell_locked(self, m):
        rec = self.o.r32(m + 0x3c)
        row, col, cr, cc = (s32(self.o.r32(rec + k)) for k in (4, 8, 0xc, 0x10))
        return (self.tile_word1(row, col) >> (15 + cr * 3 + cc)) & 1

    def record_inside(self, m, margin):
        """The mover's objPosition record names a tile margin tiles inside the map (0 when it has none)."""
        rec = self.o.r32(m + 0x3c)
        if not rec:
            return False
        row, col = s32(self.o.r32(rec + 4)), s32(self.o.r32(rec + 8))
        return margin <= row < self.height - margin and margin <= col < self.width - margin

    # The world.
    def full_ratings(self, m):
        """Each weapon given data of NumRangeRatings (31) pairs of figures, as calcOptimalRange reads them (the
        world's blocks are 0x20 bytes or none; with none the original reads through 0, the port's FIX (A)): the same
        figures on both sides, drawn on their own (ties now and then)."""
        o, p = self.o, self.probe
        inv = o.r32(m + 0x114)
        if not inv:
            return
        other, weapons = o.read(m + 0x118, 2)
        for i in range(other, other + weapons):
            nums = [f32(self.ratings_rng.choice((0.0, 1.0, 2.0, 3.0, self.ratings_rng.uniform(1, 30)))) for _ in range(62)]
            da, dc = self.malloc(self.cache_orig, 0xf8)
            self.write_both(da, dc, struct.pack('<62f', *nums))
            o.u32(inv + 0x1c * i + 0x18, da)
            _, words = self.port_words(m)
            p.probe_mo_inventory_item(words[self.ptr_index[0x114]], i, o.read(inv + 0x1c * i, 1)[0], dc)

    def world_made(self, rng, w):
        o, p = self.o, self.probe
        self.weights(rng)
        if self.own_world and not hasattr(self, 'ratings_rng'):
            self.ratings_rng = random.Random(194)
        for m in self.mine:
            self.mover_fields(rng, m, place=True)
            if self.own_world:
                self.full_ratings(m)
        for a in self.pilots:
            self.pilot_fields(rng, a)
        self.make_object_map(rng, w)
        self.make_paths(rng, w)
        # The groups' movers (each mover's group the last that lists it).
        for g in self.groups:
            n = rng.randrange(0, min(len(self.mine), 12) + 1)
            movers = rng.sample(self.mine, n)
            o.u32(g + 8, n)
            for i, m in enumerate(movers):
                o.u32(g + 0xc + 4 * i, m)
                self.mover_set(m, ptrs=[(0x188, g, self.o2p[g])])
            p.probe_mo_group_movers(self.o2p[g], n, (P * max(n, 1))(*[self.ports[m] for m in movers]))
        self.compare_everything(f'{w}: paths made')

    def weights(self, rng):
        o, p = self.o, self.probe
        index = [rng.randrange(0, 0x2a3 - 9) for _ in range(75)]
        table = [rng.choice((0, 0, rng.randrange(-5, 3000), 20000)) for _ in range(5 * 0x2a3)]
        o.write(WEIGHT_INDEX, struct.pack('<75i', *index))
        o.write(WEIGHT_TABLE, struct.pack(f'<{len(table)}i', *table))
        mpwu, wupm = (struct.unpack('<f', o.read(a, 4))[0] for a in (MPWU, WUPM))
        p.probe_mv_world(mpwu, wupm, (I32 * 75)(*index), (I32 * len(table))(*table))

    def mover_fields(self, rng, m, place=False):
        """The fields the path functions read: its class, speed, weight class, lock radii, ranges, long-range
        weapon, pilot (and, when placed, where it stands: mostly well inside the map)."""
        o = self.o
        total = sum(o.read(m + 0x118, 3)) if o.r32(m + 0x114) else 0
        weapon = rng.randrange(total) if total and rng.random() < 0.7 else 0xff
        fields = [
            (0x4, struct.pack('<i', rng.choice(CLASSES))),
            (0x13c, struct.pack('<f', f32(rng.choice((0.0, rng.uniform(0, 300)))))),
            (0x140, bytes([weapon])),
            (0x14c, struct.pack('<f', f32(rng.uniform(0, 600)))),
            (0x178, struct.pack('<f', f32(rng.choice((0.0, rng.uniform(5, 40), rng.uniform(5, 40)))))),
            (0x7d8, struct.pack('<ii', rng.choice((1, 3, 3, 5)), rng.randrange(0, MAX_LOCKS + 1))),
            (0x888, struct.pack('<i', rng.randrange(5))),
        ]
        if place:
            if rng.random() < 0.85:
                R = rng.randrange(14 * 3, (self.height - 14) * 3)
                C = rng.randrange(14 * 3, (self.width - 14) * 3)
            else:
                R, C = rng.randrange(3, (self.height - 1) * 3), rng.randrange(3, (self.width - 1) * 3)
            x, y = self.center(R, C)
            fields.append((0x18, struct.pack('<3f', x, y, f32(rng.uniform(0, 300)))))
        ptrs = []
        if rng.random() < 0.85:
            a = rng.choice(self.pilots)
            ptrs.append((0x124, a, self.o2p[a]))
        else:
            ptrs.append((0x124, 0, 0))
        self.mover_set(m, fields, ptrs)

    def pilot_fields(self, rng, a):
        """A pilot's order, attack range and ranges, its goal and the lock flag (+0x1dc4), on both sides."""
        x, y, z = self.point_near(rng, rng.randrange(self.height * 3), rng.randrange(self.width * 3), 0)
        for off, data in (
                (0x964, struct.pack('<i', rng.choice((0x10, 0x10, 10, 0x13, 0)))),
                (0xa4c, struct.pack('<i', rng.choice((0, 1, 2, 3, -5, rng.randrange(-10, 10))))),
                (0x1e14, struct.pack('<f', f32(rng.choice((-1.0, 0.0, -5.0, rng.uniform(10, 600),
                                                           rng.uniform(10, 600)))))),
                (0x1dc4, struct.pack('<f', f32(rng.choice((-1.0, -2.0, 0.0, 5.0))))),
                (0xe83, bytes([rng.choice((0, 1, 1))])),
                (0xe90, struct.pack('<3f', x, y, z))):
            self.pilot_write(a, off, data)
        self.set_last_target(a, rng.choice(self.mine + [0, 0]))
        # its team: the home team's (onHomeTeam), another or none
        t = rng.choice((self.teams[0], self.teams[1], self.teams[2], 0))
        self.pilot_write_pointer(a, PILOT_TEAM, t, self.o2p[t] if t else None)

    def make_object_map(self, rng, w):
        o, p = self.o, self.probe
        a = self.call(OM_NEW, args=(0x10,)) & 0xffffffff
        c = p.probe_mv_objmap(0, None, 0, 0) & 0xffffffff
        self.check(f'{w}: the object map\'s block', a, c)
        self.zero_slack(self.sys_orig, a, 0x10)  # (what an earlier world's group left there: the original's vtable)
        self.call(OM_INIT, ecx=a, args=(self.gm,))
        o.u32(OBJECT_MAP, a)
        self.objmap = a
        for m in self.mine:
            R, C = self.mover_cell(m)
            if not self.inside(R, C, 1):
                continue
            self.call(OM_ADD, ecx=a, args=(m,))
            p.probe_mv_objmap(1, self.ports[m], 0, 0)
            rec = o.r32(m + 0x3c)
            _, words = self.port_words(m)
            self.pair(rec, words[1])
            self.zero_slack(self.sys_orig, rec, 0x24)

    def make_paths(self, rng, w):
        """The pilots' own two paths (init made them; the original can't go without: getMovePath asserts, then
        reads through null), their steps at random."""
        self.paths = []
        k = self.pilot_ptrs.index(PILOT_PATHS)
        for pilot in self.pilots:
            _, ptrs = self.pilot_image(pilot)
            for j in range(2):
                a, c = self.o.r32(pilot + PILOT_PATHS + 4 * j), ptrs[k + j]
                self.check(f'{w}: a pilot\'s path', a, self.probe.probe_mv_address(c))
                self.paths.append((a, c))
                self.write_path(rng, a, c)

    def write_path(self, rng, a, c):
        """A path of steps cell to cell on the map (a walk from a random cell), its current step among them."""
        n = rng.choice((0, 1, 2, 5, rng.randrange(1, 40), rng.randrange(1, 200)))
        R, C = rng.randrange(self.height * 3), rng.randrange(self.width * 3)
        steps = []
        for _ in range(200):
            steps.append(struct.pack('<4hf3fb3B', R // 3, C // 3, R % 3, C % 3, f32(rng.uniform(0, 5000)),
                                     *(f32(rng.uniform(-9000, 9000)) for _ in range(3)), rng.randrange(8),
                                     *rng.randbytes(3)))
            R = min(max(R + rng.randrange(-1, 2), 0), self.height * 3 - 1)
            C = min(max(C + rng.randrange(-1, 2), 0), self.width * 3 - 1)
        nswnp = rng.choice((n, n, rng.randrange(n + 1)))
        cur = rng.choice((0, 0, rng.randrange(max(n, 1)), max(n - 1, 0)))
        head = struct.pack('<6f4i', *(f32(rng.uniform(-9000, 9000)) for _ in range(6)), n, nswnp, cur,
                           rng.randrange(-5, 900))
        data = head + b''.join(steps) + struct.pack('<2i', 0, -1)
        self.write_both(a, c, data)

    def world_ending(self, rng, w):
        o, p = self.o, self.probe
        # (the harness stands in for removeObject, as the fake map's: the real one here, for the real map)
        stand_in = o.stubs.pop(OM_REMOVE)
        try:
            for m in self.mine:
                rec = o.r32(m + 0x3c)
                if rec:
                    self.call(OM_REMOVE, ecx=self.objmap, args=(m,))
                    p.probe_mv_objmap(3, self.ports[m], 0, 0)
                    self.unpair(rec)
        finally:
            o.stubs[OM_REMOVE] = stand_in
        self.call(OM_DESTROY, ecx=self.objmap)
        self.call(OM_DELETE, args=(self.objmap,))
        p.probe_mv_objmap(6, None, 0, 0)
        o.u32(OBJECT_MAP, self.fake_objmap)
        self.objmap = 0
        for g in self.groups:
            o.u32(g + 8, 0)
            p.probe_mo_group_movers(self.o2p[g], 0, (P * 1)())
        for m in self.mine:
            self.mover_set(m, ptrs=[(0x188, 0, 0)])
        for pilot in self.pilots:
            self.set_last_target(pilot, 0)
            # (its request out of the queue: destroy leaves it there, naming the freed pilot)
            a = self.call(PM_REMOVE, ecx=self.manager, args=(pilot,)) & 0xffffffff
            self.check(f'{w}: a pilot\'s request taken out', a,
                       u(p.probe_mv_manager(2, self.o2p[pilot], 0, 0, 0.0, 0)))
        self.paths = []
        self.compare_everything(f'{w}: paths let go')

    def unpair(self, orig):
        port = self.o2p.pop(orig, None)
        if port is not None:
            self.p2o.pop(port, None)

    # Comparing.
    def compare_memory(self, what):
        o = self.o
        saved = self.system_masks
        masks = list(saved)
        for m in self.mine:
            rec = o.r32(m + 0x3c)
            if rec:
                masks.append((rec + 0x14, 8))  # (mapCellRow and Col: what the block held until updateObject)
        # The open list's entries past its items: no search reads or writes them (test_movemap's).
        ol = o.r32(OPEN_LIST)
        if ol and o.r32(ol):
            pq, size, count = o.r32(ol), s32(o.r32(ol + 4)), s32(o.r32(ol + 8))
            if 0 <= count < size:
                masks.append((pq + 16 * (count + 1), 16 * (size - count)))
            if self.last_search == 'global':
                masks += [(pq + 16 * k + 8, 8) for k in range(size + 1)]
        self.system_masks = masks
        try:
            super().compare_memory(what)
        finally:
            self.system_masks = saved

    def compare_everything(self, what):
        super().compare_everything(what)
        o, p = self.o, self.probe
        cells = self.height * self.width
        orig, port = o.read(o.r32(self.gm), cells * 8), ctypes.string_at(p.probe_smap_cells(), cells * 8)
        if orig != port:
            k = next(i for i in range(cells * 8) if orig[i] != port[i]) // 8
            raise Fail(f'{what}: cell {k} (row {k // self.width}, column {k % self.width}): original '
                       f'{orig[k * 8:k * 8 + 8].hex()}, port {port[k * 8:k * 8 + 8].hex()}')
        a = struct.unpack(f'<{GOAL_CELLS}i', o.read(GOAL_MAP, 4 * GOAL_CELLS))
        out = (I32 * GOAL_CELLS)()
        p.probe_mo_goal_map(out)
        if list(a) != list(out):
            k = next(i for i in range(GOAL_CELLS) if a[i] != out[i])
            raise Fail(f'{what}: goalMap[{k // 39}][{k % 39}]: original {a[k]}, port {out[k]}')
        self.compare_fatals(what)
        self.compare_move_map(what)
        out = (I32 * 4)()
        p.probe_mv_globals(out)
        self.check(f'{what}: NumPathsInQueue', s32(o.r32(NUM_PATHS)), out[1])

    def compare_move_map(self, what):
        """getPathCost's calls, the pathfinder's globals and tables (the MoveMap and its nodes are in systemHeap,
        compared with it)."""
        o, p = self.o, self.probe
        n = (ctypes.c_int64 * 4096)()
        k = p.probe_mm_cost_calls(n, 4096)
        self.check(f'{what}: getPathCost\'s calls', self.orig_cost_calls, list(n[:k]))
        self.orig_cost_calls = []
        out, dist, door = (I32 * 8)(), (U32 * 104)(), (ctypes.c_uint8 * 0x400)()
        p.probe_mm_globals(out, dist, door)
        ol = o.r32(OPEN_LIST)
        orig = [s32(o.r32(a)) for a in MM_GLOBALS] + ([s32(o.r32(ol + 8)), s32(o.r32(ol + 4))] if ol else [-1, -1])
        self.check(f'{what}: the pathfinder\'s globals and the open list\'s count and size', orig, list(out))
        self.check(f'{what}: cellShiftDistance', list(struct.unpack('<104I', o.read(CELL_DISTANCE, 416))), list(dist))
        self.check(f'{what}: doorCellState', o.read(DOOR_STATE, 0x400), bytes(door))

    # The calls.
    def call_words(self, m, slot, stack, words, what):
        """A slot called on both sides: the original with stack words, the port's probe with words; (eax, out)."""
        o = self.o
        func = o.r32(o.r32(m) + slot)
        try:
            eax = o.call(func, ecx=m, stack_args=tuple(u(x) for x in stack))
        except Exception as e:
            eip = o.uc.reg_read(UC_X86_REG_EIP)
            raise Fail(f'{what}: slot {slot:#x}: the original stopped at {eip:#x}: {e}') from e
        out = (U64 * 16)()
        if not self.slot_call(self.ports[m], slot, (U64 * 16)(*[x & 0xffffffffffffffff for x in words]), out):
            raise Fail(f'{what}: the probe has no slot {slot:#x}')
        self.check(f'{what}: slot {slot:#x}\'s answer', s32(eax), s32(out[0]))
        self.path_calls[slot] = self.path_calls.get(slot, 0) + 1
        if slot in (0x280, 0x284, 0x288):
            self.answers.setdefault(slot, {}).setdefault(s32(eax), 0)
            self.answers[slot][s32(eax)] += 1
        return eax, out

    def fatal_call(self, m, slot, args, what):
        """A call whose bad radius is a Fatal (the original's call ends there; the port's reports it and answers
        0): the same report on both sides, before anything is touched."""
        o = self.o
        try:
            o.call(o.r32(o.r32(m) + slot), ecx=m, stack_args=tuple(u(x) for x in args))
        except GameEnded:
            pass
        else:
            raise Fail(f'{what}: slot {slot:#x}{tuple(args)}: the original went on past a bad radius')
        out = (U64 * 16)()
        self.slot_call(self.ports[m], slot, (U64 * 16)(*[x & 0xffffffffffffffff for x in args]), out)
        self.check(f'{what}: slot {slot:#x}\'s answer', 0, s32(out[0]))
        self.compare_fatals(what)

    def compare_vector(self, what, at, out, first):
        a = struct.unpack('<3f', self.o.read(at, 12))
        c = [struct.unpack('<f', struct.pack('<I', out[first + k] & 0xffffffff))[0] for k in range(3)]
        if not all(close(x, y, 1e-4) for x, y in zip(a, c)):
            raise Fail(f'{what}: original {a}, port {tuple(c)}')

    def offset_goal(self, m, start, goal, what):
        o = self.o
        res = o.alloc(12)
        init = tuple(f32(v) for v in (1.5, -2.5, 3.5))
        o.write(res, struct.pack('<3f', *init))
        words = [bits(v) for v in start + goal + init]
        _, out = self.call_words(m, 0x278, [bits(v) for v in start + goal] + [res], words, what)
        self.compare_vector(f'{what}: its result', res, out, 1)

    def move_goal(self, rng, m, target, goal, params, what):
        o = self.o
        res = o.alloc(12)
        init = tuple(f32(rng.uniform(-9000, 9000)) for _ in range(3))
        o.write(res, struct.pack('<3f', *init))
        ints = [rng.randrange(-5, 50) for _ in range(4)]
        stack = [target] + [bits(v) for v in goal] + ints + [res, params]
        words = [self.ports[target] if target else 0] + [bits(v) for v in goal] + ints + \
            [bits(v) for v in init] + [params]
        _, out = self.call_words(m, 0x27c, stack, words, what)
        self.compare_vector(f'{what}: its result', res, out, 1)

    def path_block(self, rng, short):
        """A start tile and the block setUp searches from it: the 15 by 15 tiles around it (from the map's top
        and left edges at most), or its sector of the long-range map. The block on the map: off its bottom or right
        the original reads the cells past the map's (the port's empty ones, FIX (A))."""
        H, W = self.height, self.width
        if short:
            row, col = rng.randrange(H - SIMPLE_RANGE), rng.randrange(W - SIMPLE_RANGE)
            side = 2 * SIMPLE_RANGE + 1
            return row, col, max(row - SIMPLE_RANGE, 0), max(col - SIMPLE_RANGE, 0), side
        d = self.sector
        row, col = rng.randrange(H // d * d), rng.randrange(W // d * d)
        return row, col, row // d * d, col // d * d, d

    def path_call(self, rng, m, escape, what):
        """calcMovePath (0x284) or calcEscapePath (0x288) into one of the paths, start and goal in the block."""
        o = self.o
        kind = 1 if escape else rng.choice((1, 1, 0, 2))
        if kind != 1 and rng.random() < 0.3:
            self.set_sector(rng.choice((10, 12)))
        row, col, ul_r, ul_c, side = self.path_block(rng, kind == 1)
        start = self.point_near(rng, row * 3 + rng.randrange(3), col * 3 + rng.randrange(3), 0)
        if rng.random() < 0.1:
            goal = start
        else:
            goal = self.point_near(rng, ul_r * 3 + rng.randrange(side * 3), ul_c * 3 + rng.randrange(side * 3), 0)
        a, c = rng.choice(self.paths)
        params = rng.choice((0, 0, 0x40, 0x80, 0xc0, rng.randrange(1 << 32)))
        self.set_globals(m, [rng.randrange(2), rng.choice((0, 0, 1)), 0, rng.randrange(-3, 40), 0,
                             rng.choice((1000, 500, rng.randrange(-5, 3000)))])
        cell = [rng.randrange(-5, 50), rng.randrange(-5, 50)]
        at = o.alloc(8)
        o.write(at, struct.pack('<2i', *cell))
        if not escape:
            stack = [a, kind] + [bits(v) for v in start + goal] + [at, params]
            words = [c, kind] + [bits(v) for v in start + goal] + cell + [params]
            _, out = self.call_words(m, 0x284, stack, words, what)
            first = 1
        else:
            esc = o.alloc(12)
            init = tuple(f32(rng.uniform(-9000, 9000)) for _ in range(3))
            o.write(esc, struct.pack('<3f', *init))
            stack = [a] + [bits(v) for v in start + goal] + [at, params, esc]
            words = [c] + [bits(v) for v in start + goal] + cell + [params] + [bits(v) for v in init]
            _, out = self.call_words(m, 0x288, stack, words, what)
            self.compare_vector(f'{what}: the escape\'s goal', esc, out, 1)
            first = 4
        self.check(f'{what}: the goal cell', list(struct.unpack('<2i', o.read(at, 8))),
                   [s32(out[first] & 0xffffffff), s32(out[first + 1] & 0xffffffff)])

    def route_step(self, rng, m, what):
        """Mover::calcMovePath's door overload (slot 0x280, a long route's step) into one of the paths: an area of
        the map with doors, one of them, start in the area's sector, the way point near; the goal and goal cell it
        writes compared."""
        o = self.o
        if self.sector != self.real_sector:
            self.set_sector(self.real_sector)
        area = rng.choice([k for k in range(self.num_areas) if self.area_doors[k]])
        door = rng.choice(self.area_doors[area])
        sr, sc = struct.unpack('<2h', o.read(self.area_table + area * AREA_SIZE, 4))
        d = self.sector
        R, C = sr * d * 3 + rng.randrange(d * 3), sc * d * 3 + rng.randrange(d * 3)
        start = self.point_near(rng, R, C, 0)
        r = rng.choice((0, 3, 15))
        way = self.point_near(rng, min(max(R, r), self.height * 3 - 1 - r), min(max(C, r), self.width * 3 - 1 - r), r)
        a, c = rng.choice(self.paths)
        params = rng.choice((0, 0, 0x40, 0x80, 0xc0, rng.randrange(1 << 32)))
        self.set_globals(m, [rng.randrange(2), rng.choice((0, 0, 1)), 0, rng.randrange(-3, 40), 0,
                             rng.choice((1000, 500, rng.randrange(-5, 3000)))])
        cell = [rng.randrange(-5, 50), rng.randrange(-5, 50)]
        at = o.alloc(8)
        o.write(at, struct.pack('<2i', *cell))
        res = o.alloc(12)
        init = tuple(f32(rng.uniform(-9000, 9000)) for _ in range(3))
        o.write(res, struct.pack('<3f', *init))
        stack = [a] + [bits(v) for v in start] + [area, door] + [bits(v) for v in way] + [res, at, params]
        words = [c] + [bits(v) for v in start] + [area, door] + [bits(v) for v in way] + \
            [bits(v) for v in init] + cell + [params]
        _, out = self.call_words(m, 0x280, stack, words, f'{what} (area {area}, door {door})')
        self.compare_vector(f'{what}: the goal', res, out, 1)
        self.check(f'{what}: the goal cell', list(struct.unpack('<2i', o.read(at, 8))),
                   [s32(out[4] & 0xffffffff), s32(out[5] & 0xffffffff)])

    def pilot_path(self, rng, m, pilot, what):
        """MechWarrior::calcMovePath for m's pilot, set to drive m: its goal (none, a place near or far, a mover by
        part id, an id no mover has), a fresh path or the next step of a long route, an escape; the long-range
        map's areas closed and doors open at random, the same on both sides; its routes, door points and the steps'
        paths (the unit's slot 0x280) its own. The next step of a route is only of one an earlier call made and
        left as it was. What it calls is kept inside the original's memory: m 13 tiles in (calcMoveGoal's walks; 20
        for a goal 8 to 12 tiles off), its own cell and a rammed mover's on the map, an escape's goal in m's window
        and its path the first."""
        o, p = self.o, self.probe
        H, W = self.height, self.width
        R, C = self.mover_cell(m)
        if not self.record_inside(m, 1) or not self.inside(R, C, 13):
            return False
        if o.r32(o.r32(m) + 0x280) != ROUTE_STEP_PATH:
            raise Fail(f'{what}: the mover\'s slot 0x280 is {o.r32(o.r32(m) + 0x280):#x}')
        far_ok = self.inside(R, C, 20)
        # The pilot drives m, on a team (the original reads its id), m's last good place where it stands.
        self.pilot_write_pointer(pilot, PILOT_VEHICLE, m, self.ports[m])
        self.mover_set(m, fields=[(0x7b0, o.read(m + 0x18, 12))])
        t = rng.choice(self.teams)
        self.pilot_write_pointer(pilot, PILOT_TEAM, t, self.o2p[t])
        lr = [rng.choice((0, 1, 1)) for _ in range(3)]
        o.write(LONG_RANGE, struct.pack('<3i', *lr))
        p.probe_mw_long_range((I32 * 3)(*lr))
        if self.sector != self.real_sector:
            self.set_sector(self.real_sector)  # (path_call's made-up sides)
        self.set_flags(rng, 0.15, 0.8)
        # Its order: rams (the target's cells locked out too: a piloted mover on the map) or not; its origin.
        ram = rng.choice([x for x in self.mine if o.r32(x + 0x124) and self.record_inside(x, 1)] + [0, 0])
        self.pilot_write(pilot, ORDER_ATTACK_METHOD, struct.pack('<i', rng.choice((2, 2, 0, 1))))
        self.pilot_write(pilot, ORDER_ORIGIN, struct.pack('<i', rng.choice((0, 0, 1))))
        self.pilot_write_pointer(pilot, ORDER_TARGET, ram, self.ports[ram] if ram else None)
        self.mover_set(m, fields=[(0x1d8, struct.pack('<i', rng.choice((-1, 0, 3))))])
        # (the next step when a route of the last call is still there, mostly; else a fresh path for 'next')
        routed = self.routed.get(pilot) == self.route_state(pilot)
        mode = 'next' if routed and rng.random() < 0.6 else \
            rng.choice(('fresh', 'fresh', 'fresh', 'fresh', 'next', 'next', 'escape', 'none', 'nowhere'))
        if mode == 'next' and not routed:
            mode = 'fresh'
        params = 0
        for bit in (1, 8, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400, 0x800, 0x1000):
            if rng.random() < 0.15:
                params |= bit
        # The goal.
        goal_type, goal_object = 0, 0
        # (0x200 with no object goes to the first original goal: near too)
        self.pilot_write(pilot, ORIGINAL_GOALS,
                         struct.pack('<3f', *self.point_near(rng, R, C, 21 if mode == 'escape' else 15)))
        if mode == 'escape':
            goal = self.point_near(rng, R, C, rng.choice((0, 3, 21)))
        elif not far_ok or rng.random() < 0.5:
            goal = self.point_near(rng, R, C, rng.choice((0, 3, 15)))
        else:
            dr, dc = rng.randrange(24, 37) * rng.choice((-1, 1)), rng.randrange(-36, 37)
            if rng.random() < 0.5:
                dr, dc = dc, dr
            goal = self.point_near(rng, R + dr, C + dc, 0)
        if mode == 'nowhere':
            goal = (f32(-999999.0),) * 3
        if mode == 'none':
            goal_type = -1
        elif mode != 'escape' and rng.random() < 0.35:
            # a mover by its part id (its tile cleared; scoring reads its pilot): the goal its place with 0x200
            near = [x for x in self.mine if x != m and o.r32(x + 0x124) and self.record_inside(x, 1)
                    and abs(self.mover_cell(x)[0] - R) <= 15 and abs(self.mover_cell(x)[1] - C) <= 15]
            if near and rng.random() < 0.9:
                tgt = rng.choice(near)
                free = [i for i in range(0x200, 0x1000) if i not in self.ids]
                goal_type = rng.choice(free)
                self.ids.add(goal_type)
                self.vcall(tgt, 0x3c, [goal_type], what)
                if rng.random() < 0.5:
                    goal_object = tgt
            else:
                goal_type = rng.randrange(1, 0x200)  # (no such mover: -2)
        self.pilot_write(pilot, GOAL_TYPE, struct.pack('<i', goal_type))
        self.pilot_write_pointer(pilot, GOAL_OBJECT, goal_object, self.ports[goal_object] if goal_object else None)
        self.pilot_write(pilot, GOAL_LOCATION, struct.pack('<3f', *goal))
        # The path: a fresh one, or the next step of a long route.
        path0 = o.r32(pilot + PILOT_PATHS)
        if mode == 'escape':
            params |= 0x2000
            if not params & 0x300 and o.r32(path0 + 0x1c):
                params |= 0x100  # (an escape goes in the first path: the original asserts)
            self.pilot_write(pilot, PATH_TYPE, b'\0')
        elif mode == 'next':
            params &= ~0x300  # (the route's next step, as when the unit reaches the last one's door)
        else:
            self.pilot_write(pilot, PATH_TYPE, bytes([rng.choice((0, 0, 0, 0, 1))]))
        self.pilot_write(pilot, MOVE_STATE_GOAL, struct.pack('<i', rng.randrange(0, 7)))
        self.pilot_write(pilot, WAIT_FOR_POINT, struct.pack('<f', f32(rng.choice((-1.0, -1.0, 0.0, 3.0)))))
        sel = rng.choice((0, 0, -1, 1, 3, 7, 12, 30))
        init = rng.randrange(-1, 3)
        while True:
            self.set_globals(0, [rng.randrange(2), rng.choice((0, 0, 1)), 0, rng.randrange(-3, 40), 0,
                                 rng.choice((1000, 500, rng.randrange(-5, 3000)))])
            self.asserts.clear()
            try:
                a = self.call(CALC_MOVE_PATH, ecx=pilot, args=(u(sel), params, u(init)))
            except GameEnded as e:
                raise Fail(f'{what}: calcMovePath({sel}, {params:#x}, {init}) ended the original\'s game: {e}') from e
            except Exception as e:
                eip = o.uc.reg_read(UC_X86_REG_EIP)
                raise Fail(f'{what}: calcMovePath({sel}, {params:#x}, {init}): the original stopped at {eip:#x}: '
                           f'{e}') from e
            if self.asserts:
                raise Fail(f'{what}: calcMovePath({sel}, {params:#x}, {init}): the original asserted {self.asserts}')
            out = (U64 * 4)()
            p.probe_mw_call(self.o2p[pilot], 23, (U64 * 8)(u(sel), params, u(init)), out)
            self.check(f'{what}: calcMovePath({sel}, {params:#x}, {init}) ({mode})', s32(a), s32(out[0]))
            if s32(a) == -13:
                # The alarm order's fields init leaves unset: the original's stack's old bytes (FIX (A): the port's
                # zeros), carried over to the port's.
                alarm = pilot + ORDERS[2]
                for at, n in ((0x30, 0xa8), (0xd9, 0xf), (0x12a, 2), (0x130, 8)):
                    self.pilot_write(pilot, ORDERS[2] + at, o.read(alarm + at, n))
            self.sync_goals(pilot, what)
            state = self.route_state(pilot)
            if state[0] == 2 and state[2] + 1 < state[1]:
                self.routed[pilot] = state
            else:
                self.routed.pop(pilot, None)
            key = (mode, s32(a))
            self.move_answers[key] = self.move_answers.get(key, 0) + 1
            if not (state[0] == 2 and state[2] + 1 < state[1]) or rng.random() >= 0.7:
                break
            # The unit at the step's door: the route's next step, at once (other steps would change the route).
            self.compare_everything(f'{what} ({mode})')
            mode, params = 'next', params & ~0x300
        return True

    def route_state(self, pilot):
        """The pilot's long route as calcMovePath reads it: its kind, count and step, its goals, its steps."""
        o = self.o
        n = o.read(pilot + NUM_STEPS, 2)
        return o.read(pilot + PATH_TYPE, 1) + n + o.read(pilot + ORIGINAL_GOALS, 36) + \
            o.read(pilot + GLOBAL_PATH, STEP_SIZE * min(n[0], 0x50))

    def mw(self, pilot, fn, a=()):
        """The port's pilot function fn (probe_mw_call) with a's words: its out words."""
        out = (U64 * 4)()
        self.probe.probe_mw_call(self.o2p[pilot], fn, (U64 * 12)(*[x & 0xffffffffffffffff for x in a]), out)
        return out

    def port_vector(self, out, first=1):
        return tuple(struct.unpack('<f', struct.pack('<I', out[first + k] & 0xffffffff))[0] for k in range(3))

    def pilot_call(self, rng, m, pilot, what):
        """One of the pilot's other functions (its core, its movement, its tactical orders), on both sides, m its
        vehicle: the answers compared here, the pilot and the heap by the step's compare_everything. What each
        reads is kept inside the original's memory (the FIX (A) cases are test_warrior_bounds')."""
        o, p = self.o, self.probe
        H, W = self.height, self.width
        c = self.o2p[pilot]
        self.pilot_write_pointer(pilot, PILOT_VEHICLE, m, self.ports[m])
        fn = rng.choice(PILOT_CALLS)
        w = f'{what}: {fn}'
        path0 = o.r32(pilot + PILOT_PATHS)
        if fn == 'lobotomy':
            if o.r32(pilot + 0x388):
                return  # (a brain: part 3's)
            self.pilot_write(pilot, 0x38c, rng.randbytes(0x44))
            self.call(MW_LOBOTOMY, ecx=pilot)
            self.mw(pilot, 0)
        elif fn == 'getters':
            if rng.random() < 0.3:
                self.pilot_write_pointer(pilot, PILOT_VEHICLE, 0, None)  # (no vehicle: each answers none)
            for addr, k, ptr in ((MW_GET_GROUP, 4, True), (MW_GET_POINT, 5, True), (MW_ON_HOME, 6, False),
                                 (MW_UNDER_HOME, 7, False), (MW_VEHICLE_STATUS, 10, False),
                                 (MW_GET_VEHICLE, 29, True)):
                a = self.call(addr, ecx=pilot) & 0xffffffff
                out = self.mw(pilot, k)
                self.check(f'{w} {addr:#x}', a, self.pilot_pointer(out[0]) if ptr else out[0] & 0xffffffff)
            self.pilot_write_pointer(pilot, PILOT_VEHICLE, m, self.ports[m])
        elif fn == 'setTeam':
            t = rng.choice(self.teams)  # (never none: test_warrior_bounds')
            self.call(MW_SET_TEAM, ecx=pilot, args=(t,))
            self.mw(pilot, 8, (self.o2p[t],))
        elif fn == 'setVehicle':
            # (another of the movers, then back to m: the rest of the world's steps go on with m's)
            x = rng.choice(self.mine)
            if s32(o.r32(x + 4)) not in (2, 3, 4, 8):
                return  # (not a mover: Fatal, the bounds test's)
            self.pilot_write_pointer(pilot, PILOT_VEHICLE, 0, None)
            self.call(MW_SET_VEHICLE, ecx=pilot, args=(x,))
            self.mw(pilot, 9, (self.ports[x],))
            self.compare_pilot(pilot, w)
            self.pilot_write_pointer(pilot, PILOT_VEHICLE, m, self.ports[m])
        elif fn == 'isJumping':
            at = o.alloc(12) if rng.random() < 0.5 else 0
            init = tuple(f32(rng.uniform(-50, 50)) for _ in range(3))
            if at:
                o.write(at, struct.pack('<3f', *init))
            a = self.call(MW_IS_JUMPING, ecx=pilot, args=(at,))
            out = self.mw(pilot, 11, [bits(v) for v in init] + [1 if at else 0])
            self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
            if at:
                self.compare_vector(f'{w}: the jump goal', at, out, 1)
        elif fn == 'clearMoveOrders':
            self.call(MW_CLEAR_MOVE, ecx=pilot)
            self.mw(pilot, 12)
        elif fn == 'setMoveGoal':
            R, C = self.mover_cell(m)
            reach = rng.choice((0, 3, 12))
            if not self.inside(R, C, reach + 1):
                return
            x, y, z = self.point_near(rng, R, C, reach)
            if rng.random() < 0.4:
                # (under -10, or NaN (one x87 flag read), put on the ground)
                z = f32(rng.choice((-11.0, -500.0, -10.0, -10.25, -10.25, float('nan'))))
            kind = rng.random()
            obj = 0
            if kind < 0.25:
                gtype = -1
            elif kind < 0.55:
                gtype = 0
            else:
                gtype = rng.choice(sorted(self.ids) + [rng.randrange(1, 0x200)]) if self.ids else 0x1ff
                if rng.random() < 0.3:
                    obj = rng.choice(self.mine)
            loc = o.alloc(12) if gtype != -1 or rng.random() < 0.5 else 0
            if loc:
                o.write(loc, struct.pack('<3f', x, y, z))
            a = self.call(MW_SET_GOAL, ecx=pilot, args=(u(gtype), loc, obj))
            out = self.mw(pilot, 13, (u(gtype), bits(x), bits(y), bits(z), self.ports[obj] if obj else 0,
                                      1 if loc else 0))
            self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
        elif fn in ('pause', 'resume'):
            self.call(MW_PAUSE if fn == 'pause' else MW_RESUME, ecx=pilot)
            self.mw(pilot, 14 if fn == 'pause' else 15)
        elif fn == 'rethinkPath':
            # its route (a short path, a long route, none), its order and selection, a queued order or none
            ptype = rng.choice((0, 1, 1, 2, 2))
            self.pilot_write(pilot, PATH_TYPE, bytes([ptype]))
            if ptype == 2:
                n = rng.randrange(1, 6)
                self.pilot_write(pilot, NUM_STEPS, bytes([n, rng.randrange(n)]))
                if path0:
                    gs = rng.choice((n - 1, rng.randrange(-1, n + 1)))
                    self.write_both(path0 + 0x160c, dict(self.paths)[path0] + 0x160c, struct.pack('<i', gs))
            self.pilot_write(pilot, ORDER_CODE, struct.pack('<i', rng.choice((2, 2, 3, 4, 0, 0x13))))
            self.pilot_write(pilot, 0xa70, struct.pack('<i', rng.randrange(-1, 4)))
            self.queue_order(rng, pilot)
            if not path0:
                return
            self.call(MW_RETHINK, ecx=pilot, args=(rng.randrange(4),))
            self.mw(pilot, 16, (0,))
        elif fn == 'distanceLeft':
            if not path0:
                return
            if rng.random() < 0.6:
                # (a path with steps on a long route, its step on the route or a step past it)
                host = dict(self.paths)[path0]
                if s32(o.r32(path0 + 0x1c)) <= 0:
                    self.write_path(rng, path0, host)
                n = rng.randrange(1, 8)
                self.pilot_write(pilot, GLOBAL_PATH, self.route_steps(rng, n))
                self.pilot_write(pilot, PATH_TYPE, b'\2')
                self.pilot_write(pilot, NUM_STEPS, bytes([n, rng.randrange(n)]))
                gs = rng.choice((rng.randrange(n), rng.randrange(n), -1, n))
                self.write_both(path0 + 0x160c, host + 0x160c, struct.pack('<i', gs))
            if o.read(pilot + PATH_TYPE, 1)[0] == 2 and not 0 <= s32(o.r32(path0 + 0x160c)) < 0x50:
                return  # (a step outside the route: the bounds test's)
            self.call(MW_DISTANCE_LEFT, ecx=pilot)
            a = float(o.st0())
            out = self.mw(pilot, 17)
            c_ = struct.unpack('<f', struct.pack('<I', out[0] & 0xffffffff))[0]
            if not close(a, c_, 1e-4):
                raise Fail(f'{w}: original {a!r}, port {c_!r}')
        elif fn == 'getMovePath':
            a = self.call(MW_GET_PATH, ecx=pilot) & 0xffffffff
            out = self.mw(pilot, 18)
            self.check(w, a, self.pilot_pointer(out[0]))
        elif fn == 'setMoveWayPath':
            self.set_init_way_path(rng.choice((0, 1, 1)))
            patrol = rng.choice((0, 1, 5))
            if rng.random() < 0.2:
                self.call(MW_SET_WAY_PATH, ecx=pilot, args=(0, patrol))
                self.mw(pilot, 19, (0, patrol))
            else:
                n = rng.randrange(0, 16)
                R, C = self.mover_cell(m)
                pts = b''.join(struct.pack('<3f', *self.point_near(rng, R, C, 30)) for _ in range(n))
                data = struct.pack('<2i', n, rng.randrange(-5, 5)) + pts + bytes(0xbc - 8 - len(pts))
                a = o.alloc(0xbc)
                o.write(a, data)
                buf = ctypes.create_string_buffer(data, 0xbc)
                self.call(MW_SET_WAY_PATH, ecx=pilot, args=(a, patrol))
                self.mw(pilot, 19, (ctypes.addressof(buf), patrol))
        elif fn == 'addMoveWayPoint':
            if s32(o.read(pilot + 0xe80, 1)[0] | 0) >= 15 or o.read(pilot + 0xe80, 1)[0] >= 0x80:
                return  # (a 16th: the bounds test's)
            R, C = self.mover_cell(m)
            v = self.point_near(rng, R, C, 30)
            patrol = rng.choice((0, 1, 3))
            self.call(MW_ADD_WAY_POINT, ecx=pilot, args=tuple(bits(x) for x in v) + (patrol,))
            self.mw(pilot, 20, [bits(x) for x in v] + [patrol])
        elif fn == 'setMoveGlobalPath':
            n = rng.choice((0, 1, 2, 5, rng.randrange(0, 0x51)))
            data = self.route_steps(rng, n)
            a = o.alloc(max(len(data), 4)) if n or rng.random() < 0.5 else 0
            if a:
                o.write(a, data)
            buf = ctypes.create_string_buffer(data, max(len(data), 1))
            self.call(MW_SET_GLOBAL_PATH, ecx=pilot, args=(a, n))
            self.mw(pilot, 21, (ctypes.addressof(buf) if a else 0, n))
        elif fn == 'requestMovePath':
            args_ = (u(rng.randrange(-1, 4)), rng.choice((0, 0x281, 0x101, 0x2000)), u(rng.randrange(-1, 3)))
            self.call(MW_REQUEST, ecx=pilot, args=args_)
            self.mw(pilot, 22, args_)
        elif fn == 'nextWayPoint':
            self.queue_order(rng, pilot)
            at = o.alloc(12)
            init = tuple(f32(rng.uniform(-50, 50)) for _ in range(3))
            o.write(at, struct.pack('<3f', *init))
            a = self.call(MW_NEXT_WAY_POINT, ecx=pilot, args=(at, rng.randrange(3)))
            out = self.mw(pilot, 24, [bits(v) for v in init] + [0])
            self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
            self.compare_vector(f'{w}: the way point', at, out, 1)
        elif fn == 'vectorOffset':
            # (the walk stays between the two points and a step past: both well on the map)
            R, C = rng.randrange(12 * 3, (H - 12) * 3), rng.randrange(12 * 3, (W - 12) * 3)
            frm = self.point_near(rng, R, C, 0)
            to = frm if rng.random() < 0.1 else self.point_near(rng, R, C, rng.choice((1, 3, 8)))
            rev = rng.choice((0, 1, 2))
            # (the x87 compares, one flag each: a NaN or infinite x or y answers `from`; a NaN or infinite height
            # walks on to a crossable cell)
            odd = rng.random()
            if odd < 0.1:
                pt, k = rng.choice((frm, to)), rng.randrange(2)
                odd_pt = tuple(rng.choice((float('nan'), float('inf'), float('-inf'))) if i == k else v
                               for i, v in enumerate(pt))
                frm, to = (odd_pt, to) if pt is frm else (frm, odd_pt)
            elif odd < 0.2:
                pt = rng.choice((frm, to))
                odd_pt = pt[:2] + (rng.choice((float('nan'), float('inf'))),)
                frm, to = (odd_pt, to) if pt is frm else (frm, odd_pt)
            fo, to_, out = (F * 3)(*frm), (F * 3)(*to), (F * 3)()
            p.probe_mw_vector_offset(fo, to_, rev, out)
            if 0.1 <= odd < 0.2 and not self.inside(*self.cell_of(out[0], out[1]), 0):
                return  # (no crossable cell before the map's memory ends: the original reads on past it, FIX (A))
            at = o.alloc(12)
            self.call(MW_VECTOR_OFFSET, args=(at,) + tuple(bits(v) for v in frm + to) + (rev,))
            a = struct.unpack('<3f', o.read(at, 12))
            if not all(close(x, y, 1e-4) for x, y in zip(a, out)):
                raise Fail(f'{w} {frm} {to} {rev}: original {a}, port {tuple(out)}')
        elif fn == 'withdraw':
            t = o.r32(pilot + PILOT_TEAM)
            if not t or not self.record_inside(m, 1):
                return
            if self.rosters_world != self.world_no:
                self.build_rosters(rng, w)
            # (most of the time some of the other side's units brought near, so there is something to run from)
            enemy = o.r32(CLAN_TEAM) if t in (o.r32(IS_TEAM), o.r32(ALLIED_TEAM)) else o.r32(IS_TEAM)
            n = s32(o.r32(enemy + 0xc)) if enemy else 0
            ids = struct.unpack(f'<{n}i', o.read(o.r32(enemy + 0x10), 4 * n)) if n > 0 else ()
            near = [x for x in self.mine if x != m and s32(o.r32(x + 0xc)) in ids]
            R, C = self.mover_cell(m)
            if near and rng.random() < 0.8 and self.inside(R, C, 13):
                for x in rng.sample(near, rng.randint(1, len(near))):
                    self.vcall(x, 0x74, [self.point_near(rng, R, C, rng.choice((1, 4, 12)))], f'{w}: setPosition')
            rng_ = f32(rng.choice((0.0, 50.0, 300.0, rng.uniform(0, 1500), rng.uniform(1500, 9000))))
            at = o.alloc(12)
            self.call(MW_WITHDRAW, ecx=pilot, args=(at, bits(rng_)))
            out = self.mw(pilot, 25, (bits(rng_),))
            self.compare_vector(f'{w} {rng_}', at, out, 1)
        elif fn == 'blownBridge':
            if not path0 or not o.r32(m + 0x3c) or not self.record_inside(m, 1):
                return  # (its place on the map: getObjPosition)
            # (the areas' types at random too: only the build reads them, never run here)
            self.set_flags(rng, 0.3, None)
            for k in range(self.num_areas):
                if rng.random() < 0.3:
                    self.set_record(self.area_table + k * AREA_SIZE + AREA_TYPE,
                                    struct.pack('<i', rng.choice((0, 1, 1, 2, 2, 3))))
            if rng.random() < 0.5:
                n = rng.randrange(1, 8)
                self.pilot_write(pilot, GLOBAL_PATH, self.route_steps(rng, n))
                self.pilot_write(pilot, PATH_TYPE, b'\2')
                self.pilot_write(pilot, NUM_STEPS, bytes([n, rng.randrange(n + 1)]))
            a = self.call(MW_BLOWN_BRIDGE, ecx=pilot)
            out = self.mw(pilot, 26)
            self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
            self.bridge_answers[s32(a & 0xffffffff)] = self.bridge_answers.get(s32(a & 0xffffffff), 0) + 1
        elif fn == 'setMoveSpeedType':
            v = rng.randrange(-1, 6)
            self.call(MW_SPEED_TYPE, ecx=pilot, args=(u(v),))
            self.mw(pilot, 27, (u(v),))
        elif fn == 'setMoveSpeedVelocity':
            if o.r32(o.r32(m) + 0x358) != MOVER_SPRITE_SPEED:
                raise Fail(f'{w}: the mover\'s slot 0x358 is {o.r32(o.r32(m) + 0x358):#x}')
            v = f32(rng.choice((0.0, 1.5, 20.0, rng.uniform(-10, 200))))
            self.call(MW_SPEED_VELOCITY, ecx=pilot, args=(bits(v),))
            self.mw(pilot, 28, (bits(v),))
        elif fn == 'order':
            self.order_call(rng, pilot, w)
        elif fn == 'queue':
            self.queue_call(rng, pilot, w)
        elif fn == 'clearCurTacOrder':
            # whose order it followed, which are set, the current one a fight's or not, what execute radios
            self.pilot_write(pilot, 0x1e3c, bytes([rng.choice((0, 1, 2, 2, 3))]))
            self.pilot_write(pilot, 0x460, struct.pack('<3i', *(rng.choice((0, 1)) for _ in range(3))))
            self.pilot_write(pilot, ALARM_PRIORITY, struct.pack('<2i', rng.randrange(-2, 5), rng.choice((0, 1))))
            if rng.random() < 0.5:
                self.pilot_write(pilot, ORDER_CODE, struct.pack('<i', rng.choice((0x10, 0x11, 2, 0))))
            for j in (0, 1):  # (the order below set or not: the fall back takes it or goes on down)
                if rng.random() < 0.5:
                    self.pilot_write(pilot, ORDERS[j] + 0x18, struct.pack('<i', rng.choice((0, 0, 2, 0x10))))
            n = rng.choice((0, 1, 1, 3))  # (0 with a fight's order: the assert, said and gone on from)
            o.u32(IN_COMBAT, n)
            self.set_pilot_globals({9: n})
            if rng.random() < 0.3 and not o.r32(pilot + PILOT_RADIO):
                self.give_radio(pilot)
            a = [rng.choice((0, 1, 1)), rng.randrange(-1, 3)]
            self.call(MW_CLEAR_CUR, ecx=pilot, args=tuple(u(x) for x in a))
            self.mw(pilot, 33, a)
            self.carry_unset_order_bytes(pilot)  # (the order it carries out given by the player: execute's own orders)
        elif fn == 'setOrder':
            j = rng.randrange(5)
            words = struct.unpack('<78I', o.read(pilot + ORDERS[j], 0x138))
            kind = rng.random()
            if kind < 0.2:  # setCurTacOrder: a fight's order counted
                if rng.random() < 0.5:
                    self.pilot_write(pilot, ORDERS[j] + 0x18, struct.pack('<i', rng.choice((0x10, 0x11, 2, 0))))
                    words = struct.unpack('<78I', o.read(pilot + ORDERS[j], 0x138))
                n = rng.choice((0, 1, 3))
                o.u32(IN_COMBAT, n)
                self.set_pilot_globals({9: n})
                self.call(MW_SET_CUR, ecx=pilot, args=words)
                self.mw(pilot, 78, (j,))
            elif kind < 0.4:  # setPlayerTacOrder: queued or not (the queue cleared)
                queued = rng.choice((0, 1, 1, 2))
                self.call(MW_SET_PLAYER, ecx=pilot, args=words + (queued,))
                self.mw(pilot, 79, (j, queued))
            elif kind < 0.5:  # the attack params' copy: order j's from order k's (+0xf8, 0x24 bytes)
                k = rng.randrange(5)
                self.call(ATTACK_PARAMS_COPY, ecx=pilot + ORDERS[j] + 0xf8, args=(pilot + ORDERS[k] + 0xf8,))
                self.mw(pilot, 84, (j, k))
            elif kind < 0.75:
                self.call(MW_SET_GENERAL, ecx=pilot, args=words)
                self.mw(pilot, 34, (j,))
            else:
                if rng.random() < 0.5:
                    self.pilot_write(pilot, ALARM_PRIORITY, struct.pack('<i', rng.randrange(-3, 6)))
                prio = rng.randrange(-3, 6)
                self.call(MW_SET_ALARM_ORDER, ecx=pilot, args=words + (u(prio),))
                self.mw(pilot, 35, (j, u(prio)))
        elif fn == 'alarm':
            self.alarm_call(rng, pilot, w)
        elif fn == 'brain':  # runBrain with no brain (a brain's run: test_abl_run.py)
            brain_was = o.read(pilot + 0x388, 4)
            self.pilot_write(pilot, 0x388, bytes(4))
            a = self.call(MW_RUN_BRAIN, ecx=pilot)
            out = self.mw(pilot, 82)
            self.pilot_write(pilot, 0x388, brain_was)
            self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
        elif fn == 'actions':  # updateActions: the unit captured or not, the combat tree's time come or not
            if not self.inside(*self.mover_cell(m), 3) or not self.ammo_inside(m):
                return
            was = self.plain_class(rng, m)
            flags = o.read(m + 0x5c, 1)[0]  # (8: captured)
            if rng.random() < 0.3:
                self.mover_set(m, [(0x5c, bytes([flags | 8]))])
            now = struct.unpack('<f', o.read(SCENARIO_TIME, 4))[0]
            when = f32(rng.choice((now, now - 1.0, now + 1.0, now + 0.001, float('nan'), -1.0)))
            self.pilot_write(pilot, 0x3d4, struct.pack('<f', when))
            if rng.random() < 0.3 and not o.r32(pilot + PILOT_RADIO):
                self.give_radio(pilot)
            self.with_network(rng, lambda: (self.call(MW_UPDATE_ACTIONS, ecx=pilot), self.mw(pilot, 83)))
            self.carry_unset_order_bytes(pilot)
            self.mover_set(m, [(0x5c, bytes([flags]))])
            if was is not None:
                self.mover_set(m, [(4, struct.pack('<i', was))])
        elif fn == 'target':
            self.target_call(rng, pilot, w)
        elif fn == 'rank':
            # the skills (a NaN now and then), the weights (none: 0/0) and the steps, on both sides
            levels = [f32(rng.choice((rng.uniform(0, 100), 60.0, 85.0, 999.0, 1e4, float('nan')))) for _ in range(4)]
            if rng.random() < 0.8:
                levels = [f32(rng.uniform(0, 100)) for _ in range(4)]
            self.pilot_write(pilot, 0xf4, struct.pack('<4f', *levels))
            weights = [f32(rng.choice((1.0, 1.0, 0.0, 2.5, rng.uniform(0, 3)))) for _ in range(4)]
            steps = sorted(f32(rng.uniform(0, 120)) for _ in range(4))
            if rng.random() < 0.5:
                weights, steps = [1.0] * 4, [60.0, 75.0, 85.0, 999.0]
            o.write(SKILL_WEIGHTINGS, struct.pack('<4f', *weights))
            o.write(WARRIOR_RANK_SCALE, struct.pack('<4f', *steps))
            self.set_pilot_globals({**{10 + i: bits(v) for i, v in enumerate(weights)},
                                    **{14 + i: bits(v) for i, v in enumerate(steps)}})
            self.call(MW_CALC_RANK, ecx=pilot)
            self.mw(pilot, 44)
        elif fn == 'radio':
            self.radio_call(rng, pilot, w)
        elif fn == 'fate':
            # the unit's fate, as handleAlarm hands it on (6 incapacitated, 7 destroyed, 8 withdrawn)
            k = rng.choice((46, 46, 47, 48))
            if k == 46:
                cause = rng.choice((0, 1, 0x42, 2, rng.getrandbits(32)))
                a = self.call(MW_INCAPACITATED, ecx=pilot, args=(cause,))
                out = self.mw(pilot, 46, (cause,))
            elif k == 47:
                cause = rng.getrandbits(32)
                a = self.call(MW_DESTROYED, ecx=pilot, args=(cause,))
                out = self.mw(pilot, 47, (cause,))
            else:
                a = self.call(MW_WITHDRAWN, ecx=pilot)
                out = self.mw(pilot, 48)
            self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
        elif fn == 'orders':
            self.orders_call(rng, m, pilot, w)
        elif fn == 'carry':
            self.carry_call(rng, m, pilot, w)
        elif fn == 'alarms':
            self.alarms_round(rng, m, pilot, w)
        elif fn == 'trees':
            self.trees_call(rng, m, pilot, w)
        elif fn == 'decide':
            self.decide_call(rng, m, pilot, w)
        elif fn == 'weaponsStatus':
            self.weapons_status_call(rng, m, pilot, w)
        elif fn == 'orderNew':
            a = self.call(TO_NEW, args=(0x138,)) & 0xffffffff
            c = p.probe_mw_order_new()
            self.check(f'{w}: the order\'s block', a, p.probe_mw_order_block(c))
            if a:
                self.call(TO_DELETE, args=(a,))
                p.probe_mw_order_delete(c)
        self.sync_goals(pilot, w)
        self.pilot_calls[fn] = self.pilot_calls.get(fn, 0) + 1

    def with_network(self, rng, call, always=False):
        """call() in a network game now and then (always: every time) (MPlayer the test's block: the server's flag,
        the roster's movers and the commanders'), the world's again after."""
        if not always and rng.random() < 0.6:
            return call()
        slots = [rng.choice(self.mine + [0, 0]) for _ in range(24 + 8 * 12)]
        self.set_network(1, rng.choice((0, 1)), slots)
        try:
            return call()
        finally:
            self.set_network(self.mp)

    def queue_call(self, rng, pilot, w):
        """enableTacOrderQueue (the queue near its end now and then), peekQueuedTacOrder, clearTacOrderQueue,
        removeQueuedTacOrder and executeTacOrderQueue (the queue filled: up to 16 orders and the place after them)."""
        o = self.o
        k = rng.randrange(5)
        if k >= 3:
            self.fill_queue(rng, pilot)
        if k == 3:
            j = rng.randrange(5)
            a = self.with_network(rng, lambda: (self.call(MW_REMOVE_QUEUED, ecx=pilot, args=(pilot + ORDERS[j],)),
                                                self.mw(pilot, 80, (j,))))
            a, out = a
            self.check(f'{w} {k}', s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
            return
        if k == 4:
            if rng.random() < 0.3:
                self.pilot_write(pilot, 0xd7c, struct.pack('<i', rng.randrange(-2, 40)))
            self.with_network(rng, lambda: (self.call(MW_EXECUTE_QUEUE, ecx=pilot), self.mw(pilot, 81)))
            # (the player's order kept the order the original made on its stack: init and unpack leave these)
            self.carry_order_bytes(pilot, ORDERS[1], UNSET_ORDER_BYTES[:3])
            return
        if k == 0:
            if rng.random() < 0.3:
                pos = rng.choice((2000 - 16, 2000 - 15, 2000, 1990, rng.randrange(0, 2000)))
                o.u32(TAC_ORDER_QUEUE_POS, pos)
                self.set_pilot_globals({8: pos})
            a = self.call(MW_ENABLE_QUEUE, ecx=pilot)
            out = self.mw(pilot, 30)
        elif k == 1:
            self.queue_order(rng, pilot)
            j = rng.randrange(5)
            a = self.with_network(rng, lambda: (self.call(MW_PEEK_QUEUED, ecx=pilot, args=(pilot + ORDERS[j],)),
                                                self.mw(pilot, 31, (j,))))
            a, out = a
        else:
            if rng.random() < 0.7:  # (the queue's count: only cleared here)
                self.pilot_write(pilot, 0xd7c, struct.pack('<i', rng.randrange(-2, 40)))
            self.call(MW_CLEAR_QUEUE, ecx=pilot)
            self.mw(pilot, 32)
            a, out = 0, [0]
        self.check(f'{w} {k}', s32(a & 0xffffffff), s32(out[0] & 0xffffffff))

    def alarms_round(self, rng, m, pilot, w, decide=None):
        """Part 2d (MC1-104): alarms raised (their counts and first causes: the movers' part ids, the kinds a killed
        target can be, the orders the handlers look for), then checkAlarms or one alarm's own handler on both sides,
        in a network game now and then. KillSkill, the pilot's side and gunnery points and the target's side and
        tonnage at random. The brain's functions none (the ABL side is test_warrior_bounds'), its selection set
        and compared after. What each reaches is kept inside the original's memory: m 3 tiles inside the map (a
        power-up's order), part ids none or MoverRoster's. decide: mainDecisionTree's call (decide_call's) in
        place of checkAlarms or a handler, a brain only when its time hasn't come."""
        o, p = self.o, self.probe
        if not self.inside(*self.mover_cell(m), 3):
            return
        if rng.random() < 0.3:
            skill = [f32(rng.choice((0.0, 1.0, 2.5, 10.0, rng.uniform(-5, 40)))) for _ in range(6)]
            o.write(KILL_SKILL, struct.pack('<6f', *skill))
            p.probe_mw_kill_skill((F * 6)(*skill))
        roster = struct.unpack('<3584I', o.read(ROSTER_IDS, 4 * 0xe00))
        listed = [0x200 + i for i, x in enumerate(roster) if x]
        dead = [0x200 + i for i, x in enumerate(roster) if not x][:4]

        def part():
            return rng.choice(listed + listed + dead + [0, 0x200]) if listed else rng.choice(dead + [0])

        # The target a kill names: a mover, its kind (objectClass) and tonnage (its mech class) at random for the
        # call, put back after.
        target = put_back = None
        if rng.random() < 0.8 and listed:
            tid = rng.choice(listed)
            target = roster[tid - 0x200]
            if target in self.ports:
                put_back = o.read(target + 4, 4), o.read(target + 0x38, 4)
                # (never 4 for the unit itself: the trees read an elemental's +0x8cc, past a plain mover)
                kinds = (2, 2, 2, 2, 3, 3, 4, 4, 0x1e, 0x1e, 8, 0, 5, 0x1d, 0x1f)
                if target == m:
                    kinds = (2, 2, 2, 2, 3, 3, 2, 3, 0x1e, 0x1e, 8, 0, 5, 0x1d, 0x1f)
                self.mover_set(target, [(4, struct.pack('<i', rng.choice(kinds))),
                                        (0x38, struct.pack('<f', f32(rng.choice((20, 34.9, 35, 50, 55, 70, 75, 100)))))])
            else:
                target = None
        self.pilot_write(pilot, 0x68, struct.pack('<b', rng.choice((-1, 0, 1, 2, 3, rng.randrange(-128, 128)))))
        self.pilot_write(pilot, 0x110, struct.pack('<f', f32(rng.choice((0.0, 12.5, rng.uniform(-50, 500))))))
        if rng.random() < 0.3:
            self.pilot_write(pilot, 0xb0, struct.pack('<14i', *(rng.randrange(-2, 9) for _ in range(14))))
        if decide is None:  # (decide's current order made ready for its status: the tree asks it)
            self.pilot_write(pilot, 0x964, struct.pack('<i', rng.choice((0x17, 0x17, 0xd, 0, 3, 0x13))))
        self.mover_set(m, [(0x30, struct.pack('<i', rng.choice((0, 1, 4, 5, 5))))])
        # Each alarm's count (none mostly) and first cause.
        recs = bytearray(o.read(pilot + ALARMS, 17 * ALARM_SIZE))
        for alarm in range(17):
            at = alarm * ALARM_SIZE
            # (10 the most: triggerAlarm's FIX (A) stops a count past 10, which the original walks on from)
            n = rng.choice((0, 0, 0, 1, 1, 2, 10)) if alarm not in (6, 7, 8) else rng.choice((0,) * 12 + (1,))
            if alarm == 12 and target is not None:
                n = rng.choice((0, 1, 1, 1, 2))
            recs[at + 1] = n
            cause = rng.choice((0, 1, rng.getrandbits(32)))
            if alarm in (3, 10, 12):
                cause = part()
                if alarm == 12 and target is not None and rng.random() < 0.9:
                    cause = tid
                if alarm == 3 and rng.random() < 0.2:
                    cause = o.r32(m + 0xc)  # (its own unit)
            struct.pack_into('<I', recs, at + 4, cause)
        self.pilot_write(pilot, ALARMS, bytes(recs))
        self.pilot_write(pilot, ALARM_FNS, bytes(4 * 17))
        brain_was = o.read(pilot + 0x388, 4)  # (a brain only read here; put back after for destroy)
        brains = (0, 0, 0x1234, 0x1234)
        if decide is not None and not struct.unpack('<f', o.read(pilot + 0x3d0, 4))[0] > self.clock:
            brains = (0,)  # (its run: test_abl_run.py's)
        self.pilot_write(pilot, 0x388, struct.pack('<I', rng.choice(brains)))
        # The selection before: whatever it was (the pilot, its unit, nothing) and the numbers at random.
        sel = [rng.choice((0, pilot, m)) for _ in range(4)]
        for addr, v in zip((CUR_GROUP, CUR_OBJECT, CUR_WARRIOR, CUR_CONTACT), sel):
            o.u32(addr, v)
        p.probe_mw_cur((U64 * 4)(*[self.o2p.get(v) or self.ports.get(v) or 0 for v in sel]), (U64 * 4)())
        nums = [rng.choice((0, 1, 7, -1)) for _ in range(3)]
        for addr, v in zip((IS_UNIT_ORDER, CUR_OBJECT_CLASS, CUR_ALARM), nums):
            o.u32(addr, u(v))
        self.set_pilot_globals({19: nums[0], 20: nums[1], 21: nums[2]})
        p.probe_mw_object_list(1)  # (as the original's: objectList with no objects, the movers MoverRoster's)
        if decide is not None:
            k, call = 'mainDecisionTree', decide
        elif rng.random() < 0.7:
            k = 'checkAlarms'
            call = (lambda: (self.call(MW_CHECK_ALARMS, ecx=pilot), self.mw(pilot, 71)))
        else:
            alarm = rng.choice([x for x in range(17) if x not in (6, 7, 8)] + [12] * 6 + [3, 3])
            k = f'handler {alarm}'
            call = (lambda: (self.call(ALARM_HANDLERS[alarm], ecx=pilot), self.mw(pilot, 72, (alarm,))))
        if target is not None and rng.random() < 0.4:
            # (a kill on a network game's server: its kill tally, addPilotKillStat)
            self.set_network(1, 1, [rng.choice(self.mine + [0, 0]) for _ in range(24 + 8 * 12)])
            try:
                a, out = call()
            finally:
                self.set_network(self.mp)
        else:
            a, out = self.with_network(rng, call)
        p.probe_mw_object_list(0)
        self.check(f'{w}: {k}', s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
        stats = sum(1 for e in self.log if e[0] == 62)
        if stats:
            self.alarm_kinds['a server\'s kill stat'] = self.alarm_kinds.get('a server\'s kill stat', 0) + stats
        cur = (U64 * 4)()
        p.probe_mw_cur(None, cur)
        self.check(f'{w}: {k}: CurGroup, CurObject, CurWarrior, CurContact',
                   tuple(o.r32(x) for x in (CUR_GROUP, CUR_OBJECT, CUR_WARRIOR, CUR_CONTACT)),
                   tuple(self.pilot_pointer(cur[i]) for i in range(4)))
        g = self.pilot_globals()
        self.check(f'{w}: {k}: IsUnitOrder, CurObjectClass, CurAlarm',
                   tuple(o.r32(x) for x in (IS_UNIT_ORDER, CUR_OBJECT_CLASS, CUR_ALARM)),
                   (g[19] & 0xffffffff, g[20] & 0xffffffff, g[21] & 0xffffffff))
        self.carry_unset_order_bytes(pilot)  # (morale's alarm order, a power-up's)
        self.pilot_write(pilot, 0x388, brain_was)
        self.alarm_kinds[k] = self.alarm_kinds.get(k, 0) + 1
        if k in ('checkAlarms', 'handler 12') and recs[12 * ALARM_SIZE + 1] | (k != 'checkAlarms'):
            killed = struct.unpack_from('<I', recs, 12 * ALARM_SIZE + 4)[0]
            kind = s32(o.r32(target + 4)) if target is not None and killed == tid else 'none'
            self.alarm_kinds[f'kill {kind}'] = self.alarm_kinds.get(f'kill {kind}', 0) + 1
        if put_back is not None:
            self.mover_set(target, [(4, put_back[0]), (0x38, put_back[1])])

    def alarm_call(self, rng, pilot, w):
        """triggerAlarm, handleAlarm (with no brain function for the alarm: the ABL side isn't run here),
        clearAlarm, getAlarmTriggers."""
        o = self.o
        k = rng.randrange(4)
        alarm = rng.randrange(17)
        if k == 0:
            cause = rng.choice((0, 1, 0xfffffff5, rng.getrandbits(32)))
            a = self.call(MW_TRIGGER_ALARM, ecx=pilot, args=(alarm, cause))
            out = self.mw(pilot, 36, (alarm, cause))
            self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
        elif k == 1:
            alarm = rng.choice((6, 7, 8, alarm))
            cause = rng.choice((0, 1, 0x42, 2, rng.getrandbits(32)))
            self.pilot_write(pilot, ALARM_FNS + 4 * alarm, bytes(4))  # (no vehicle: FIX (A), the bounds test's)
            a, out = self.with_network(rng, lambda: (self.call(MW_HANDLE_ALARM, ecx=pilot, args=(alarm, cause)),
                                                     self.mw(pilot, 37, (alarm, cause))))
            self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
        elif k == 2:
            self.call(MW_CLEAR_ALARM, ecx=pilot, args=(alarm,))
            self.mw(pilot, 38, (alarm,))
        else:
            for _ in range(rng.choice((0, 1, 3, 12))):  # (causes to copy and count; 12: past the 10 kept)
                cause = rng.getrandbits(32)
                self.call(MW_TRIGGER_ALARM, ecx=pilot, args=(alarm, cause))
                self.mw(pilot, 36, (alarm, cause))
            at = o.alloc(40)
            o.write(at, bytes(40))
            buf = (U32 * 10)()
            a = self.call(MW_ALARM_TRIGGERS, ecx=pilot, args=(alarm, at))
            out = self.mw(pilot, 39, (alarm, ctypes.addressof(buf)))
            self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
            self.check(w, o.read(at, 40).hex(), bytes(buf).hex())

    def orders_call(self, rng, m, pilot, what):
        """One of part 2b's orders or setters (MC1-99) on both sides, m the pilot's unit, TacticalOrder's status
        and execute (part 2c) running for real. The answers compared here, the pilot and the log by the step's
        comparison. What each reaches is kept inside the original's memory: m and the points
        and objects ordered to 2 tiles inside the map, a way path of 15 points at most, a withdrawal whose goal is on
        the map. The fields an order leaves unset (the original's stack: warrior.unset_order_bytes) are carried from
        the original's general and alarm orders to the port's after."""
        o, p = self.o, self.probe
        R, C = self.mover_cell(m)
        if not self.inside(R, C, 3):
            return
        name = rng.choice(sorted(ORDER_FUNCTIONS))
        addr, k = ORDER_FUNCTIONS[name]
        w = f'{what}: {name}'
        unit, now, origin = rng.choice((0, 0, 1)), rng.choice((0, 1, 1)), rng.choice((0, 1, 1, 2, 3))
        flags = rng.choice((0, 1, 0x10, 0x31, 0x4d, rng.getrandbits(8), rng.getrandbits(32)))
        sel = rng.randrange(-1, 4)
        placed = [x for x in self.mine if self.inside(*self.mover_cell(x), 2)]
        if self.carry_pool is not None:
            placed = list(self.carry_pool)

        def point():
            return self.point_near(rng, R, C, rng.choice((0, 3, 12)))

        def vec(v):
            return [bits(x) for x in v]

        if name in ('orderPowerUp', 'orderPowerDown'):
            self.mover_set(m, [(0x30, struct.pack('<i', rng.choice((0, 1, 4, 5, 5))))])
        if name in ('orderAttackObject', 'orderAttackPoint') and rng.random() < 0.5:
            self.pilot_write(pilot, 0x1df0, struct.pack('<i', rng.randrange(-3, 9)))  # (attackOrders' +0x1c)
        if name == 'closeStatusWindow':
            # (a window, or none (the original's call through 0 is the bounds test's)): its destroy logged 59
            if getattr(self, 'window_world', None) != self.world_no:  # (each world's memory its own)
                self.window_world = self.world_no
                code = o.alloc(4)
                o.write(code, b'\xc3')
                o.stub_function(code, lambda o: self.log.append((59,)) or 0, 0)
                vt = o.alloc(16)
                o.write(vt, struct.pack('<4I', code, code, code, code))
                self.window = o.alloc(0x20)
                o.u32(self.window, vt)
            self.pilot_write_pointer(pilot, 0x1e48, self.window, None)
            p.probe_mw_status_window(self.o2p[pilot], 1)
            a, words = self.call(addr, ecx=pilot), ()
        elif name == 'setAttackTarget':
            t = rng.choice(self.mine + [0])
            a, words = self.call(addr, ecx=pilot, args=(t,)), (self.o2p[t] if t else 0,)
        elif name == 'setAttackTargetPoint':
            v = vec(point())
            a, words = self.call(addr, ecx=pilot, args=v), v
        elif name == 'orderWait':
            args = (unit, origin, u(rng.choice((0, 5, 30, rng.randrange(-100, 10000)))), rng.randrange(2))
            a, words = self.call(addr, ecx=pilot, args=args), args
        elif name == 'orderStop':
            args = (unit, rng.randrange(2))
            a, words = self.call(addr, ecx=pilot, args=args), args
        elif name in ('orderMoveToPoint', 'orderJumpToPoint'):
            # (a plain unit's jump range is 0: half the jumps to where it stands, the one place in reach)
            here = struct.unpack('<3f', o.read(m + 0x18, 12))
            v = vec(here if name == 'orderJumpToPoint' and rng.random() < 0.5 else point())
            args = (unit, now, origin, *v, u(sel)) + ((flags,) if name == 'orderMoveToPoint' else ())
            a, words = self.call(addr, ecx=pilot, args=args), args + ((0,) if name == 'orderJumpToPoint' else ())
        elif name in ('orderMoveToObject', 'orderJumpToObject'):
            if not placed:
                return
            x = rng.choice(placed + ([0] if name == 'orderMoveToObject' else []))
            if name == 'orderJumpToObject' and x != m and rng.random() < 0.5:
                self.vcall(x, 0x74, [struct.unpack('<3f', o.read(m + 0x18, 12))], f'{w}: setPosition')
            tail = (u(sel), flags) if name == 'orderMoveToObject' else (u(sel),)
            a = self.call(addr, ecx=pilot, args=(unit, now, origin, x) + tail)
            words = (unit, now, origin, self.ports[x] if x else 0) + tail
        elif name in ('orderTraversePath', 'orderPatrolPath'):
            n = rng.randrange(1, 16)
            pts = b''.join(struct.pack('<3f', *point()) for _ in range(n))
            data = struct.pack('<2i', n, rng.randrange(-5, 5)) + pts + bytes(0xbc - 8 - len(pts)) + \
                rng.randbytes(WAY_PATH_SIZE - 0xbc)
            at = o.alloc(WAY_PATH_SIZE)
            o.write(at, data)
            self.way_buf = ctypes.create_string_buffer(data, WAY_PATH_SIZE)
            tail = (flags,) if name == 'orderTraversePath' else ()
            a = self.call(addr, ecx=pilot, args=(unit, now, origin, at) + tail)
            words = (unit, now, origin, ctypes.addressof(self.way_buf)) + tail
        elif name in ('orderPowerUp', 'orderPowerDown'):
            args = (unit, rng.choice((0, 1, 2, 2, 3)))  # (2: an alarm's, Mover::setAwake's)
            a, words = self.call(addr, ecx=pilot, args=args), args
        elif name == 'orderUseSpeed':
            v = bits(f32(rng.choice((0.0, 1.0, 25.5, rng.uniform(-10, 200)))))
            a, words = self.call(addr, ecx=pilot, args=(v,)), (v,)
        elif name == 'orderAttackObject':
            if not placed:
                return
            t = rng.choice(placed + [0])
            if self.own_world and t and s32(o.r32(t + 4)) == 4 and not self.real_class_4(t):
                t = 0  # (execute's status reads a class 4 target's carrier, +0x8d4, past a plain mover's 0x8a0 bytes)
            args = (unit, origin, t, rng.choice((0, 1, 2, 3)), rng.choice((0, 1, 2, 3)), u(rng.randrange(-4, 4)),
                    u(rng.randrange(-2, 3)), flags)
            a = self.call(addr, ecx=pilot, args=args)
            words = args[:2] + (self.ports[t] if t else 0,) + args[3:]
        elif name == 'orderAttackPoint':
            args = (unit, origin, *vec(point()), rng.choice((0, 1, 2, 3)), rng.choice((0, 1, 2, 3)),
                    u(rng.randrange(-4, 4)), flags)
            a, words = self.call(addr, ecx=pilot, args=args), args
        elif name == 'orderWithdraw':
            if not self.withdraw_goal_inside(rng, m, pilot, w):
                return
            args = (unit, origin, *vec(point()))
            a, words = self.call(addr, ecx=pilot, args=args), args
        elif name == 'orderEject':
            args = (unit, rng.randrange(2), origin)
            a, words = self.call(addr, ecx=pilot, args=args), args
        elif name == 'orderUseFireRange':
            args = (u(rng.randrange(-5, 4)),)
            a, words = self.call(addr, ecx=pilot, args=args), args
        elif name == 'orderUseFireOdds':
            args = (rng.randrange(5),)
            a, words = self.call(addr, ecx=pilot, args=args), args
        else:
            v = vec(point())
            a = (self.call(addr, ecx=pilot, args=v) & 0xffffffff, self.call(ORBIT_OBJECT, args=(0,)) & 0xffffffff,
                 self.call(ORBIT_RANGE, args=(0, 0)) & 0xffffffff)
            out = self.mw(pilot, k, v)
            self.check(w, list(a), [out[i] & 0xffffffff for i in range(3)])
            self.order_answers[name] = self.order_answers.get(name, 0) + 1
            return
        out = self.mw(pilot, k, words)
        if name != 'setAttackTargetPoint':
            self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
        self.carry_unset_order_bytes(pilot)
        self.order_answers[name] = self.order_answers.get(name, 0) + 1

    def withdraw_goal_inside(self, rng, m, pilot, w):
        """Whether the pilot can be ordered to withdraw with what it reaches inside the original's memory: a team,
        its unit's record inside the map, and the withdrawal's goal (MechWarrior::calcWithdrawGoal, asked here) 2
        tiles inside it (setMoveGoal's ground there is otherwise past the map's memory)."""
        o = self.o
        if not o.r32(pilot + PILOT_TEAM) or not self.record_inside(m, 1):
            return False
        if self.rosters_world != self.world_no:
            self.build_rosters(rng, w)
        at = o.alloc(12)
        self.call(MW_WITHDRAW, ecx=pilot, args=(at, bits(1000.0)))
        gx, gy, gz = struct.unpack('<3f', o.read(at, 12))
        return (gx == gx and gy == gy and abs(gx) < 1e7 and abs(gy) < 1e7) and not (gz < -10 or gz != gz) and \
            self.inside(*self.cell_of(gx, gy), 2)

    def carry_call(self, rng, m, pilot, what, k=None, setup=None):
        """TacticalOrder::execute or status (part 2c, MC1-100) on one of the pilot's five orders, on both sides, m
        the pilot's unit: the order's code 1 to 0x14 (0x15 to 0x19 are part 2e's, MC1-108) and every field the two
        read at random. The answers (and execute's radio message) compared here, the pilot and the log by the step's
        comparison. As the orders' step, what each reaches is kept inside the original's memory: the points and
        objects 2 tiles inside the map, a withdrawal only with its goal there. setup ('execute' or 'status'): order k
        made ready for that and left (the unit's answers for the port's hooks returned, None if it can't be)."""
        o, p = self.o, self.probe
        if setup is None and rng.random() < 0.1 and not self.carry_forced:
            # Mover::playMessage (code 0x19's, MC1-108): a unit's pilot told, or none
            # (mostly a pilot with a radio that may speak, its unit under another's command in a network game
            # now and then: the server sends the message on only when told to)
            x = rng.choice(self.mine)
            a = o.r32(x + 0x124)
            if a and rng.random() < 0.9:
                if not o.r32(a + PILOT_RADIO):
                    self.give_radio(a)
                self.pilot_write(a, 0x34, struct.pack('<i', rng.choice((0, 0, 0, 1))))
                self.pilot_write_pointer(a, PILOT_VEHICLE, x, self.ports[x])
                self.mover_set(x, fields=[(0x1d8, struct.pack('<i', rng.choice((-1, 0, 3))))])
            msg, send = rng.choice((-1, 0, 3, 0x14, 0x1b, 0x27, rng.randrange(-5, 0x2a))), rng.choice((0, 1))
            slots = [rng.choice(self.mine + [0, 0]) for _ in range(24 + 8 * 12)]
            self.set_network(rng.choice((0, 1, 1)), rng.choice((0, 1, 1)), slots)
            try:
                self.call(PLAY_MESSAGE, ecx=x, args=(u(msg), send))
                self.mw(pilot, 70, (self.ports[x], u(msg), send))
            finally:
                self.set_network(self.mp)
            if a:
                self.pilot_write_pointer(a, PILOT_VEHICLE, m if a == pilot else x, self.ports[m if a == pilot else x])
            self.carry_answers.setdefault(('playMessage', 0), set()).add(1 if o.r32(x + 0x124) else 0)
            return
        R, C = self.mover_cell(m)
        if not self.inside(R, C, 3):
            return None
        kk, code = rng.randrange(5), rng.choice(self.carry_codes)
        k = kk if k is None else k
        fn = setup or self.carry_fn or rng.choice(('execute', 'status'))
        refit = fn == 'execute' and rng.random() < 0.3
        base = ORDERS[k]
        w = f'{what}: order {k}\'s {fn}, code {code:#x}'
        placed = [x for x in self.mine if self.inside(*self.mover_cell(x), 2)]
        if self.carry_pool is not None:
            placed = [x for x in self.carry_pool if self.inside(*self.mover_cell(x), 2)]
        here = struct.unpack('<3f', o.read(m + 0x18, 12))

        def point():
            return self.point_near(rng, R, C, rng.choice((0, 3, 12)))

        if code == 0x13 and not self.withdraw_goal_inside(rng, m, pilot, w):
            return None
        if code in (12, 13):
            self.mover_set(m, [(0x30, struct.pack('<i', rng.choice((0, 1, 4, 5, 5))))])
        t = self.clock
        delay = f32(rng.choice((-1.0, -1.0, -1.0, -3.0, t - 5.0, t, t + 5.0)))
        edge = self.carry_delay(rng, code, t)
        if edge is not None:
            delay = edge
        first = here if code == 4 and rng.random() < 0.5 else point()  # (a plain unit jumps only where it stands)
        n = rng.randrange(1, 16)
        points = [first] + [point() for _ in range(14)]
        attack = code in (0x10, 0x11)
        origin = rng.choice((0, 0, 1, 2)) if attack else rng.choice((0, 1, 1, 2, 3))  # (0: its message kept)
        data = struct.pack('<f', delay) + struct.pack('<3i', 0, rng.choice((0, 0, 1)), origin)
        data += struct.pack('<i', code)
        if code in (6, 7):  # the way path from +0x1c: its count, a word, 15 points, a run flag each
            data += struct.pack('<2i', n, rng.randrange(-5, 5))
            data += b''.join(struct.pack('<3f', *v) for v in points)
            data += bytes(rng.choice((0, 1)) for _ in range(16))
        else:
            data += o.read(pilot + base + 0x1c, 8)
            data += b''.join(struct.pack('<3f', *v) for v in points)
            data += bytes([rng.choice((0, 1, 2))]) + o.read(pilot + base + 0xd9, 0xf)
        data += struct.pack('<4i', *(rng.choice((0, 1, 1, 2)) for _ in range(4)))  # +0xe8 to +0xf4
        rng_range = rng.choice((-1, -4, -1, rng.randrange(-4, 4))) if attack else rng.randrange(-4, 4)
        data += struct.pack('<6i', rng.randrange(4), rng.randrange(4), rng_range, rng.randrange(-2, 3),
                            rng.choice((0, 1)), rng.choice((0, 1)))  # +0xf8 to +0x10c (the kind, the range...)
        data += struct.pack('<3f', *point())  # +0x110
        assert len(data) == 0x11c - 8
        self.pilot_write(pilot, base + 8, data)
        if edge is not None:
            self.pilot_write(pilot, base + 4, struct.pack('<f', edge))  # (the time it was given: the status's)
        target = rng.choice(placed + ([] if self.carry_nonnull else [0])) if placed else 0
        self.pilot_write_pointer(pilot, base + 0x11c, target, self.ports[target] if target else None)
        self.carry_last = (k, base, target)
        self.pilot_write(pilot, base + 0x120, struct.pack('<2i', rng.randrange(-1, 30), rng.randrange(-1, 4)) +
                         bytes([rng.choice(self.carry_states)]))
        # What the original reads past a plain unit's 0x8a0 bytes (the subclasses' fields, MC1-108's to port): the
        # unit's jump word (+0x8b4) and its appearance's +0xec (status, code 5), a class 4 target's carrier (+0x8d4,
        # code 0x10). The port's hooks answer what they say.
        jump, carrier = 0, None
        if (fn == 'status' and code == 5) or setup:
            if o.r32(m + 0x8b4) and not o.r32(m + 0x1c4):
                return None  # (a read through 0)
            jump = 1 if o.r32(m + 0x8b4) and not o.r32(o.r32(m + 0x1c4) + 0xec) else 0
        # (execute's attack order reaches status too, through orderAttackObject's)
        if code == 0x10 and target and s32(o.r32(target + 4)) == 4:
            if not self.real_class_4(target):
                return None  # (a plain 0x8a0-byte mover: its carrier, past the port's object, is an elemental's)
            c = o.r32(target + 0x8d4)
            if c and c not in self.ports:
                return None  # (not an object of the test's)
            carrier = self.ports[c] if c else None
            self.carriers += 1
        if setup:
            return jump, carrier
        p.probe_mw_unit(jump, carrier)
        if refit:
            # A refit partner, paired both ways as a refit pairs them (execute ends the refit first: each lets go)
            x = rng.choice(self.mine)
            self.mover_set(m, ptrs=[(0x7cc, x, self.ports[x])])
            if x != m and rng.random() < 0.8:
                self.mover_set(x, ptrs=[(0x7cc, m, self.ports[m])])
            self.refits += 1
        if fn == 'execute':
            msg = o.alloc(4)
            o.u32(msg, 0x5a5a5a5a)
            a = s32(self.call(EXECUTE, ecx=pilot + base, args=(pilot, msg)) & 0xffffffff)
            out = self.order_fn(pilot, k, 18)
            self.check(w, (a, s32(o.r32(msg))), (s32(out[0] & 0xffffffff), s32(out[1] & 0xffffffff)))
        else:
            a = s32(self.call(STATUS, ecx=pilot + base, args=(pilot,)) & 0xffffffff)
            out = self.order_fn(pilot, k, 19)
            self.check(w, a, s32(out[0] & 0xffffffff))
        p.probe_mw_unit(0, None)
        self.carry_unset_order_bytes(pilot)
        key = (fn, code)
        self.carry_answers.setdefault(key, set()).add(a)

    def mover_world(self, rng):
        super().mover_world(rng)
        # (probe_mo_world points the port's MPlayer at a marker, no MultiPlayer: the test's again, as set_world left
        # it, so a queued order's roster unit is looked up in the same table on both sides)
        self.send_answers()

    def decide_call(self, rng, m, pilot, what):
        """mainDecisionTree (part 3b, MC1-153) for one to four turns, the clock on by a turn's length or less each:
        before each, the three orders (each made ready by carry_call or none) and the flags that pick one, whose
        order it follows, the current order (made ready for its status, an attack on a point, or none), the queue
        now and then, the last target (one of the units inside the map, or none) and when it was set, the brain's,
        combat's and movement's times, the side, Duh and aggressiveness; the alarms raised by alarms_round now and
        then (with its checks), else none. The brain none (its run: test_abl_run.py's), the two trees MC1-193's
        stand-ins. The answer here, the pilot and the log by the step's comparison."""
        o, p = self.o, self.probe
        if not self.inside(*self.mover_cell(m), 3) or not self.ammo_inside(m):
            return
        placed = [x for x in self.mine if self.inside(*self.mover_cell(x), 2)]
        was = self.plain_class(rng, m)
        for turn in range(rng.randrange(1, 5)):
            w = f'{what}: turn {turn}'
            unit = (0, None)
            for k, fn in ((0, 'execute'), (1, 'execute'), (2, 'execute'), (4, 'status')):
                r = self.carry_call(rng, m, pilot, w, k, fn) if rng.random() < 0.6 else None
                if r is None:
                    self.pilot_write(pilot, ORDERS[k] + 0x18, struct.pack('<i', 0x11 if k == 4 and
                                                                                rng.random() < 0.3 else 0))
                else:
                    unit = r
            self.pilot_write_pointer(pilot, PILOT_VEHICLE, m, self.ports[m])
            self.arm(rng, m)
            if rng.random() < 0.4:
                self.fill_queue(rng, pilot)
            self.pilot_write(pilot, 0xd7c, struct.pack('<i', rng.choice((0, 0, 1, 1, 2))))  # (the queue under way)
            self.pilot_write(pilot, 0x1e3c, bytes([rng.choice((0, 0, 1, 1, 2, 2, 3))]))
            self.pilot_write(pilot, 0x460, struct.pack('<3i', *(rng.choice((0, 0, 1)) for _ in range(3))))
            self.pilot_write(pilot, ALARM_PRIORITY, struct.pack('<i', rng.randrange(-2, 5)))
            if rng.random() < 0.3 and not o.r32(pilot + PILOT_RADIO):
                self.give_radio(pilot)
            now = self.clock = f32(self.clock + rng.choice((0.0, 0.1, 0.5, 1.0, 2.0)))
            o.write(SCENARIO_TIME, struct.pack('<f', now))
            times = [f32(rng.choice((now, now - 1.0, now + 1.0, now - 3.0, float('nan')))) for _ in range(3)]
            if rng.random() < 0.3:  # (none come: only a target set this moment has its weapons' status worked out)
                times = [f32(now + rng.choice((0.5, 1.0, 2.0))) for _ in range(3)]
            self.pilot_write(pilot, 0x3d0, struct.pack('<3f', *times))
            if rng.random() < 0.7:
                self.set_last_target(pilot, rng.choice(placed + [0]) if placed else 0)
            if not o.r32(pilot + 0x1e28):  # (an aimed shot at a point: as weapons_status_call)
                self.pilot_write(pilot, ORDERS[4] + 0x104, struct.pack('<i', -1))
            self.pilot_write(pilot, 0x1e2c, struct.pack('<f', f32(rng.choice((now, now, now - 0.5, float('nan'))))))
            self.pilot_write(pilot, 0x1e30, struct.pack('<3i', *(rng.choice((0, 1)) for _ in range(3))))
            self.pilot_write(pilot, 0x124, struct.pack('<f', f32(rng.choice((-1.0, -1.0, 0.0, 4.5, float('nan'))))))
            self.pilot_write(pilot, 0x68, struct.pack('<b', rng.choice((-1, -1, 0, 1, 2))))
            self.pilot_write(pilot, 0x29, struct.pack('<b', rng.choice((0, 50, 75, 100, rng.randrange(-128, 128)))))
            duh = rng.choice((0, 0, 1))
            p.probe_mw_unit(*unit)
            runs = dict(self.stack_orders)

            def decide():
                o.u32(DUH, duh)
                try:
                    return self.call(MW_DECIDE, ecx=pilot), self.mw(pilot, 85, (duh, bits(now)))
                finally:
                    o.u32(DUH, 0)

            if rng.random() < 0.25:
                self.alarms_round(rng, m, pilot, w, decide)
            else:
                recs = bytearray(o.read(pilot + ALARMS, 17 * ALARM_SIZE))
                for alarm in range(17):
                    recs[alarm * ALARM_SIZE + 1] = 0
                self.pilot_write(pilot, ALARMS, bytes(recs))
                brain_was = o.read(pilot + 0x388, 4)
                self.pilot_write(pilot, 0x388, bytes(4))
                a, out = self.with_network(rng, decide)
                self.pilot_write(pilot, 0x388, brain_was)
                self.check(f'{w}: mainDecisionTree', s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
            p.probe_mw_unit(0, None)
            client = [x for x in self.asserts if x == CLIENT_ASSERT]  # (a client's finished order: said, gone on)
            if client:
                self.asserts[:] = [x for x in self.asserts if x != CLIENT_ASSERT]
                text = ctypes.create_string_buffer(512)
                n = p.probe_ar_fatals(text)
                if n != len(client) or CLIENT_ASSERT.encode() not in text.value:
                    raise Fail(f'{w}: the original asserted client! {len(client)} times, the port {n} ({text.value!r})')
                self.decide_kinds['a client\'s finished order'] = self.decide_kinds.get('a client\'s finished order', 0) + 1
            self.carry_unset_order_bytes(pilot)
            # (an order the original made on its stack, the queue's player order, an alarm's or a general one, taken
            # on as the current order and then the last in the same call)
            if self.stack_orders[MW_EXECUTE_QUEUE] != runs[MW_EXECUTE_QUEUE]:
                for k in (1, 3, 4):
                    self.carry_order_bytes(pilot, ORDERS[k], UNSET_ORDER_BYTES[:3])
            if any(self.stack_orders[k] != runs[k] for k in (MW_SET_ALARM_ORDER, MW_SET_GENERAL)):
                for k in (3, 4):
                    code = struct.unpack('<i', o.read(pilot + ORDERS[k] + 0x18, 4))[0]
                    self.carry_order_bytes(pilot, ORDERS[k], unset_order_bytes(code))
            self.sync_goals(pilot, w)  # (an order's move goal on the ground, within a tolerance)
            self.compare_pilot(pilot, w)
        if was is not None:
            self.mover_set(m, [(4, struct.pack('<i', was))])

    def plain_class(self, rng, m):
        """A plain mover of class 4 given class 2, 3 or 8 on both sides for a round that runs the trees: the movement
        tree reads an elemental's +0x8cc, past a plain mover's 0x8a0 bytes. The class to put back, or None."""
        c = self.o.r32(m + 4)
        if c != 4 or self.real_class_4(m):
            return None
        self.mover_set(m, [(4, struct.pack('<i', self.tree_class(rng, m)))])
        return c

    def tree_class(self, rng, m):
        """2, 3 or 8 for a plain mover in a round that runs the trees: 3 only with no refit partner (+0x7cc), since an
        order carried out for a class 3 unit with one clears a ground vehicle's +0x8cc (0x6c6061), past these 0x8a0
        bytes."""
        return rng.choice((2, 3, 8) if not self.o.r32(m + 0x7cc) else (2, 2, 8))

    def trees_call(self, rng, m, pilot, what):
        """updateActions with both trees (MC1-193) for one to eight turns, the clock on each: before each, the current
        order (none, a move, a way path, 0xb, a withdrawal, an attack on a unit or a point) given now or long ago,
        its attack type, kind (a ram now and then), aim and range; the last target (one of the units inside the
        map, or none), the attack radius, the weapons' status (+0x45c and the cells), the ammo, the move orders' goal
        (none, a place, a unit moved from where it was or not), the yield, wait and reroute times, the long route's
        step, both trees' times, the pursue and debug flags, the units' range and weapon times. The pilot by
        compare_pilot after each turn."""
        o, p = self.o, self.probe
        R, C = self.mover_cell(m)
        if not self.inside(R, C, 3) or not self.ammo_inside(m):
            return
        placed = [x for x in self.mine if self.inside(*self.mover_cell(x), 2)]
        # (a plain mover's class drawn each turn from 2, 3 and 8, put back after: the trees switch on it, and the
        # movement tree reads an elemental's +0x8cc for class 4, past a plain mover's 0x8a0 bytes)
        was = o.r32(m + 4) if not self.real_class_4(m) else None
        cur = ORDERS[4]
        for turn in range(rng.randrange(1, 9)):
            w = f'{what}: turn {turn}'
            self.pilot_write_pointer(pilot, PILOT_VEHICLE, m, self.ports[m])
            if was is not None:
                self.mover_set(m, [(4, struct.pack('<i', self.tree_class(rng, m)))])
            self.arm(rng, m)
            if rng.random() < 0.3 and not o.r32(pilot + PILOT_RADIO):
                self.give_radio(pilot)
            now = self.clock = f32(self.clock + rng.choice((0.0, 0.25, 1.0, 5.0, 31.0)))
            o.write(SCENARIO_TIME, struct.pack('<f', now))
            code = rng.choice((0, 0, 2, 3, 6, 7, 0xb, 0x13, 0x10, 0x10, 0x10, 0x11, 0x11, 1))
            self.pilot_write(pilot, cur + 0x18, struct.pack('<i', code))
            self.pilot_write(pilot, cur + 4, struct.pack('<f', f32(now - rng.choice((0.0, 5.0, 29.0, 31.0, 100.0)))))
            others = [x for x in placed if x != m]
            target = rng.choice(others * 2 + placed + [0, 0]) if placed else 0
            if rng.random() < 0.8:
                self.set_last_target(pilot, target)
            target = o.r32(pilot + 0x1e28)
            # (a ram at a point: the original's hooked at 0x6a6060, as the port's FIX (A))
            self.pilot_write(pilot, cur + 0xf8, struct.pack('<4i', rng.choice((1, 1, 2, 3)),
                                                           rng.choice((0, 0, 1, 2)),
                                                           rng.choice((-4, -3, -2, -2, -1, 0, 1, 2, 5)),
                                                           rng.randrange(-2, 9) if target else -1))
            self.pilot_write(pilot, 0x2bc, struct.pack('<f', f32(rng.choice((0.0, 50.0, 200.0, 1000.0, 1e6, float('nan'))))))
            self.pilot_write(pilot, 0x1e30, struct.pack('<3i', *(rng.choice((0, 1)) for _ in range(3))))
            self.pilot_write(pilot, 0x1e58, struct.pack('<i', rng.choice((0, 0, 1))))
            self.pilot_write(pilot, 0x1e44, struct.pack('<i', rng.choice((0, 0, 1, 3))))
            self.pilot_write(pilot, 0x1e14, struct.pack('<f', f32(rng.uniform(0, 100))))
            self.pilot_write(pilot, 0x1e2c, struct.pack('<f', f32(rng.choice((now, now - 0.5, float('nan'))))))
            weapons = o.read(m + 0x119, 1)[0] if o.r32(m + 0x114) else 0
            cells = [rng.choice((-6, -5, -4, -3, -2, -1, -1, 0, 1, 1, 2)) for _ in range(min(weapons, 36))]
            mode = rng.random()
            if mode < 0.3:
                cells = [rng.choice((-1, -4, -6, 1)) for _ in cells]
            elif mode < 0.55:  # (none held back: every weapon ready)
                cells = [rng.choice((-2, -3, -5, 0, 1, 2)) for _ in cells]
            self.pilot_write(pilot, 0x3dc, struct.pack(f'<{len(cells)}i', *cells))
            self.pilot_write(pilot, 0x45c, struct.pack('<i', rng.choice((-5, -3, -3, -2, -1, 0, 0, 0, 0, 0, 1, 2, 4))))
            times = [f32(rng.choice((now, now - 1.0, now + 1.0, float('nan')))) for _ in range(2)]
            self.pilot_write(pilot, 0x3d4, struct.pack('<2f', *times))
            point = self.point_near(rng, R, C, rng.choice((1, 3, 12)))
            self.pilot_write(pilot, 0x1de4, struct.pack('<3f', *point))
            self.pilot_write(pilot, 0x1df4, struct.pack('<i', rng.choice((0, 1, 1))))
            # the move orders: the goal (none, a place, a unit), where the unit stood, the timers, the long route
            kind = rng.choice(('none', 'none', 'place', 'unit', 'unit'))
            follow = target if target and rng.random() < 0.7 else (rng.choice(placed) if placed else 0)
            if kind == 'unit' and follow:
                # (the goal's part id: these movers' is -1, which reads as no goal)
                part = o.r32(follow + 0xc)
                self.pilot_write(pilot, 0xda4, struct.pack('<I', part if part not in (0, 0xffffffff) else 0x2710))
                self.pilot_write_pointer(pilot, 0xda8, follow, self.ports[follow])
                pos = self.point_near(rng, *self.mover_cell(follow), rng.choice((0, 0, 1, 3)))
                if rng.random() < 0.3:  # (where it stood just inside or past the 50 it may move)
                    x, y, z = struct.unpack('<3f', o.read(follow + 0x18, 12))
                    pos = (f32(x + rng.choice((45.0, 49.5, 50.5, 55.0))), y, z)
                self.pilot_write(pilot, 0xdac, struct.pack('<3f', *pos))
                if follow == target and rng.random() < 0.7:
                    # (kept as the target: the combat tree drops one past the attack radius outside a fight)
                    self.pilot_write(pilot, 0x2bc, struct.pack('<f', 1e6))
            else:
                self.pilot_write(pilot, 0xda4, struct.pack('<i', -1 if kind == 'none' else 0))
                self.pilot_write_pointer(pilot, 0xda8, 0, None)
            self.pilot_write(pilot, 0x1db4, struct.pack('<f', f32(rng.choice((-1.0, -1.0, now - 31.0, now - 5.0, float('nan'))))))
            self.pilot_write(pilot, 0x1dc0, struct.pack('<i', rng.choice((0, 0, 1))))
            self.pilot_write(pilot, 0x1dc4, struct.pack('<f', f32(rng.choice((-1.0, -1.0, now - 0.5, now + 1.0)))))
            self.pilot_write(pilot, 0x1dcc, struct.pack('<f', f32(rng.choice((-1.0, -1.0, now + 1.0)))))
            steps = o.read(pilot + 0x1da8, 1)[0]
            if steps and rng.random() < 0.3:
                self.pilot_write(pilot, 0xe83, bytes([2]))
                self.pilot_write(pilot, 0x1da9, bytes([rng.randrange(steps)]))
            # (the unit's range worked out before or after the target's weapons)
            self.mover_set(m, [(0x1b8, struct.pack('<f', f32(rng.choice((now, now - 1.0, now + 1.0)))))])
            if target and target in self.ports:
                self.mover_set(target, [(0x1b4, struct.pack('<f', f32(rng.choice((now, now - 0.5, now + 0.5)))))])
            # a target destroyed or disabled now and then (put back after)
            status = None
            if target and target in self.ports and rng.random() < 0.15:
                status = o.read(target + 0x30, 4)
                self.mover_set(target, [(0x30, struct.pack('<i', rng.choice((1, 2))))])
            # a target not a mover now and then (its class, put back after): the trees then skip the range times
            target_class = None
            if target and target != m and target in self.ports and rng.random() < 0.1:
                target_class = o.read(target + 4, 4)
                self.mover_set(target, [(4, struct.pack('<i', rng.choice((5, 6, 7))))])
            # the unit captured now and then (+0x5c bit 8, put back after): updateActions drops the order and target
            flags = o.read(m + 0x5c, 1)[0]
            if rng.random() < 0.1:
                self.mover_set(m, [(0x5c, bytes([flags | 8]))])
            # the range it had (+0x14c): 0 or NaN, which calcOptimalRange's none answers unchanged, or not
            if rng.random() < 0.5:
                self.mover_set(m, [(0x14c, struct.pack('<f', rng.choice((0.0, float('nan')))))])
            # a fight in its fire band now and then: a fight's order (no ram), pursuing, the movement time come, no
            # reroute or yield, the goal none or the target where it stood, the target kept
            focus = rng.random() < 0.35
            if focus:
                self.pilot_write(pilot, cur + 0x18, struct.pack('<i', 0x10 if target else 0x11))
                self.pilot_write(pilot, cur + 0xfc, struct.pack('<i', rng.choice((0, 1))))
                self.pilot_write(pilot, 0x1df4, struct.pack('<i', 1))
                self.pilot_write(pilot, 0x3d8, struct.pack('<f', f32(now - 1.0)))
                self.pilot_write(pilot, 0x1db4, struct.pack('<f', -1.0))
                self.pilot_write(pilot, 0x1dc4, struct.pack('<f', -1.0))
                self.pilot_write(pilot, 0x2bc, struct.pack('<f', 1e6))
                self.pilot_write(pilot, 0x45c, struct.pack('<i', rng.choice((0, 0, 0, -3, 1))))
                if target and rng.random() < 0.5:
                    part = o.r32(target + 0xc)
                    self.pilot_write(pilot, 0xda4, struct.pack('<I', part if part not in (0, 0xffffffff) else 0x2710))
                    self.pilot_write_pointer(pilot, 0xda8, target, self.ports[target])
                    self.pilot_write(pilot, 0xdac, o.read(target + 0x18, 12))
                else:
                    self.pilot_write(pilot, 0xda4, struct.pack('<i', -1))
                    self.pilot_write_pointer(pilot, 0xda8, 0, None)
            # the unit inside its fire band now and then: its optimal range (+0x14c, the order's range -1) the
            # distance to the goal (GameObject::distanceFrom's), give or take the band's half-width at random
            if focus or rng.random() < 0.5:
                goal = struct.unpack('<2f', o.read(target + 0x18, 8)) if target else point[:2]
                at = struct.unpack('<2f', o.read(m + 0x18, 8))
                mpwu = struct.unpack('<f', o.read(METERS_PER_WORLD_UNIT, 4))[0]
                slack = 2.0 * mpwu * struct.unpack('<f', o.read(METERS_PER_VERTEX, 4))[0]
                d = math.sqrt((at[0] - goal[0]) ** 2 + (at[1] - goal[1]) ** 2) * mpwu
                self.mover_set(m, [(0x14c, struct.pack('<f', f32(d + slack * rng.choice((0.0, 0.0, 0.5, -0.5, 1.5)))))])
                self.pilot_write(pilot, cur + 0x100, struct.pack('<i', -1))
            # a bridge under the unit, or on its path's next steps, now and then (put back after)
            tiles = []
            op = o.r32(m + 0x3c)
            if op and rng.random() < 0.4:
                spots = [(s32(o.r32(op + 4)), s32(o.r32(op + 8)))]
                path0 = o.r32(pilot + PILOT_PATHS)
                if path0 and s32(o.r32(path0 + 0x18)) > 0 and rng.random() < 0.9:
                    spots = [] if rng.random() < 0.8 else spots
                    i = s32(o.r32(path0 + 0x20)) + rng.randrange(3)
                    if 0 <= i < s32(o.r32(path0 + 0x1c)):
                        spots.append(struct.unpack('<2h', o.read(path0 + 0x28 + 0x1c * i, 4)))
                self.set_flags(rng, 0.5, None)
                for r, c in spots:
                    # (only a tile in an area: on one in none the original reads the record before the table,
                    # movementDecisionTree's FIX (A) at 0x6a5e7d)
                    if 0 <= r < self.height and 0 <= c < self.width and self.area_of(r, c) >= 0:
                        at = o.r32(self.gm) + 8 * (r * self.width + c) + 4
                        was_word = o.r32(at)
                        word = (was_word & ~0x7f) | rng.choice((37, 38, 39, 40, 55, 56, 57, 58))
                        o.u32(at, word)
                        p.probe_sh_set_cell(r * self.width + c, word)
                        tiles.append((r * self.width + c, at, was_word))
                        k = self.area_of(r, c)
                        if rng.random() < 0.5 and not self.closed[k]:  # (a blown bridge more often)
                            self.set_record(self.area_table + k * AREA_SIZE + AREA_CLOSED, struct.pack('<i', 1))
                            self.closed[k] = 1
                if rng.random() < 0.8:
                    self.pilot_write(pilot, 0x1dc4, struct.pack('<f', f32(now - 0.5)))
            p.probe_mw_unit(0, None)
            runs = dict(self.stack_orders)
            self.with_network(rng, lambda: (self.call(MW_UPDATE_ACTIONS, ecx=pilot), self.mw(pilot, 88, (bits(now),))))
            for index, at, word in reversed(tiles):
                o.u32(at, word)
                p.probe_sh_set_cell(index, word)
            if status is not None:
                self.mover_set(target, [(0x30, status)])
            if target_class is not None:
                self.mover_set(target, [(4, target_class)])
            self.mover_set(m, [(0x5c, bytes([flags]))])
            self.carry_unset_order_bytes(pilot)
            if any(self.stack_orders[k] != runs[k] for k in (MW_SET_ALARM_ORDER, MW_SET_GENERAL)):
                for k in (3, 4):
                    c = struct.unpack('<i', o.read(pilot + ORDERS[k] + 0x18, 4))[0]
                    self.carry_order_bytes(pilot, ORDERS[k], unset_order_bytes(c))
            self.trees_kinds[code] = self.trees_kinds.get(code, 0) + 1
            self.sync_goals(pilot, w)
            self.compare_pilot(pilot, w)
        if was is not None:
            self.mover_set(m, [(4, struct.pack('<i', was))])

    def arm(self, rng, m):
        """The unit's weapons for calcWeaponsStatus, on both sides: its longest-range weapon one of them (none now
        and then), each weapon broken or not and ready by now or later, and its master part's missile type (shots
        from the ammo totals, or none needed) and ranges drawn."""
        o, p = self.o, self.probe
        table, port = o.r32(COMPONENTS), p.probe_mc_list()
        inv = o.r32(m + 0x114)
        other, weapons = o.read(m + 0x118, 2) if inv else (0, 0)
        if not weapons:
            return
        longest = other + rng.randrange(weapons) if rng.random() < 0.85 else 0xff
        self.mover_set(m, [(0x140, bytes([longest]))])
        now = self.clock
        ammo = o.r32(m + 0x11c)
        if ammo and rng.random() < 0.8:  # (type 0's shots left and most: its ammo level about the two limits)
            most = rng.choice((10, 20, 50, 100, 0))
            left = int(most * rng.choice((0.0, 0.1, 0.2, 0.3, 0.45, 0.5, 0.8, 1.0))) if most else rng.choice((0, 3))
            for k, v in ((1, rng.choice((left, left, left, -1))), (2, most)):
                o.u32(ammo + 4 * k, u(v))
                p.probe_el_set_ammo_word(self.ports[m], k, v)
        for i in range(other, other + weapons):
            if rng.random() < 0.5:
                continue
            item = bytearray(o.read(inv + 0x1c * i, 0x18))
            if item[0] < COMPONENT_COUNT:
                ranges = sorted(f32(x) for x in (rng.choice((0.0, 0.0, 20.0)), rng.uniform(30, 200),
                                                 rng.uniform(150, 400), rng.uniform(300, 900)))
                v = bytes([rng.choice((0, 0, 1, 2))]) + o.read(table + 0x84 * item[0] + 0x65, 3) + \
                    struct.pack('<4f', *ranges)
                o.write(table + 0x84 * item[0] + 0x64, v)
                ctypes.memmove(port + 0x84 * item[0] + 0x64, v, len(v))
            struct.pack_into('<i', item, 4, rng.choice((0, 0, 0, 1)))
            struct.pack_into('<f', item, 0x10, f32(rng.choice((0.0, now, now - 1.0, now + 1.0, now + 0.25))))
            o.write(inv + 0x1c * i, bytes(item))
            p.probe_el_set_item(self.ports[m], i, bytes(item))

    def ammo_inside(self, m):
        """Whether a weapon's ammo level reads inside the original's memory: no weapons, or ammo totals (none: the
        original reads near address 0, test_warrior_bounds.cpp's)."""
        return not (self.o.r32(m + 0x114) and self.o.read(m + 0x119, 1)[0]) or self.o.r32(m + 0x11c) != 0

    def weapons_status_call(self, rng, m, pilot, w):
        """calcWeaponsStatus on its own: a target (one of the units inside the map), a point or neither, the
        current order a fight's or not, the aggressiveness at random; the status into +0x3dc as the tree has it."""
        o = self.o
        R, C = self.mover_cell(m)
        if not self.inside(R, C, 3) or not self.ammo_inside(m):
            return
        self.pilot_write_pointer(pilot, PILOT_VEHICLE, m, self.ports[m])
        self.arm(rng, m)
        placed = [x for x in self.mine if self.inside(*self.mover_cell(x), 2)]
        for _ in range(3):  # (a few targets and points a round)
            target = rng.choice(placed) if placed and rng.random() < 0.6 else 0
            point = self.point_near(rng, R, C, rng.choice((1, 2, 3, 3, 12)))
            given = 1 if rng.random() < 0.7 else 0
            self.pilot_write(pilot, ORDERS[4] + 0x18, struct.pack('<i', rng.choice((0, 0x10, 0x11, 2))))
            # (an aimed shot at a point, any aim but -1: the original reads the class of no target (0x68c95f),
            # attackChanceExact's FIX (A))
            aim = rng.randrange(-2, 9) if target else -1
            self.pilot_write(pilot, ORDERS[4] + 0x104, struct.pack('<i', aim))
            self.pilot_write(pilot, 0x29, struct.pack('<b', rng.choice((0, 50, 75, 100, 100, 127, rng.randrange(-128, 128)))))
            for combat in (0, 1, 2):  # getAggressiveness on its own (a fight's order or not)
                a = self.call(MW_AGGRESSIVENESS, ecx=pilot, args=(combat,))
                self.check(f'{w}: getAggressiveness({combat})', s32(a & 0xffffffff),
                           s32(self.mw(pilot, 87, (combat,))[0] & 0xffffffff))
            pt = o.alloc(12)
            o.write(pt, struct.pack('<3f', *point))
            a = self.call(MW_WEAPONS_STATUS, ecx=pilot, args=(target, pilot + 0x3dc, pt if given else 0))
            out = self.mw(pilot, 86, (self.o2p[target] if target else 0, given, *(bits(v) for v in point)))
            self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
            self.weapons_answers[s32(a & 0xffffffff)] = self.weapons_answers.get(s32(a & 0xffffffff), 0) + 1

    def carry_delay(self, rng, code, now):
        """An order's time (+0x4) chosen for the test built on this one, or None."""
        return None

    def real_class_4(self, a):
        """Whether the class 4 object is a whole elemental (the plain movers here are not)."""
        return False

    def order_fn(self, pilot, k, fn, a=()):
        """The port's order k's function fn (probe_mw_order) with a's words: its out words."""
        out = (U64 * 4)()
        self.probe.probe_mw_order(self.o2p[pilot], k, fn, (U64 * 8)(*[x & 0xffffffffffffffff for x in a]), out)
        return out

    def target_call(self, rng, pilot, w):
        """getLastTarget (its target's state and the pilot's flags at random), setLastTarget, clearAttackOrders,
        _AttackOrders::init."""
        k = rng.randrange(4)
        if k == 0:
            if rng.random() < 0.5:
                self.set_last_target(pilot, rng.choice(self.mine + [0]))
            self.pilot_write(pilot, 0x1e30, struct.pack('<3i', *(rng.choice((0, 1)) for _ in range(3))))
            if rng.random() < 0.3:
                self.pilot_write(pilot, ORDER_CODE, struct.pack('<i', rng.choice((0x10, 0x11))))
            a = self.call(MW_GET_LAST_TARGET, ecx=pilot) & 0xffffffff
            out = self.mw(pilot, 40)
            self.check(w, a, self.pilot_pointer(out[0]))
        elif k == 1:
            t = rng.choice(self.mine + [0])
            a = [rng.choice((0, 1)), rng.choice((0, 1, 2))]
            self.call(MW_SET_LAST_TARGET, ecx=pilot, args=(t, *a))
            self.mw(pilot, 41, (self.o2p[t] if t else 0, *a))
        elif k == 2:
            self.call(MW_CLEAR_ATTACK, ecx=pilot)
            self.mw(pilot, 42)
        else:
            self.call(AO_INIT, ecx=pilot + 0x1dd4)
            self.mw(pilot, 43)

    def radio_call(self, rng, pilot, w):
        """radioMessage, a few times: a radio or none, the pilot's state and unit, the times it last said each, in a
        network game now and then (the server sends it on: addRadioChunk, logged)."""
        for i in range(4):
            self.radio_once(rng, pilot)
            self.compare_pilot(pilot, f'{w}: radio {i}')  # (the next round's times overwrite these)

    def radio_once(self, rng, pilot):
        o = self.o
        if rng.random() < 0.7 and not o.r32(pilot + PILOT_RADIO):
            self.give_radio(pilot)
        if rng.random() < 0.5:
            self.pilot_write(pilot, 0x34, struct.pack('<i', rng.choice((0, 0, 0, 1, 2))))
        if rng.random() < 0.4 and self.mine:  # (a unit of its own, the player's or not: underHomeCommand)
            m = rng.choice(self.mine)
            self.pilot_write_pointer(pilot, PILOT_VEHICLE, m, self.ports[m])
            self.mover_set(m, fields=[(0x1d8, struct.pack('<i', rng.choice((-1, 0, 0, 3))))])
        timed = rng.random() < 0.5
        if timed:
            now = self.clock
            t = lambda: f32(rng.choice((0.0, now, now - 9.5, now - 10.0, now - 14.5, now - 15.0, now - 16.0,
                                        now - 19.5, now - 20.0, now - 25.0, -100.0)))
            last = rng.choice((0x14, 0x17, 11, 15, 0x1d, 3, -2, rng.randrange(-3, 0x28)))
            self.pilot_write(pilot, 0x40, struct.pack('<fiifif', t(), rng.choice((0, 1)), rng.choice((0, 1)), t(),
                                                      last, rng.randrange(0, 5)))
            self.pilot_write(pilot, 0x58, struct.pack('<f', t()))
        msg = rng.choice((-1, -2, 0, 3, 0x14, 0x17, 0x22, 0x23, 11, 15, 0x1d, 0x27, 0x28, rng.randrange(-5, 0x2a)))
        if timed and rng.random() < 0.5:  # (the two that wait, near their times)
            msg = rng.choice((0x14, 0x17))
        send = rng.choice((0, 1))
        self.with_network(rng, lambda: (self.call(MW_RADIO, ecx=pilot, args=(u(msg), send)),
                                        self.mw(pilot, 45, (u(msg), send))))

    def fill_queue(self, rng, pilot):
        """The pilot's queue (none now and then) with a count of 0 to 16 (a negative byte now and then) and that
        many orders and the place after them (removeQueuedTacOrder's last move reads it), on both sides; kept inside
        TacOrderQueue (past its end: test_warrior_bounds.cpp)."""
        o = self.o
        if rng.random() < 0.1:
            self.set_queued(pilot, 1)
            return
        q = o.r32(pilot + PILOT_QUEUE)
        if not q:  # (a queue given: enableTacOrderQueue's, the last slice now and then)
            if s32(o.r32(TAC_ORDER_QUEUE_POS)) > 2000 - 16 or rng.random() < 0.2:
                pos = rng.choice((2000 - 16, rng.randrange(0, 2000 - 16)))
                o.u32(TAC_ORDER_QUEUE_POS, pos)
                self.set_pilot_globals({8: pos})
            self.call(MW_ENABLE_QUEUE, ecx=pilot)
            self.mw(pilot, 30)
            q = o.r32(pilot + PILOT_QUEUE)
        if not q:
            return
        i = (q - TAC_ORDER_QUEUE) // 0x18
        n = rng.choice((0, 0, 0, 1, 1, 2, 3, 5, 15, 16, rng.randrange(17)))
        n = min(n, 2000 - i - 1)
        data = b''.join(self.queued_entry(rng) for _ in range(n + 1))
        o.write(q, data)
        self.probe.probe_mw_queue(i, n + 1, data, None)
        count = rng.choice((n, n, n, 0x80 | rng.randrange(0x80))) if n else 0
        self.pilot_write(pilot, PILOT_QUEUED, bytes([count]))

    def queue_order(self, rng, pilot):
        """The pilot's queue, as peekQueuedTacOrder finds it, on both sides: no queue (1), empty (2), or an order
        first in it (0): its id, first way point and packed words (docs/pilots.md, "Packing an order"; a move, an
        attack on a roster unit, a place or none, so unpack reaches no object list)."""
        answer = rng.choice((0, 0, 0, 2, 1))
        self.set_queued(pilot, answer, self.queued_entry(rng))

    def queued_entry(self, rng):
        point = tuple(f32(rng.uniform(-3000, 3000)) for _ in range(3))
        code = rng.choice((2, 2, 3, 0, 4, 0x1f, 0x13))
        w0 = code | rng.getrandbits(27) << 5
        R, C = rng.randrange(self.height * 3), rng.randrange(self.width * 3)
        t = R << 10 | C if code in (2, 4, 0x1f) else rng.getrandbits(20) << 2  # (an object: a roster unit's)
        w1 = (t << 9 | rng.getrandbits(9)) & 0xffffffff
        return struct.pack('<I3f2I', rng.getrandbits(32), *point, w0, w1)

    def set_init_way_path(self, v):
        o = self.o
        o.u32(INIT_WAY_PATH, v)
        self.set_pilot_globals({7: v})

    def order_call(self, rng, pilot, what):
        """A tactical order's function (k: tacOrder 0 to 2, lastTacOrder, curTacOrder), the ported subset."""
        o = self.o
        k = rng.randrange(5)
        t = pilot + ORDERS[k]
        fn = rng.choice(tuple(range(18)) + (16,) * 3)
        w = f'{what} order {k} fn {fn}'
        self.pilot_calls[f'order{fn}'] = self.pilot_calls.get(f'order{fn}', 0) + 1
        if fn >= 8:
            return self.order_call_2a(rng, pilot, k, fn, w)
        out = (U64 * 4)()
        a = [0] * 8
        if fn == 0:
            self.call(TO_INIT, ecx=t)
        elif fn == 1:
            a[:3] = [rng.randrange(0, 3), rng.choice((0, 2, 3, 0x13, rng.randrange(0x20))), rng.randrange(-1, 2)]
            self.call(TO_INIT3, ecx=t, args=tuple(u(x) for x in a[:3]))
        elif fn == 2:
            a[0] = rng.choice((rng.randrange(15), 14))  # (outside the 15: FIX (A), tests/test_warrior_bounds.cpp)
            if 0 <= a[0] < 15 and rng.random() < 0.5:
                v = tuple(f32(rng.uniform(-3000, 3000)) for _ in range(3))
                self.pilot_write(pilot, ORDERS[k] + 0x24 + 12 * a[0], struct.pack('<3f', *v))
            at = o.alloc(12)
            self.call(TO_GET_WAY_POINT, ecx=t, args=(at, a[0]))
        elif fn == 3:
            v = tuple(f32(rng.uniform(-3000, 3000)) for _ in range(3))
            a[:4] = [rng.randrange(15)] + [bits(x) for x in v]
            self.call(TO_SET_WAY_POINT, ecx=t, args=tuple(a[:4]))
        elif fn in (4, 5):
            if rng.random() < 0.5:
                self.pilot_write(pilot, ORDERS[k] + 0x18, struct.pack('<i', rng.choice((1, 2, 3, 4, 5, 6, 7, 8, 0x13))))
            r = self.call(TO_IS_MOVE if fn == 4 else TO_IS_WAY_PATH, ecx=t)
        elif fn == 6:
            a[0] = rng.randrange(5)
            self.call(TO_COPY, ecx=pilot + ORDERS[a[0]], args=(t,))
        else:
            self.call(TO_DESTROY, ecx=t)
        self.probe.probe_mw_order(self.o2p[pilot], k, fn, (U64 * 8)(*[x & 0xffffffffffffffff for x in a]), out)
        if fn == 2:
            self.compare_vector(w, at, out, 1)
        elif fn in (4, 5):
            self.check(w, s32(r & 0xffffffff), s32(out[0] & 0xffffffff))

    def port_order(self, pilot, k, fn, a=()):
        out = (U64 * 4)()
        a = list(a) + [0] * (8 - len(a))
        self.probe.probe_mw_order(self.o2p[pilot], k, fn, (U64 * 8)(*[x & 0xffffffffffffffff for x in a]), out)
        return out

    def order_call_2a(self, rng, pilot, k, fn, w):
        """Part 2a's TacticalOrder functions (MC1-98) on order k: operator=, initWayPath, addWayPoint, setId,
        getParamData, pack, unpack, setGroupFlag, getGroup and the getters."""
        o = self.o
        base = ORDERS[k]
        t = pilot + base
        if fn == 8:
            j = rng.randrange(5)
            self.call(TO_ASSIGN, ecx=t, args=struct.unpack('<78I', o.read(pilot + ORDERS[j], 0x138)))
            self.port_order(pilot, k, 8, (j,))
        elif fn == 9:
            n = rng.choice((0, 1, 2, 5, 15, rng.randrange(16)))  # (past 15: FIX (A), the bounds test's)
            pts = [(tuple(f32(rng.uniform(-3000, 3000)) for _ in range(3)), rng.choice((0, 1, 1, 7))) for _ in range(n)]
            first, nxt = 0, 0
            for v, run in reversed(pts):
                node = o.alloc(0x14)
                o.write(node, struct.pack('<3fiI', *v, run, nxt))
                first = nxt = node
            nodes = [LocationNode() for _ in pts]
            for i, (v, run) in enumerate(pts):
                nodes[i].x, nodes[i].y, nodes[i].z, nodes[i].runFlag = *v, run
                nodes[i].nextNode = ctypes.addressof(nodes[i + 1]) if i + 1 < n else None
            self.call(TO_INIT_WAY_PATH, ecx=t, args=(first,))
            self.port_order(pilot, k, 9, (ctypes.addressof(nodes[0]) if n else 0,))
        elif fn == 10:
            if s32(o.r32(t + 0x1c)) >= 15 or s32(o.r32(t + 0x1c)) < 0:
                self.pilot_write(pilot, base + 0x1c, struct.pack('<i', rng.randrange(15)))
            v = [bits(f32(rng.uniform(-3000, 3000))) for _ in range(3)]
            run = rng.choice((0, 1, 1, 0x80, 0xff))
            self.call(TO_ADD_WAY_POINT, ecx=t, args=(*v, run))
            self.port_order(pilot, k, 10, (*v, run))
        elif fn == 11:
            if rng.random() < 0.8:
                self.pilot_write(pilot, base, bytes(4))  # (a set id: the assert, said and gone on from)
            if rng.random() < 0.3:
                self.pilot_write(pilot, 0xd88, struct.pack('<i', rng.choice((0xff, 0xfe, 0, 1, rng.randrange(256)))))
            self.call(TO_SET_ID, ecx=t, args=(pilot,))
            self.port_order(pilot, k, 11)
        elif fn == 12:
            self.random_order_fields(rng, pilot, base)
            at, ct = o.alloc(4 + 14 * 4), (I32 * 15)()
            o.write(at, bytes(4 + 14 * 4))
            timed = rng.random() < 0.7
            a = self.call(TO_PARAM_DATA, ecx=t, args=(at if timed else 0, at + 4))
            out = self.port_order(pilot, k, 12, (ctypes.addressof(ct) if timed else 0, ctypes.addressof(ct) + 4))
            self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
            self.check(f'{w}: the numbers', o.read(at, 4 + 14 * 4).hex(), bytes(ct).hex())
        elif fn == 13:
            self.random_order_fields(rng, pilot, base)
            code = s32(o.r32(t + 0x18))
            if code in OBJECT_CODES and not o.r32(t + 0x11c) or code == 0xa and rng.random() < 0.5:
                m = rng.choice(self.mine)  # (an object order needs its target: none is FIX (A))
                self.pilot_write_pointer(pilot, base + 0x11c, m, self.o2p[m])
            a = self.call(TO_PACK, ecx=t, args=(0, 0))
            out = self.port_order(pilot, k, 13)
            self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
        elif fn == 14:
            entry = self.queued_entry(rng)
            words = entry[16:24]
            if rng.random() < 0.2:  # (a point: its height from the ground)
                R, C = rng.randrange(self.height * 3), rng.randrange(self.width * 3)
                words = struct.pack('<2I', 0x11 | rng.getrandbits(27) << 5, ((R << 10 | C) << 9 | rng.getrandbits(9)) & 0xffffffff)
            self.pilot_write(pilot, base + 0x130, words)
            a = self.with_network(rng, lambda: (self.call(TO_UNPACK, ecx=t), self.port_order(pilot, k, 14)))
            self.check(w, s32(a[0] & 0xffffffff), s32(a[1][0] & 0xffffffff))
        elif fn == 15:
            a = [rng.choice((rng.randrange(12), rng.randrange(-40, 40))), rng.choice((0, 1, 2))]
            self.call(TO_SET_GROUP_FLAG, ecx=t, args=tuple(u(x) for x in a))
            self.port_order(pilot, k, 15, a)
        elif fn == 16:
            at, ct = o.alloc(13 * 4), (P * 13)()
            for _ in range(4):  # (cheap; a point index of 12 to 14 reads the next commander's row: the table is flat)
                point = rng.choice((0xf, 0xf, rng.randrange(15), rng.randrange(12, 15)))
                self.pilot_write(pilot, base + 0x129, bytes([point]))
                if rng.random() < 0.5:
                    self.pilot_write(pilot, base + 0x12c, struct.pack('<i', rng.getrandbits(12)))
                c = rng.randrange(7)
                o.write(at, bytes(13 * 4))
                ctypes.memset(ct, 0, ctypes.sizeof(ct))

                def both():
                    a = self.call(TO_GET_GROUP, ecx=t, args=(c, at, at + 12 * 4, 0))
                    return a, self.port_order(pilot, k, 16, (c, ctypes.addressof(ct), ctypes.addressof(ct) + 12 * 8))
                a, out = self.with_network(rng, both, 12 <= point <= 14)
                self.check(w, s32(a & 0xffffffff), s32(out[0] & 0xffffffff))
                self.check(f'{w}: the movers', [o.r32(at + 4 * i) for i in range(13)],
                           [self.pilot_pointer(v or 0) for v in ct])
                if 12 <= point <= 14 and o.r32(at + 12 * 4):
                    self.next_row_points += 1
        else:
            for _ in range(4):  # (cheap: a few codes and targets a call)
                if rng.random() < 0.8:
                    code = rng.choice((0x10, 0x10, 4, 4, 5, 5, 0x11, 2, rng.randrange(0x20)))
                    self.pilot_write(pilot, base + 0x18, struct.pack('<i', code))
                if rng.random() < 0.6:
                    self.pilot_write(pilot, base + 0xfc, struct.pack('<i', rng.choice((2, 2, 0, 1, 3))))
                if rng.random() < 0.4:  # (unitOrder: isGroupOrder answers it as it is)
                    self.pilot_write(pilot, base + 0x10, struct.pack('<i', rng.choice((0, 1, 1, -1, 7))))
                if rng.random() < 0.6:
                    m = rng.choice(self.mine + self.mine + [0])
                    self.pilot_write_pointer(pilot, base + 0x11c, m, self.o2p[m] if m else None)
                ram = rng.choice((0, 1))
                got = self.call(TO_JUMP_TARGET if ram else TO_RAM_TARGET, ecx=t) & 0xffffffff
                out = self.port_order(pilot, k, 17, (ram,))
                self.check(f'{w}: target', got, self.pilot_pointer(out[0]))
                for i, addr in enumerate((TO_IS_GROUP, TO_IS_COMBAT, TO_IS_JUMP)):
                    self.check(f'{w}: test {i}', s32(self.call(addr, ecx=t) & 0xffffffff),
                               s32(out[1 + i] & 0xffffffff))

    def random_order_fields(self, rng, pilot, base):
        """An order's fields at random, as getParamData and pack read them (both sides alike)."""
        if rng.random() < 0.3:
            return
        if rng.random() < 0.6:  # (the codes getParamData reads more of, most of the time)
            code = rng.choice((2, 3, 10, 0x10))
        else:
            code = rng.choice((0x11, 4, 5, 0x15, 0x17, 0, 1, rng.randrange(0x20)))
        w = lambda: rng.choice((0, 0, 1, 1, 2, 3))
        self.pilot_write(pilot, base + 0x18, struct.pack('<i', code))
        v = tuple(f32(rng.uniform(-3000, 3000)) for _ in range(3))
        self.pilot_write(pilot, base + 0x24, struct.pack('<3f', *v))
        self.pilot_write(pilot, base + 0xd8, bytes([w()]))
        self.pilot_write(pilot, base + 0xe8, struct.pack('<7i', w(), w(), w(), w(), w(), w(), rng.randrange(-4, 4)))
        self.pilot_write(pilot, base + 0x104, struct.pack('<3i', rng.randrange(-2, 14), w(), w()))
        self.pilot_write(pilot, base + 0x110, struct.pack('<3f', *(f32(rng.uniform(-3000, 3000)) for _ in range(3))))
        self.pilot_write(pilot, base + 0x129, bytes([rng.randrange(16)]))
        self.pilot_write(pilot, base + 0x12c, struct.pack('<i', rng.getrandbits(12)))

    def build_rosters(self, rng, w):
        """The teams' rosters (buildRoster on both sides, from a scenario of the world's movers), once a world:
        calcWithdrawGoal runs from the other side's units in range."""
        o, p = self.o, self.probe
        self.rosters_world = self.world_no
        for m in self.mine:  # (a part id each, as a mission gives them: the roster lists units by them)
            if s32(o.r32(m + 0xc)) == -1:
                i = rng.choice([i for i in range(0x200, 0x1000) if i not in self.ids])
                self.ids.add(i)
                self.vcall(m, 0x3c, [i], f'{w}: setPartId')
        parts = [0] + rng.sample(self.mine, len(self.mine))
        teams = [0] + [rng.choice((0, 1, 1, 2, -1)) for _ in parts[1:]]
        scen, table = o.alloc(0x230), o.alloc(0x58 * len(parts))
        o.write(table, bytes(0x58 * len(parts)))
        for i, (m, t) in enumerate(zip(parts, teams)):
            o.u32(table + 0x58 * i, m)
            o.write(table + 0x58 * i + 0x31, struct.pack('<b', t))
        o.u32(scen + 0x220, len(parts) - 1)
        o.u32(scen + 0x224, table)
        p.probe_tm_scenario(len(parts) - 1, (P * len(parts))(*[self.o2p[m] or None for m in parts]),
                            (ctypes.c_int8 * len(parts))(*teams))
        for k, t in enumerate(self.teams):
            self.team_call(f'{w}: team {k} buildRoster', t, 2, BUILD_ROSTER, (scen,), (), ret=None)
            roster = o.r32(t + 0x10)
            if roster:
                self.system_masks.append((roster, (o.r32(roster - 8) & ~3) - 8))

    def manager_step(self, rng, what):
        """A MechWarriorManager of fresh pilots (none of the world's movers'), set and got, then destroyed: its
        pilots destroyed and let go with it, on both sides."""
        o, p = self.o, self.probe
        n = rng.randrange(1, 6)
        a = o.alloc(8)
        o.write(a, bytes(8))
        c = p.probe_mw_manager(None, 0, 0, None)
        self.call(MWM_INIT, ecx=a, args=(n,))
        p.probe_mw_manager(c, 1, n, None)
        if o.r32(a + 4):
            self.zero_slack(self.sys_orig, o.r32(a + 4), 4 * n)
        self.check(f'{what}: the manager\'s list', (o.r32(a), o.r32(a + 4)),
                   (p.probe_mw_manager(c, 7, 0, None) & 0xffffffff, p.probe_mw_manager(c, 5, 0, None) & 0xffffffff))
        fresh = []
        saved = list(self.system_masks)
        for i in range(rng.randrange(0, n + 1)):
            x = self.make_pilot(f'{what}: fresh pilot {i}')
            fresh.append(x)
            self.system_masks.append(self.pilot_block(x))
        # (each pilot at its own place: the manager's destroy deletes each it holds, once per place)
        for x, i in list(zip(fresh, rng.sample(range(n), len(fresh)))) + [(0, rng.randrange(n))] * rng.randrange(2):
            self.call(MWM_SET, ecx=a, args=(i, x))
            p.probe_mw_manager(c, 3, i, self.o2p[x] if x else None)
        self.compare_memory(f'{what}: set')
        for i in range(n):
            r = self.call(MWM_GET, ecx=a, args=(i,)) & 0xffffffff
            self.check(f'{what}: get({i})', r, self.pilot_pointer(p.probe_mw_manager(c, 4, i, None)))
        held = {o.r32(o.r32(a + 4) + 4 * i) for i in range(n)} - {0}
        self.call(MWM_DESTROY, ecx=a)
        p.probe_mw_manager(c, 2, 0, None)
        self.compare_log(f'{what}: destroyed')  # (while its pilots are named)
        self.check(f'{what}: destroyed', (o.r32(a), o.r32(a + 4)),
                   (p.probe_mw_manager(c, 7, 0, None) & 0xffffffff, p.probe_mw_manager(c, 5, 0, None) & 0xffffffff))
        p.probe_mw_manager(c, 6, 0, None)
        for x in fresh:
            if x in held:  # (let go with the manager)
                self.pilots_made.remove(x)
                del self.p2o[self.o2p[x]], self.o2p[x]
        # (the freed pilots' blocks: what each side left there; the rest, not held, let go here)
        for x in fresh:
            if x not in held:
                self.delete_pilot(x, f'{what}: pilot {x:#x} not held')
        self.compare_log(f'{what}: the rest let go')
        self.compare_pilots(f'{what}: destroyed')
        self.compare_memory(f'{what}: destroyed')
        self.manager_runs += 1
        self.system_masks = saved

    def sync_goals(self, pilot, what):
        """calcMoveGoal's pick stands on the ground (getTerrainElevation, the same within 1e-5, not to the bit): the
        heights it reaches (the order's first way point's, the goal's, the original goals' and the long route's, the
        paths' goals' and targets', the MoveMap's goal's) checked within a tolerance, then the port's set to the
        original's. Their x and y are compared to the bit."""
        o = self.o
        img, ptrs = self.pilot_image(pilot)
        k = self.pilot_ptrs.index(PILOT_PATHS)
        places = [(pilot, img, off) for off in PILOT_GOAL_HEIGHTS]
        exact = [(pilot, img, off - d) for off in PILOT_GOAL_HEIGHTS for d in (4, 8)]
        paths = []
        for j in range(2):
            a, c = o.r32(pilot + PILOT_PATHS + 4 * j), ptrs[k + j]
            if not a or not c:  # (compare_pilot says which side has none)
                continue
            buf = bytearray(ctypes.string_at(c, 0x18))
            paths.append((c, buf))
            places += [(a, buf, off) for off in (0x8, 0x14)]
            exact += [(a, buf, off) for off in (0x0, 0x4, 0xc, 0x10)]
        for a, buf, off in exact:
            x, y = o.read(a + off, 4), bytes(buf[off:off + 4])
            if x != y:
                raise Fail(f'{what}: {a:#x} +{off:#x} (an x or y): original {x.hex()}, port {y.hex()}')
        for a, buf, off in places:
            x, y = o.read(a + off, 4), bytes(buf[off:off + 4])
            if x == y:
                continue
            fx, fy = struct.unpack('<f', x)[0], struct.unpack('<f', y)[0]
            if not close(fx, fy, 1e-4):
                raise Fail(f'{what}: {a:#x} +{off:#x}: original {fx!r}, port {fy!r}')
            buf[off:off + 4] = x
        self.probe.probe_mw_set(self.o2p[pilot], bytes(img), ptrs)
        for c, buf in paths:
            ctypes.memmove(c, bytes(buf), 0x18)
        if self.mm:  # (the MoveMap's goal, which the short path's search was set to)
            x = struct.unpack('<3f', o.read(self.mm + MM_GOAL, 12))
            g = (F * 3)()
            self.probe.probe_mm_goal(self.mm_port, g, 0)
            for k, (f, y) in enumerate(zip(x, g)):
                if not (close(f, y, 1e-4) if k == 2 else struct.pack('<f', f) == struct.pack('<f', y)):
                    raise Fail(f'{what}: the MoveMap\'s goal: original {f!r}, port {y!r}')
            self.probe.probe_mm_goal(self.mm_port, (F * 3)(*x), 1)

    def route_steps(self, rng, n):
        """n steps of a long route (GlobalPathStep: areas and doors of the map, made-up cells)."""
        out = b''
        for _ in range(n):
            out += struct.pack('<3i', rng.randrange(-1, 40), rng.randrange(-1, self.num_areas),
                               rng.randrange(self.num_doors))
            out += rng.randbytes(0x24 - 0xc)
            out += struct.pack('<2if', rng.randrange(-5, 50), rng.randrange(-5, 50), f32(rng.uniform(0, 900)))
        return out

    def step(self, rng, what):
        self.step_once(rng, what)
        for a in self.pilots_made:  # (a step that returned early: its orders' stack bytes, as below)
            self.carry_unset_order_bytes(a)

    def step_once(self, rng, what):
        o = self.o
        m = rng.choice(self.mine)
        pilot = o.r32(m + 0x124)
        # Every pilot drives a mover, as in play (a pilot's lobotomy or init lets its vehicle go: m's then):
        # clearCurTacOrder's TacticalOrder::execute reads it (none: a read through 0, the bounds test's).
        for a in self.pilots:
            if not o.r32(a + PILOT_VEHICLE):
                self.pilot_write_pointer(a, PILOT_VEHICLE, m, self.ports[m])
        kind = rng.choice(('get_lock', 'get_lock', 'set_lock', 'set_lock', 'adjacent', 'update_lock',
                           'update_lock', 'range_lock', 'range_set', 'range_set', 'range_blocked', 'hustle',
                           'bounce', 'bounce', 'fire_range', 'offset_goal', 'move_goal', 'move_goal', 'move_goal',
                           'fields', 'pilot', 'path', 'move_path', 'move_path', 'move_path', 'escape_path',
                           'route_step', 'route_step',
                           'pilot_path', 'pilot_path', 'pilot_path', 'pilot_path', 'pilot_call', 'pilot_call',
                           'pilot_call', 'pilot_call', 'pilot_call', 'pilot_call', 'manager'))
        w = f'{what} {kind} {m:#x}'
        H, W = self.height, self.width
        if kind in ('get_lock', 'set_lock'):
            # (radius 3 reaches a cell past the tile's: a tile in from the edge)
            row, col = rng.randrange(1, H - 1), rng.randrange(1, W - 1)
            radius = rng.choice((1, 1, 3, 3, 3, 5, 2) if rng.random() < 0.05 else (1, 3, 3, 5))
            cr, cc = (rng.randrange(3), rng.randrange(3)) if radius != 3 else \
                (rng.choice((0, 1, 2, 3)), rng.choice((0, 1, 2, -1)))
            args = [row, col, cr, cc, radius] if kind == 'get_lock' else \
                [row, col, cr, cc, rng.choice((0, 1, 1, 2)), radius]
            slot = 0x20c if kind == 'get_lock' else 0x210
            if radius in (1, 3, 5):
                self.vcall(m, slot, args, w)
            else:
                self.fatal_call(m, slot, args, w)
        elif kind == 'adjacent':
            row, col = rng.randrange(1, H - 1), rng.randrange(1, W - 1)
            self.vcall(m, 0x214, [row, col, rng.randrange(3), rng.randrange(3), rng.randrange(8)], w)
        elif kind == 'update_lock':
            # (its own cell's 3 by 3 on the map; it asks its pilot for the path: a pilot)
            if o.r32(m + 0x3c) and not self.record_inside(m, 1) or not pilot:
                return
            self.vcall(m, 0x218, [rng.choice((0, 1, 1))], w)
        elif kind in ('range_lock', 'range_blocked'):
            if not pilot:
                return  # (its pilot's path: a pilot)
            self.vcall(m, 0x21c if kind == 'range_lock' else 0x224, [rng.randrange(-2, 20), rng.randrange(-1, 9)], w)
        elif kind == 'range_set':
            if not pilot:
                return  # (its pilot's path: a pilot)
            self.vcall(m, 0x220, [rng.choice((0, 1, 1)), rng.randrange(-1, MAX_LOCKS + 1)], w)
        elif kind == 'hustle':
            if o.r32(m + 0x3c):
                self.vcall(m, 0x22c, [], w)
        elif kind == 'bounce':
            # (its neighbors on the map; its pilot's path paused: a pilot)
            if not self.record_inside(m, 1) or not pilot:
                return
            self.vcall(m, 0x238, [], w)
        elif kind == 'fire_range':
            self.vcall(m, 0x2c0, [rng.randrange(-6, 4)], w)
        elif kind == 'offset_goal':
            # (the walk goes from goal to as far past start: both, and start's mirror of goal, on the map)
            R, C = rng.randrange(8 * 3, (H - 8) * 3), rng.randrange(8 * 3, (W - 8) * 3)
            start = self.point_near(rng, R, C, 0)
            goal = start if rng.random() < 0.1 else self.point_near(rng, R, C, rng.choice((1, 3, 12)))
            self.offset_goal(m, start, goal, w)
        elif kind == 'move_goal':
            # (the 13 by 13 tiles around goal on the map; the last walk from where it stands to the pick and as far
            # past: goal within 5 tiles of it, it 13 tiles in; the target, whose tile it clears, on the map)
            R, C = self.mover_cell(m)
            if not self.inside(R, C, 13):
                return
            goal = self.point_near(rng, R, C, rng.choice((0, 3, 15)))
            target = rng.choice(self.mine + [0])
            if target and not self.inside(*self.mover_cell(target), 1):
                target = 0
            params = rng.choice((0, 0, 8, 0x800, 0x808, 0x20, 0x400, 0x408))
            if target and not pilot and not params & 0x420:
                target = 0  # (scoring reads its pilot's order: a pilot)
            self.move_goal(rng, m, target, goal, params, w)
        elif kind in ('move_path', 'escape_path'):
            if not self.paths or not pilot:
                return  # (onHomeTeam on its pilot: a pilot)
            self.path_call(rng, m, kind == 'escape_path', w)
        elif kind == 'route_step':
            if not self.paths or not pilot:
                return  # (onHomeTeam on its pilot: a pilot)
            self.route_step(rng, m, w)
        elif kind == 'pilot_path':
            if not pilot or not self.pilot_path(rng, m, pilot, w):
                return
        elif kind == 'pilot_call':
            if pilot:
                self.pilot_call(rng, m, pilot, w)
        elif kind == 'manager':
            if rng.random() < 0.2:
                self.manager_step(rng, w)
        elif kind == 'fields':
            self.mover_fields(rng, m)
        elif kind == 'pilot':
            self.pilot_fields(rng, rng.choice(self.pilots))
        elif kind == 'path':
            if self.paths:
                self.write_path(rng, *rng.choice(self.paths))
        # (TacticalOrder::execute runs inside many: clearCurTacOrder from setGroup, getLastTarget, rethinkPath, a
        # pilot's destroy; the orders it gives keep the original's stack bytes)
        for a in self.pilots_made:
            self.carry_unset_order_bytes(a)
        self.compare_everything(w)


def main():
    worlds = int(sys.argv[1]) if len(sys.argv) > 1 else 200
    rng = random.Random(8803)
    t = MoverPaths()
    t.own_world = True
    name = 'Achilles'
    try:
        if t.load(name) != 0:
            raise Fail(f'{name}: the map did not load')
        gm = t.o.r32(GAME_MAP)
        t.gm, t.height, t.width = gm, s32(t.o.r32(gm + 4)), s32(t.o.r32(gm + 8))
        print(f'{name}: {t.height} by {t.width} tiles', flush=True)
        t.anywhere, _ = t.points(rng, 40)
        t.map_name = name
        t.make_move_map(rng)
        for _ in range(worlds):
            t.world(rng, 60)
        t.drop_move_map()
        t.unload(name)
        t.probe.probe_mo_unhook()
        t.probe.probe_tm_unhook()
    except Fail as e:
        finish(False, f'FAIL: {e}')
    if t.gate_plain:
        finish(False, f'FAIL: the movement tree read +0x8cc of {len(t.gate_plain)} plain movers of class 4')
    calls = ', '.join(f'{k:#x} {v}' for k, v in sorted(t.path_calls.items()))
    answers = '; '.join(f'{k:#x} ' + ', '.join(f'{a}: {n}' for a, n in sorted(v.items()))
                        for k, v in sorted(t.answers.items()))
    moves = ', '.join(f'{k[0]} {k[1]}: {n}' for k, n in sorted(t.move_answers.items()))
    pilot = ', '.join(f'{k} {n}' for k, n in sorted(t.pilot_calls.items()))
    bridge = ', '.join(f'{k}: {n}' for k, n in sorted(t.bridge_answers.items()))
    long_calls = ', '.join(f'{k} {n}' for k, n in sorted(t.long_calls.items()))
    orders = ', '.join(f'{k} {n}' for k, n in sorted(t.order_answers.items()))
    carried = ', '.join(f'{fn} {c:#x}: {sorted(a)}' for (fn, c), a in sorted(t.carry_answers.items()))
    alarms = ', '.join(f'{k} {n}' for k, n in sorted(t.alarm_kinds.items()))
    if not t.next_row_points:
        finish(False, 'NOT REACHED: getGroup\'s point in the next commander\'s row')
    missed = [f'{n} {a:#x}' for n, blocks in ORDER_BLOCKS.items() for a in blocks
              if a not in t.order_reached and a not in ORDER_NOT_REACHED]
    if missed:
        finish(False, f'NOT REACHED {missed} (the pilot\'s calls {sorted(t.pilot_calls.items())})')
    finish(True, f'ok: {worlds} worlds, {t.calls} steps ({calls} by hand; the paths\' answers {answers}; '
                 f'calcMovePath\'s {moves}; the long-range map\'s {long_calls}; the pilot\'s {pilot}; '
                 f'movingOverBlownBridge {bridge}; the orders {orders}; execute and status {carried} ({t.carriers} of a class 4 target, {t.refits} with a refit partner); '
                 f'{t.manager_runs} managers; the alarms\' {alarms}; the decision tree\'s {sorted(t.decide_kinds.items())}, the trees\' orders {sorted(t.trees_kinds.items())}, {t.ram_at_point} rams at a point, '
                 f'calcWeaponsStatus\'s answers {sorted(t.weapons_answers.items())}), '
                 f'{t.fatals} Fatal reports, {t.compared_heaps} heap comparisons: as the original')


if __name__ == '__main__':
    main()
