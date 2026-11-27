"""s0000_3e7a render frame (with 37b2 keys, HUD, radar, boss bar) and the wipe s0000_3d22.
Blocking keys (F1, F2, F10, T, M, J, debug combo) are not pressed; tick_count is pre-set so the
27 Hz wait falls through."""
import sys, os, struct
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner
R = Runner(41); D = R.D
fr = R.port.fn('m_frame_render', None)
wipe = R.port.fn('m_wipe', None)
KEYS = [0x49, 0x51, 2, 3, 4, 5, 6, 7, 0x13, 0x39, 0x30, 0x17, 0x22]
N = int(os.environ.get('N', 300))
for k in range(N):
    rnd = R.rnd; m = bytearray(R.snap.mem)
    struct.pack_into('<H', m, D + 0x0ec4, rnd.choice([2, 3]))
    struct.pack_into('<H', m, D + 0x054a, rnd.randrange(65536))
    m[D + 0xf74b] = rnd.randrange(2); m[D + 0x054d] = 0; m[D + 5] = rnd.choice([0, 0, 1])
    struct.pack_into('<i', m, D + 0x9890, rnd.choice([0, 1, 500]))
    for j in range(0x80): m[D + 0xac62 + j] = 0
    for key in rnd.sample(KEYS, rnd.choice([0, 0, 1, 2, 3])): m[D + 0xac62 + key] = 1
    m[D + 0xf934] = rnd.choice([0, 3])
    m[D + 0xac5c] = rnd.randrange(2); m[D + 0xac5d] = rnd.randrange(2); m[D + 0xac61] = rnd.randrange(2); m[D + 0xac60] = rnd.choice([0, 0, 1])
    struct.pack_into('<h', m, D + 2, rnd.choice([0, 5, -5, 20, -20, 15]))
    for o in (0x989f, 0x98a0, 0x98a1, 0x98a2, 0x98a3): m[D + o] = rnd.choice([0, 2])
    m[D + 0x989e] = rnd.randrange(1, 7)
    struct.pack_into('<H', m, D + 0x11a, rnd.choice([0, 0, 3])); struct.pack_into('<H', m, D + 0x9896, rnd.choice([0, 4]))
    m[D + 0xf74c] = rnd.randrange(2); struct.pack_into('<H', m, D + 0x7361, rnd.choice([0, 10, 7]))
    m[D + 0x552] = rnd.choice([0, 0, 2, 4]); m[D + 0x98ba] = 0
    struct.pack_into('<H', m, D + 8, rnd.choice([1, 4]))
    m[D + 0xf72c] = rnd.choice([1, 5, 5])
    if m[D + 0xf72c] == 5 and rnd.random() < 0.7:
        sl = rnd.randrange(1, 0x6f); a = D + 0x3bce + sl * 128
        m[a] = rnd.choice([0x3a, 0x3d, 0x46, 0x48]); m[a + 0x12] = rnd.choice([0, 1, 40, 0x6e, 0x90])
    struct.pack_into('<I', m, D + 0x1848, rnd.getrandbits(32))
    R.run('frame', 0, 0x3e7a, [], fr, (), bytes(m))
for k in range(3):
    m = bytearray(R.snap.mem); m[D + 0xf610] = R.rnd.choice([0, 100, 255])
    R.run('wipe', 0, 0x3d22, [], wipe, (), bytes(m))
R.report()
