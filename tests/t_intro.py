"""s0000_2e00 level intro (start key held, or demo mode)."""
import sys, os, struct
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner
R = Runner(8); D = R.D
fn = R.port.fn('m_level_intro', None)
for k in range(24):
    rnd = R.rnd; m = bytearray(R.snap.mem)
    m[D + 0x1d8] = rnd.choice([0, 1, 2]); m[D + 0x0fec] = rnd.choice([0, 0, 1])
    for o in (0xac5e, 0xac5f): m[D + o] = 0
    for j in range(0x80): m[D + 0xac62 + j] = 0
    key = rnd.choice([0xac5e, 0xac5f, 0xac62 + 0x1c, 0xac62 + 0x1d, 0xac62 + 0x39]); m[D + key] = 1
    mi = rnd.randrange(1, 5); zo = rnd.choice([1, 2, 5])
    for off, v in ((0xb9aa, mi), (0xb994, zo)):
        s = str(v).encode(); m[D + off] = len(s); m[D + off + 1:D + off + 1 + len(s)] = s
    m[D + 0xf741] = rnd.choice([0xce, 0, 0x32, 7])
    struct.pack_into('<H', m, D + 0x9896, rnd.choice([0, 3]))
    R.run('level_intro', 0, 0x2e00, [], fn, (), bytes(m))
R.report()
