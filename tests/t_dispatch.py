"""s0463_b1aa (actor/shot dispatcher): one full logic pass from the gameplay snapshot, and from
variants with random actors of every ported type dropped into free slots near the player."""
import sys, os, struct, random
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner
R = Runner(77)
f = R.port.fn('e_update_actors', None)
TYPES = [3, 4, 5, 6, 9, 0xa, 0xb, 0xc, 0xd, 0xe, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a,
         0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x24, 0x26, 0x28, 0x29, 0x2b, 0x2c, 0x2d,
         0x30, 0x31, 0x32, 0x35, 0x36, 0x38, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x42, 0x44, 0x45,
         0x46, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f, 0x50, 0x51, 0x52]
SHOTS = [7, 8, 0x25, 0x27, 0x2e, 0x33, 0x37]
N = int(os.environ.get('N', 120))
for k in range(N):
    m = bytearray(R.snap.mem)
    if k:
        D = R.D
        px, py = struct.unpack_from('<hh', m, D + 0x734f)
        free = [i for i in range(1, 0x6f) if m[D + 0x3bce + i*128] == 0]
        for i in R.rnd.sample(free, min(len(free), R.rnd.randrange(1, 12))):
            a = D + 0x3bce + i*128
            m[a:a+128] = bytes(128)
            m[a] = R.rnd.choice(TYPES); m[a + 0xd] = R.rnd.choice([0, 0, 1])
            struct.pack_into('<hh', m, a + 1, px + R.rnd.randrange(-120, 120), py + R.rnd.randrange(-80, 40))
            struct.pack_into('<HH', m, a + 0xb, R.rnd.randrange(1, 300), R.rnd.randrange(1, 0x6e))
            struct.pack_into('<H', m, a + 0x13, R.rnd.randrange(40))
        for i in R.rnd.sample(range(1, 26), R.rnd.randrange(0, 4)):
            s = D + 0x734e + i*128
            if m[s]: continue
            m[s:s+128] = bytes(128); m[s] = R.rnd.choice(SHOTS)
            struct.pack_into('<hh', m, s + 1, px + R.rnd.randrange(-60, 60), py + R.rnd.randrange(-40, 20))
            struct.pack_into('<hhH', m, s + 7, R.rnd.randrange(-8, 9), R.rnd.randrange(-8, 9), R.rnd.randrange(1, 300))
        struct.pack_into('<I', m, D + 0x1848, R.rnd.getrandbits(32))
    R.run('dispatch', 0x0463, 0xb1aa, [], f, (), bytes(m))
R.report()
