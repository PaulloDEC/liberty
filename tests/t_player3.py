"""s0000_230d player tick (with camera 0ab0, shop 1a9c, lift 1a5d and death states 17c2/154e/1680),
avoiding the paths that leave the module or run the not-yet-ported intro/frame routines."""
import sys, os, random, struct
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner
R = Runner(31)
D = R.D
tick = R.port.fn('m_player_tick', None)
cam = R.port.fn('m_camera', None)
STATES = [0, 0, 7, 7, 0xa, 0xb, 0xc, 0xf, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x15, 0x16]
N = int(os.environ.get('N', 600))
for k in range(N):
    m = bytearray(R.snap.mem); rnd = R.rnd
    px, py = struct.unpack_from('<hh', m, D + 0x734f)
    struct.pack_into('<hh', m, D + 0x734f, px + rnd.randrange(-30, 30), py + rnd.randrange(-20, 20))
    st = rnd.choice(STATES); m[D + 0x98ac] = st
    m[D + 0x98aa] = rnd.choice([0, 0, 0, 1])
    struct.pack_into('<h', m, D + 0x989c, rnd.choice([100, 40, 1, 0]))
    struct.pack_into('<H', m, D + 0x9898, rnd.choice([0, 0, 3]))
    for o in (0xac5a, 0xac5b, 0xac5c, 0xac5d, 0xac5e, 0xac5f): m[D + o] = rnd.choice([0, 0, 1])
    m[D + 0x989e] = rnd.randrange(1, 7)
    for o in (0x989f, 0x98a0, 0x98a1, 0x98a2, 0x98a3): m[D + o] = rnd.choice([0, 1, 3])
    for o in (0x1d2, 0x1d3, 0x1d4, 0x1d5, 0x1d6): m[D + o] = rnd.choice([0, 1, 2])
    m[D + 0x98a4] = rnd.choice([0, 1, 50])
    m[D + 0x0553] = rnd.choice([1, 3])            # lives > 0: never game over
    m[D + 0x0fec] = 0                             # not a demo
    m[D + 0x0006] = rnd.randrange(2)
    struct.pack_into('<H', m, D + 0x7361, rnd.randrange(30))     # player +13h counter
    struct.pack_into('<h', m, D + 0x0560, py - 0x34 + rnd.randrange(-40, 40))
    m[D + 0x0112] = rnd.randrange(2)
    # shop
    m[D + 0x1c24] = rnd.randrange(7)
    for i in range(6): m[D + 0x1c27 + i] = rnd.choice([5, 50, 200])
    struct.pack_into('<H', m, D + 0x989a, rnd.choice([0, 60, 300]))
    struct.pack_into('<H', m, D + 0x1ce, rnd.choice([0, 0, 4])); m[D + 0x1d0] = rnd.randrange(2)
    struct.pack_into('<H', m, D + 0x11a, rnd.choice([0, 0, 2])); m[D + 0x552] = 0; m[D + 0x98ba] = rnd.choice([0, 0, 3])
    m[D + 0x054d] = rnd.randrange(2)
    if st == 0x15 and rnd.random() < 0.7:
        m[D + 0xac5c] = 1; m[D + 0xac5e] = 1; m[D + 0x98aa] = 0; struct.pack_into('<H', m, D + 0x1ce, 0)
    # death states: phase 1 only (phase 2/3 run the level intro), and keep 13h away from its end
    m[D + 0x1a8] = 1; m[D + 0x17e] = 1; m[D + 0x196] = rnd.choice([1, 1, 2])
    struct.pack_into('<H', m, D + 0x1a6, rnd.randrange(0, 13)); m[D + 0x1a9] = rnd.choice([0, 1, 4, 50, 99])
    struct.pack_into('<H', m, D + 0x17c, rnd.randrange(0, 0x13))
    struct.pack_into('<H', m, D + 0x194, rnd.randrange(0, 8)); struct.pack_into('<H', m, D + 0x198, rnd.randrange(0, 12))
    struct.pack_into('<I', m, D + 0x1848, rnd.getrandbits(32))
    R.run('player_tick', 0, 0x230d, [], tick, (), bytes(m))
    R.run('camera', 0, 0x0ab0, [], cam, (), bytes(m))
R.report()
