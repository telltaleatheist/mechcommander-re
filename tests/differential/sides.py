"""The sides on both sides of a test (docs/teams.md): the real teams, the sensor manager with its 65 sensors, and the
commanders, the original's in Unicorn beside the port's (tests/probe_teams.cpp), and their bytes compared. For
test_teams.py and the tests whose code reads them (test_artlry.py, test_abl_game.py).

The test gives `o`, `probe`, `call(addr, ecx, args)`, `check(what, orig, port)` and `pair(orig, port)`, with
systemHeap (the teams' tables, the commanders and their groups) and, for the sensors, objectCache on both sides at the
same addresses: the port's objects name the original's blocks.
"""
import ctypes
import struct

from fastfiles import s32
from terrain import Fail

VT_TEAM, VT_COMMANDER = 0x007841fc, 0x007841e0
TEAM_INIT0, TEAM_INIT = 0x00697050, 0x006970b0
SSM_NEW, SSM_INIT = 0x006597b0, 0x006597f0
CMD_NEW, CMD_INIT = 0x00658300, 0x00658340
CMD_SET_TEAM = 0x14  # (Commander's vtable)
# Globals.
TEAM_TABLE, CLAN_TEAM, ALLIED_TEAM, IS_TEAM, HOME_TEAM = 0x007e4948, 0x007e4938, 0x007e493c, 0x007e4940, 0x007e4944
SENSOR_MANAGER, SENSOR_SORT_LIST = 0x007dd0b4, 0x007dd0bc
COMMANDERS, NUM_COMMANDERS, HOME_COMMANDER = 0x007dd090, 0x007dd08c, 0x007dd0a8

MAX_SENSORS, MAX_COMMANDERS = 0x41, 6
TEAM_SIZE, SENSOR_SIZE, SSM_SIZE, COMMANDER_SIZE, GROUP_SIZE = 0x818, 0x1ec, 0xc, 0x9c, 0x44
# The sensor image's floats, compared within a tolerance; the rest exactly.
SENSOR_FLOATS = {0x14, 0x18, 0x1c, 0x20, 0x24, 0x2c, 0x30, 0x34, 0x38, 0x3c, 0x40, 0x44, 0x48}

I32, U32, U64, P = ctypes.c_int32, ctypes.c_uint32, ctypes.c_uint64, ctypes.c_void_p
PU64, PU8, PI32, PP = ctypes.POINTER(U64), ctypes.POINTER(ctypes.c_uint8), ctypes.POINTER(I32), ctypes.POINTER(P)
SIGNATURES = {
    'probe_tm_teams': ([P, P, P, P, P, P, P], None), 'probe_tm_tactical': ([I32, P], None),
    'probe_tm_team_new': ([], P), 'probe_tm_team_delete': ([P], None), 'probe_tm_team_alignment': ([P, I32], None),
    'probe_tm_team_image': ([P, PU8], None), 'probe_tm_team_call': ([P, I32, PU64, PU64], I32),
    'probe_tm_ssm_new': ([], P), 'probe_tm_ssm_init': ([P, P], I32), 'probe_tm_ssm_set': ([P], None),
    'probe_tm_ssm_block': ([P], U32), 'probe_tm_ssm_fields': ([P, ctypes.POINTER(U32)], None),
    'probe_tm_sensor': ([P, I32], P), 'probe_tm_sensor_block': ([P], U32),
    'probe_tm_sensor_image': ([P, PU8, PP], None),
    'probe_tm_cmd_new': ([], P), 'probe_tm_cmd_delete': ([P], None), 'probe_tm_cmd_block': ([P], U32),
    'probe_tm_cmd_group': ([P, I32], P), 'probe_tm_cmd_image': ([P, ctypes.POINTER(U32), PP], None),
    'probe_tm_group_image': ([P, ctypes.POINTER(U32)], None), 'probe_tm_cmd_call': ([P, I32, PU64, PU64], I32),
    'probe_tm_cmd_strikes': ([P, PI32], None), 'probe_tm_commanders': ([PP, I32, P], None),
}


def bind(probe):
    for name, (args, res) in SIGNATURES.items():
        fn = getattr(probe, name)
        fn.argtypes, fn.restype = args, res


def close(a, c, rel):
    return a == c or (a != a and c != c) or abs(a - c) <= rel * max(1.0, abs(a))


# Teams.
def new_team(t, tid, alignment, max_sensors):
    """Team::Team and init(tid, max_sensors) on both sides (the original's block plain memory, as Scenario's plain
    new), then the alignment set. Returns the original's address (paired with the port's)."""
    o, p = t.o, t.probe
    a = o.alloc(TEAM_SIZE)
    o.write(a, bytes(TEAM_SIZE))
    o.u32(a, VT_TEAM)
    t.call(TEAM_INIT0, ecx=a)
    c = p.probe_tm_team_new()
    t.pair(a, c)
    t.check('Team::init (original)', 0, s32(t.call(TEAM_INIT, ecx=a, args=(tid, max_sensors))))
    out = (U64 * 4)()
    p.probe_tm_team_call(c, 0, (U64 * 16)(tid, max_sensors), out)
    t.check('Team::init', 0, s32(out[0]))
    set_alignment(t, a, alignment)
    return a


def set_alignment(t, team, alignment):
    t.o.u32(team + 8, alignment & 0xffffffff)
    t.probe.probe_tm_team_alignment(t.o2p[team], alignment)


def set_teams(t, table, clan, inner, allied, home):
    """TeamTable (up to three) and the four team globals on both sides (0: none)."""
    o = t.o
    table = list(table) + [0] * (3 - len(table))
    for i in range(3):
        o.u32(TEAM_TABLE + 4 * i, table[i])
    for at, team in ((CLAN_TEAM, clan), (IS_TEAM, inner), (ALLIED_TEAM, allied), (HOME_TEAM, home)):
        o.u32(at, team)
    t.probe.probe_tm_teams(*(t.o2p[x] or None for x in table + [clan, inner, allied, home]))


def team_image(t, team):
    """The team's 0x818 bytes on both sides (the vtable 0)."""
    a = bytearray(t.o.read(team, TEAM_SIZE))
    a[0:4] = bytes(4)
    c = (ctypes.c_uint8 * TEAM_SIZE)()
    t.probe.probe_tm_team_image(t.o2p[team], c)
    return bytes(a), bytes(c)


def compare_team_bytes(t, team, what):
    a, c = team_image(t, team)
    if a != c:
        k = next(i for i in range(TEAM_SIZE) if a[i] != c[i]) & ~3
        raise Fail(f'{what}: +{k:#x}: original {a[k:k + 8].hex()}, port {c[k:k + 8].hex()}')


def table_slack(t, team):
    """The team's sensors' table past its count, and its roster past its size: never written (the heap's old bytes on
    each side). (address, size) masks."""
    o, out = t.o, []
    for table, count in ((0x804, 0x80c), (0x10, 0xc)):
        block, n = o.r32(team + table), s32(o.r32(team + count))
        if block:
            used = 4 * max(n, 0)
            size = (o.r32(block - 8) & ~1) - 8  # (a used block: its size and the one before, then the bytes)
            out.append((block + used, max(0, size - used)))
    return out


# The sensor manager.
class Sensors:
    """SensorSystemManager made (0xc bytes) and init on both sides in objectCache, and set as sensorSystemManager.
    `sensors` maps each sensor's original address to the port's (paired). init leaves some fields unwritten (the
    skilled ranges, the current range and turn, the contact list: the heap's old bytes in the original): they are
    given the port's values (0, the turn -1) on the original's side until setRange and the scans write them."""

    def __init__(self, t, what='the sensor manager'):
        o, p = t.o, t.probe
        self.t = t
        self.orig = t.call(SSM_NEW, args=(SSM_SIZE,)) & 0xffffffff
        self.port = p.probe_tm_ssm_new()
        t.check(f'{what}: its block', self.orig, p.probe_tm_ssm_block(self.port))
        t.check(f'{what}: init', t.call(SSM_INIT, ecx=self.orig, args=(0,)), p.probe_tm_ssm_init(self.port, None))
        o.u32(SENSOR_MANAGER, self.orig)
        p.probe_tm_ssm_set(self.port)
        self.sensors = {}
        table = o.r32(self.orig + 4)
        for i in range(MAX_SENSORS):
            a, c = o.r32(table + 4 * i), p.probe_tm_sensor(self.port, i)
            t.check(f'{what}: sensor {i}\'s block', a, p.probe_tm_sensor_block(c))
            self.sensors[a] = c
            t.pair(a, c)
            img, team = (ctypes.c_uint8 * SENSOR_SIZE)(), P()
            p.probe_tm_sensor_image(c, img, ctypes.byref(team))
            o.write(a + 0x18, bytes(img[0x18:0x2c]))
            o.write(a + 0x4c, bytes(img[0x4c:0x1dc]))

    def fields(self):
        """The manager's 3 words on both sides (numFree, the table's block, the free list's head)."""
        w = (U32 * 3)()
        self.t.probe.probe_tm_ssm_fields(self.port, w)
        return list(struct.unpack('<3I', self.t.o.read(self.orig, SSM_SIZE))), list(w)

    def compare_fields(self, what):
        a, c = self.fields()
        self.t.check(f'{what}: the sensor manager', [hex(x) for x in a], [hex(x) for x in c])

    def compare(self, s, what, owner=None):
        """One sensor's 0x1ec bytes: its team by the pairing, the floats within 1e-5. `owner(orig, port)`, if given,
        compares its owner (+4) instead of the bytes (an owner the port names by another block)."""
        t = self.t
        a = bytearray(t.o.read(s, SENSOR_SIZE))
        c = (ctypes.c_uint8 * SENSOR_SIZE)()
        team = P()
        t.probe.probe_tm_sensor_image(self.sensors[s], c, ctypes.byref(team))
        c = bytearray(c)
        orig_team = struct.unpack_from('<I', a, 8)[0]
        if t.o2p.get(orig_team, -1) != (team.value or 0):
            raise Fail(f'{what}: sensor {s:#x}\'s team: original {orig_team:#x}, port {team.value}')
        a[8:12] = bytes(4)
        if owner is not None:
            owner(struct.unpack_from('<I', a, 4)[0], struct.unpack_from('<I', c, 4)[0])
            a[4:8] = c[4:8] = bytes(4)
        for off in range(0, SENSOR_SIZE, 4):
            x, y = a[off:off + 4], c[off:off + 4]
            if off in SENSOR_FLOATS:
                fx, fy = struct.unpack('<f', x)[0], struct.unpack('<f', y)[0]
                if not close(fx, fy, 1e-5):
                    raise Fail(f'{what}: sensor {s:#x} +{off:#x}: original {fx!r}, port {fy!r}')
            elif x != y:
                raise Fail(f'{what}: sensor {s:#x} +{off:#x}: original {x.hex()}, port {y.hex()}')

    def blocks(self):
        """The objectCache blocks the port keeps its objects beside: the manager and its sensors; and the sensors'
        sort list's nodes (made with the first sensor, never used: the heap's old bytes on each side)."""
        out = [(self.orig, SSM_SIZE)] + [(s, SENSOR_SIZE) for s in self.sensors]
        sl = self.t.o.r32(SENSOR_SORT_LIST)
        if sl and self.t.o.r32(sl):
            out.append((self.t.o.r32(sl), 8 * s32(self.t.o.r32(sl + 4))))
        return out


# Commanders.
def new_commander(t, what='a commander'):
    """operator new (systemHeap) and init on both sides (its 32 groups paired). Returns (original, port)."""
    o, p = t.o, t.probe
    a = t.call(CMD_NEW, args=(COMMANDER_SIZE,)) & 0xffffffff
    o.u32(a, VT_COMMANDER)
    c = p.probe_tm_cmd_new()
    t.check(f'{what}: its block', a, p.probe_tm_cmd_block(c))
    t.pair(a, c)
    t.call(CMD_INIT, ecx=a)
    p.probe_tm_cmd_call(c, 0, (U64 * 16)(), (U64 * 4)())
    for i in range(32):
        t.pair(o.r32(a + 0xc + 4 * i), p.probe_tm_cmd_group(c, i))
    return a, c


def commander_blocks(t, a):
    """The systemHeap blocks of a commander and its groups (the port keeps its objects beside them)."""
    return [(a, COMMANDER_SIZE)] + [(g, GROUP_SIZE) for g in (t.o.r32(a + 0xc + 4 * i) for i in range(32)) if g]


def set_commander(t, a, team, strikes):
    """Its team (setTeam) and its strikes left (small, large, sensor, camera drones: written, as the game's own
    reads see them) on both sides."""
    o, c = t.o, t.o2p[a]
    t.call(o.r32(VT_COMMANDER + CMD_SET_TEAM), ecx=a, args=(team,))
    t.probe.probe_tm_cmd_call(c, 5, (U64 * 16)(t.o2p[team]), (U64 * 4)())
    o.write(a + 0x8c, struct.pack('<4i', *strikes))
    t.probe.probe_tm_cmd_strikes(c, (I32 * 4)(*strikes))


def set_commanders(t, table, home):
    """CommanderTable (its slots past the list 0), NumCommanders and HomeCommander on both sides."""
    o = t.o
    for i in range(MAX_COMMANDERS):
        o.u32(COMMANDERS + 4 * i, table[i] if i < len(table) else 0)
    o.u32(NUM_COMMANDERS, len(table))
    o.u32(HOME_COMMANDER, home)
    t.probe.probe_tm_commanders((P * MAX_COMMANDERS)(*(t.o2p[x] for x in table)), len(table), t.o2p[home] or None)


def compare_commander(t, a, what, groups=True):
    """The commander's 0x9c bytes (its team by the pairing) and, with `groups`, each group's fields."""
    o, p, c = t.o, t.probe, t.o2p[a]
    out = (U32 * (COMMANDER_SIZE // 4))()
    team = P()
    p.probe_tm_cmd_image(c, out, ctypes.byref(team))
    orig = list(struct.unpack(f'<{COMMANDER_SIZE // 4}I', o.read(a, COMMANDER_SIZE)))
    if t.o2p.get(orig[2], -1) != (team.value or 0):
        raise Fail(f'{what}: the commander\'s team: original {orig[2]:#x}, port {team.value}')
    orig[0] = orig[2] = 0
    t.check(f'{what}: the commander', [hex(x) for x in orig], [hex(x) for x in out])
    if not groups:
        return
    for i in range(32):
        g = orig[3 + i]
        if not g:
            continue
        gw = (U32 * 16)()
        p.probe_tm_group_image(t.o2p[g], gw)
        ow = list(struct.unpack('<16I', o.read(g + 4, 0x40)))
        n = s32(ow[1])
        keep = [0, 1] + [2 + k for k in range(max(0, min(n, 12)))] + [14, 15]
        t.check(f'{what}: group {i}', [hex(ow[k]) for k in keep], [hex(gw[k]) for k in keep])
