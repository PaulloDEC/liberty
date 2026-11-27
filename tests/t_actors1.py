"""Parameterless actor handlers: run the handler for actor slot i of its type, compare."""
import sys, os, ctypes, struct
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner
R = Runner(14)
HANDLERS = [  # (name, c function, offset, type, table: 'a' actors / 's' shots, states)
    ('crumble', 'e_crumble', 0x15ef, 0x17, 'a', [0, 1, 1, 2]),
    ('health', 'e_health_pickup', 0x18f3, 0x0a, 'a', [0, 1, 1]),
    ('puff', 'e_shot_puff', 0x2e5d, 0x07, 's', [0, 1, 1]),
    ('explosion', 'e_explosion', 0x330a, 0x18, 'a', [0, 1, 1]),
    ('breakable', 'e_breakable', 0x16da, 0x2b, 'a', [0, 1, 1, 1]),
    ('splash', 'e_shot_splash', 0x2eb6, 0x37, 's', [0, 1, 1]),
    ('scatter', 'e_shot_scatter', 0x1cc3, 0x10, 's', [0, 1, 1]),
    ('jet_hazard', 'e_jet_hazard', 0x3d7f, 0x11, 'a', [0, 1, 1]),
    ('spawner1d', 'e_spawner_1d', 0x3e9a, 0x1d, 'a', [0, 1, 1]),
    ('spawner1e', 'e_spawner_1e', 0x4111, 0x1e, 'a', [0, 1, 1]),
    ('lever', 'e_lever', 0x4e38, 0x23, 'a', [0, 1, 1, 2]),
    ('access', 'e_access_code', 0x4fdc, 0x2f, 'a', [0, 1, 1]),
    ('anim28', 'e_anim_28', 0x5bcc, 0x28, 'a', [0, 1, 1]),
    ('indicator', 'e_indicator', 0x5c5b, 0x29, 'a', [0, 1, 1]),
    ('marker', 'e_marker', 0x5d8f, 0x2c, 'a', [0, 1]),
    ('bubble', 'e_bubble', 0x5db5, 0x2d, 'a', [0, 1, 1]),
    ('throw', 'e_shot_throw', 0x54ea, 0x33, 's', [0, 1, 1]),
    ('shoot_trig', 'e_shoot_trigger', 0x632e, 0x31, 'a', [0, 1, 1, 2]),
    ('touch_trig', 'e_touch_trigger', 0x63ce, 0x32, 'a', [0, 1, 1, 2]),
    ('disk', 'e_disk', 0x4eb8, 0x24, 'a', [0, 1, 1]),
    ('exit_lift', 'e_exit_lift', 0x5cd6, 0x2a, 'a', [0, 1, 1, 3]),
    ('bomb', 'e_shot_bomb', 0x5e12, 0x2e, 's', [0, 0, 1, 1, 3]),
    ('rock', 'e_rock', 0x29d7, 0x14, 'a', [0, 1, 1, 3]),
    ('captive1b', 'e_captive_1b', 0x3804, 0x1b, 'a', [0, 1, 1, 3, 3]),
    ('captive4b', 'e_captive_4b', 0x3992, 0x4b, 'a', [0, 1, 1, 3, 3]),
    ('proj_h', 'e_proj_h', 0x3f4f, 0x1f, 'a', [0, 1, 1, 1]),
    ('proj_v', 'e_proj_v', 0x41ac, 0x20, 'a', [0, 1, 1, 1]),
    ('debris', 'e_debris', 0x5f57, 0x30, 'a', [0, 1, 1, 1]),
    ('spark', 'e_spark', 0x6161, 0x3c, 'a', [0, 1, 1, 1]),
    ('coin', 'e_coin', 0x2f75, 0x0b, 'a', [0, 1, 1, 1, 2]),
    ('rock_dropper', 'e_rock_dropper', 0x2722, 0x13, 'a', [0, 1, 1, 1]),
    ('hatcher', 'e_hatcher', 0x2381, 0x12, 'a', [0, 0, 6, 1, 1]),
    ('crate', 'e_crate', 0x2b51, 0x16, 'a', [0, 1, 1, 3, 3]),
    ('smoke', 'e_smoke', 0xadee, 0x15, 'a', [0, 1, 1]),
    ('jet_puff', 'e_jet_puff', 0xae47, 0x1a, 'a', [0, 1, 1]),
    ('nozzle', 'e_nozzle_flame', 0xaede, 0x06, 'a', [0, 1, 1, 1]),
    ('flame', 'e_shot_flame', 0x5063, 0x25, 's', [0, 1, 1, 1]),
    ('grenade', 'e_shot_grenade', 0x3383, 0x08, 's', [0, 1, 1, 1, 3, 9]),
    ('missile', 'e_shot_missile', 0x55f7, 0x27, 's', [0, 0, 1, 1, 1, 6]),
    ('captive1c', 'e_captive_1c', 0x3b15, 0x1c, 'a', [0, 1, 1, 1, 3]),
    ('door', 'e_door', 0x4c0e, 0x0f, 'a', [0, 1, 1, 1]),
    ('crusher', 'e_crusher', 0x434c, 0x21, 'a', [0, 1, 1, 1, 4]),
    ('forcefield', 'e_forcefield', 0x468c, 0x22, 'a', [0, 1, 1, 2]),
    ('forcefield2', 'e_forcefield2', 0x4965, 0x43, 'a', [0, 1, 1, 2]),
    ('generator', 'e_generator', 0x5256, 0x26, 'a', [0, 1, 1, 1, 3, 4]),
    ('robot', 'e_robot', 0x0d49, 0x4a, 'a', [0, 1, 1, 1, 3]),
    ('powerup', 'e_powerup', 0x644e, 0x35, 'a', [0, 4, 1, 1, 1]),
    ('checkpoint', 'e_checkpoint', 0x66fc, 0x36, 'a', [0, 1, 1, 3]),
    ('tile_anim', 'e_tile_anim', 0x67ef, 0x38, 'a', [0, 1, 1, 2]),
    ('boss_3a', 'e_boss_3a', 0x6971, 0x3a, 'a', [0, 1, 1, 1, 3, 3, 4, 4]),
    ('boss_spit', 'e_boss_spit', 0x6e18, 0x3b, 'a', [0, 1, 1, 3, 3]),
    ('boss_3d', 'e_boss_3d', 0x6f67, 0x3d, 'a', [0, 1, 1, 1, 3, 3, 4, 4]),
    ('boss_bomb', 'e_boss_bomb', 0x737f, 0x3e, 'a', [0, 1, 1, 1, 3, 4, 4]),
    ('boss_48', 'e_boss_48', 0x74b1, 0x48, 'a', [0, 1, 1, 1, 3, 3, 4, 4]),
    ('boss_throw', 'e_boss_throw', 0x779b, 0x49, 'a', [0, 1, 1]),
    ('boss_46', 'e_boss_46', 0x78b5, 0x46, 'a', [0, 1, 1, 1, 3, 3, 3]),
    ('boss_orb', 'e_boss_orb', 0x7bfe, 0x47, 'a', [0, 1, 1, 4, 4, 5, 5]),
    ('charger', 'e_charger', 0x839f, 0x3f, 'a', [0, 1, 1, 1, 4, 4, 4]),
    ('biter', 'e_biter', 0x899e, 0x40, 'a', [0, 1, 1, 1, 4, 4]),
    ('crawler', 'e_crawler', 0x8ca9, 0x41, 'a', [0, 1, 1, 1, 4, 4]),
    ('shield_walker', 'e_shield_walker', 0x908f, 0x42, 'a', [0, 1, 1, 1]),
    ('shuttle', 'e_shuttle', 0x9424, 0x44, 'a', [0, 1, 1, 1]),
    ('target', 'e_target', 0x95b2, 0x45, 'a', [0, 1, 1, 1, 2, 3, 3, 4]),
    ('homer', 'e_homer', 0x9815, 0x4e, 'a', [0, 1, 1, 1]),
    ('patroller', 'e_patroller', 0x999f, 0x4f, 'a', [0, 1, 1, 1]),
    ('patroller2', 'e_patroller2', 0x9ccd, 0x50, 'a', [0, 1, 1, 1]),
    ('jumper', 'e_jumper', 0x9ffb, 0x51, 'a', [0, 1, 1, 1, 4, 4, 4, 6]),
    ('dasher', 'e_dasher', 0xa771, 0x52, 'a', [0, 1, 1, 1, 4, 4, 4]),
    ('flyer', 'e_flyer', 0x8050, 0x09, 'a', [0, 1, 1, 1]),
]
only = sys.argv[1:]
for name, fn_, off, typ, table, states in HANDLERS:
    if only and name not in only: continue
    f = R.port.fn(fn_, None)
    for k in range(300):
        m = bytearray(R.snap.mem)
        i = R.rnd.randrange(1, 0x6f if table == 'a' else 26)
        a = R.actor_state(m, i, typ, {0xd: R.rnd.choice(states)})
        if table == 's':   # move the record into the shot table
            s = R.D + 0x734e + i * 128; m[s:s+128] = m[a:a+128]
        if R.rnd.random() < 0.5:   # overlap player
            px, py = struct.unpack_from('<hh', m, R.D + 0x734f)
            struct.pack_into('<hh', m, a + 1, px + R.rnd.randrange(-8, 8), py + R.rnd.randrange(-8, 8))
        struct.pack_into('<H', m, a + 0xb, R.rnd.choice([0x29, 0x2a, 0x2b, 0x55, 0x58, 0x24, 0x26, 0x27, 0x30, 0x31, 0x34, 0xb8, 0xbf, 0xc0, 0xc4, 0xc5, 0xcd, 0xcf, 0xd3, 0x162, 0x167, 0x168, 0x16f, 0x14a, 0x14f, 0x15c, 0x160, 0x38, 0x39, 0x3a, 0x10c, 0x110, 0x2a, 0x30, 0xe5, 0xea, 0xeb, 0x111, 0x117, 0x118, R.rnd.randrange(300)]))
        struct.pack_into('<H', m, a + 0x26, R.rnd.choice([0, 0x1d, 5]))
        struct.pack_into('<H', m, a + 0x2c, R.rnd.choice([0, 1, 2, 3, 4]))
        struct.pack_into('<h', m, a + 0x24, R.rnd.choice([0, 1, 2, 3, 4, 5, 8, 9, 0x10, 0x31, 0x32, 0x40]))
        struct.pack_into('<h', m, a + 0x26, R.rnd.choice([0, 1, 5, 6, 7, 0xe, 0xf]))
        struct.pack_into('<H', m, R.D + 0x7378, R.rnd.choice([0, 10]))
        struct.pack_into('<H', m, R.D + 0x7374, R.rnd.choice([0, 5]))
        struct.pack_into('<H', m, R.D + 0x737a, R.rnd.choice([0, 100]))
        struct.pack_into('<h', m, R.D + 0x7372, R.rnd.choice([-1, 0, 1]))
        struct.pack_into('<H', m, R.D + 0x872, R.rnd.randrange(40))
        m[R.D + 0x98a4] = R.rnd.choice([0, 50]); m[R.D + 0x98ac] = R.rnd.choice([0, 0xf]); m[R.D + 0x735e] = R.rnd.randrange(2)
        struct.pack_into('<H', m, R.D + 0x9896, R.rnd.choice([0, 1, 2]))
        par = R.rnd.randrange(1, 0x6f); struct.pack_into('<H', m, a + 0xe, par)
        struct.pack_into('<hh', m, a + 7, R.rnd.randrange(-300, 300), R.rnd.randrange(-300, 300))
        struct.pack_into('<hh', m, a + 0x28, R.rnd.choice([0, 0xa, 0x45, 0x46, 0x47, 3, 0x82, 0x83, 0x96, 0x97]), R.rnd.choice([-1, 0, 5, 6, 0xa]))
        struct.pack_into('<h', m, a + 0x2c, R.rnd.choice([-1, 0, 5, 6, 2]))
        pa = R.D + 0x3bce + par * 128
        if pa != a: m[pa + 0x10] = R.rnd.randrange(2); struct.pack_into('<H', m, pa + 0x28, R.rnd.randrange(1, 6))
        R.snap  # message string length
        m[R.D + 0x98ba] = R.rnd.choice([0, 5])
        for j in range(0x2f, 0x50): m[a + j] = R.rnd.randrange(0x20, 0x7f)
        m[a + 0x2f] = R.rnd.randrange(0, 0x20)
        if table == 's': s = R.D + 0x734e + i * 128; m[s:s+128] = m[a:a+128]
        if name == 'forcefield2':      # pin the original's uninitialised local [bp-2]
            g = R.rnd.randrange(0, 900)
            ctypes.c_uint16.in_dll(R.port.lib, 'e_4965_cx').value = g
            sp = R.snap.regs[7] - 0x400 - 4 - 2
            struct.pack_into('<H', m, R.snap.regs[11] * 16 + sp - 2, g)
        if name == 'powerup': struct.pack_into('<H', m, a + 0x2c, R.rnd.randrange(7)); m[R.D + 0x989e] = R.rnd.randrange(1, 7)
        if name == 'tile_anim':
            struct.pack_into('<HH', m, a + 0x1f, R.rnd.randrange(0, 70), R.rnd.randrange(0, 70))
            m[a + 0x24] = R.rnd.randrange(256); struct.pack_into('<h', m, a + 0x26, R.rnd.randrange(0, 260))
        if name == 'boss_3a':
            struct.pack_into('<HH', m, a + 0x1f, R.rnd.randrange(1, 70), R.rnd.randrange(1, 70))
            struct.pack_into('<hh', m, a + 0x24, R.rnd.randrange(40, 80), R.rnd.randrange(0, 33))
            struct.pack_into('<H', m, R.D + 0x8be, R.rnd.choice([0, 1, 1, 2, 5]))
            m[a + 0x12] = R.rnd.choice([1, 2, 3, 40]); struct.pack_into('<H', m, a + 0x2c, R.rnd.randrange(2))
        if name == 'boss_spit':
            struct.pack_into('<H', m, a + 0xe, R.rnd.randrange(1, 0x6e)); struct.pack_into('<h', m, a + 0x24, R.rnd.randrange(-10, 10))
            struct.pack_into('<H', m, a + 0xb, R.rnd.choice([0x2f, 0x30, 0x36, 0x37]))
        if name == 'boss_3d':
            struct.pack_into('<HH', m, a + 0x1f, R.rnd.randrange(1, 70), R.rnd.randrange(1, 70))
            struct.pack_into('<hHH', m, a + 0x24, R.rnd.choice([0, 300, 301]), R.rnd.randrange(1, 0x6e), R.rnd.randrange(2))
            struct.pack_into('<H', m, R.D + 0x8c2, R.rnd.choice([0, 1, 1, 2, 5])); m[R.D + 0x8c0] = R.rnd.randrange(2)
            struct.pack_into('<H', m, a + 0x13, R.rnd.randrange(200)); struct.pack_into('<H', m, a + 7, R.rnd.choice([1, 0xffff]))
            m[a + 0x12] = R.rnd.choice([1, 2, 3, 40])
            if R.rnd.random() < 0.3: struct.pack_into('<h', m, a + 3, R.rnd.choice([5, 11, 0x4f8, 0x63a]))
        if name == 'boss_bomb':
            struct.pack_into('<HH', m, a + 0x1f, R.rnd.randrange(1, 40), R.rnd.randrange(1, 40))
            struct.pack_into('<h', m, a + 9, R.rnd.randrange(-3, 17)); struct.pack_into('<H', m, R.D + 0x8c4, R.rnd.choice([0, 1, 10, 11]))
            if R.rnd.random() < 0.2: struct.pack_into('<h', m, a + 3, 1)
        if name == 'boss_48':
            struct.pack_into('<HH', m, a + 0x1f, R.rnd.randrange(1, 70), R.rnd.randrange(1, 70))
            struct.pack_into('<H', m, R.D + 0x8da, R.rnd.choice([0, 1, 1, 2, 5])); m[R.D + 0x8ca] = R.rnd.randrange(8)
            struct.pack_into('<H', m, R.D + 0x8c6, R.rnd.choice([0, 0x32, 0x33]))
            m[a + 0x12] = R.rnd.choice([1, 2, 3, 40])
        if name == 'boss_throw':
            struct.pack_into('<H', m, a + 0xe, R.rnd.randrange(1, 0x6e))
        if name == 'boss_46':
            struct.pack_into('<HH', m, a + 0x1f, R.rnd.randrange(1, 70), R.rnd.randrange(1, 70))
            struct.pack_into('<H', m, R.D + 0x8e0, R.rnd.choice([0, 1, 1, 2, 5])); m[R.D + 0x8de] = R.rnd.randrange(2)
            struct.pack_into('<H', m, R.D + 0x8dc, R.rnd.choice([0, 0x64, 0x65])); struct.pack_into('<H', m, a + 0x24, R.rnd.choice([0, 10, 0xff]))
            m[R.D + 0x72ce] = R.rnd.choice([0, 0x47]); m[a + 0x12] = R.rnd.choice([1, 2, 3, 40])
        if name == 'boss_orb':
            p = R.rnd.randrange(1, 0x6e); struct.pack_into('<H', m, a + 0xe, p)
            pa = R.D + 0x3bce + p*128; m[pa] = R.rnd.choice([0x46, 0x46, 0]); m[pa + 0x10] = R.rnd.randrange(2)
            struct.pack_into('<hh', m, pa + 1, *struct.unpack_from('<hh', m, a + 1))
            struct.pack_into('<hhh', m, a + 0x24, R.rnd.randrange(0, 6), R.rnd.randrange(0, 0x22), R.rnd.randrange(0, 22))
            m[R.D + 0x908] = R.rnd.randrange(10); struct.pack_into('<H', m, R.D + 0x906, R.rnd.choice([0, 0x1d, 0x1e]))
            struct.pack_into('<h', m, a + 7, R.rnd.choice([12, -12]))
        if name in ('charger', 'biter', 'crawler', 'shield_walker', 'shuttle', 'target', 'homer', 'patroller', 'patroller2', 'jumper', 'dasher', 'flyer'):
            struct.pack_into('<HH', m, a + 0x1f, R.rnd.randrange(1, 70), R.rnd.randrange(1, 70))
            struct.pack_into('<hh', m, a + 0x24, R.rnd.randrange(0, 16), R.rnd.randrange(0, 8))
            struct.pack_into('<h', m, a + 7, R.rnd.choice([0, 1, -1]))
        if name == 'checkpoint':
            for j in R.rnd.sample(range(1, 0x6f), 3): b = R.D + 0x3bce + j*128; m[b] = 0x36; m[b + 0xd] = R.rnd.choice([1, 3])
        if name in ('door', 'crusher', 'forcefield', 'forcefield2', 'powerup'):
            struct.pack_into('<HH', m, a + 0x1f, R.rnd.randrange(0, 80), R.rnd.randrange(0, 80))
            pa = R.D + 0x3bce + struct.unpack_from('<H', m, a + 0xe)[0] * 128
            if pa != a: m[pa + 0xd] = R.rnd.randrange(5)
        if name == 'missile':
            struct.pack_into('<H', m, a + 0x28, R.rnd.randrange(16))
            struct.pack_into('<H', m, a + 0x24, R.rnd.randrange(1, 0x6f))
            struct.pack_into('<h', m, a + 0x2c, R.rnd.randrange(0, 6))
            struct.pack_into('<h', m, a + 0x2a, R.rnd.choice([0, 0x31, 0x32, 0x33]))
            if R.rnd.random() < 0.5: struct.pack_into('<h', m, a + 0x24, R.rnd.randrange(-20, 20))
            s = R.D + 0x734e + i * 128; m[s:s+128] = m[a:a+128]
        if name == 'scatter':   # control the original's uninitialised locals (stack garbage)
            pdx, pdy = R.rnd.choice([0, 7]), R.rnd.choice([0, 9])
            ctypes.c_int16.in_dll(R.port.lib, 'e_1cc3_prev_dx').value = pdx
            ctypes.c_int16.in_dll(R.port.lib, 'e_1cc3_prev_dy').value = pdy
            sp = R.snap.regs[7] - 0x400 - 4 - 2      # caller SP - far return - saved BP = callee BP
            ss = R.snap.regs[11]
            struct.pack_into('<hh', m, ss * 16 + sp - 4, pdy, pdx)   # [bp-4], [bp-2]
        R.run(name, 0x463, off, [], f, [], bytes(m))
lf = R.port.fn('e_line_init', None, ctypes.c_uint32, ctypes.c_int16, ctypes.c_int16)
ls = R.port.fn('e_line_step', None, ctypes.c_uint32, ctypes.c_uint16)
for k in range(200):
    m = bytearray(R.snap.mem); i = R.rnd.randrange(1, 0x6f); off = 0x3bce + i * 128
    tx, ty = R.rnd.randrange(-500, 3000), R.rnd.randrange(-500, 3000)
    R.run('line_init', 0x463, 0xb033, [R.ds, off, tx & 0xFFFF, ty & 0xFFFF], lf, [(R.ds << 16) | off, tx, ty], bytes(m))
    for j in range(5): m[R.D + off + 0x15 + j*2] = R.rnd.randrange(256)
    for j in range(5): m[R.D + off + 0x16 + j*2] = R.rnd.choice([0, 0, 0xff])
    sp = R.rnd.randrange(1, 8)
    R.run('line_step', 0x463, 0xb0cb, [R.ds, off, sp], ls, [(R.ds << 16) | off, sp], bytes(m))
R.report()
