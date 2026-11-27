"""HUD: s0000_02bc (bars/lives/counters), 0069/00f6/019b/0229, 05ca radio message, 08e3 radar."""
import sys, os, struct, ctypes
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner
R = Runner(21); D = R.D
hud = R.port.fn('m_hud', None, ctypes.c_uint8)
msg = R.port.fn('m_hud_message', None)
radar = R.port.fn('m_radar', None)
def base(rnd):
    m = bytearray(R.snap.mem)
    m[D + 0x989e] = rnd.randrange(1, 8)
    m[D + 0x98a4] = rnd.choice([0, 1, 2, 3, 5, 33, 50, 99, 100, 101, 150, 200, 255])
    for o in (0x989f, 0x98a0, 0x98a1, 0x98a2, 0x98a3): m[D + o] = rnd.choice([0, 1, 5, 17, 18, 40])
    struct.pack_into('<h', m, D + 0x989c, rnd.choice([-5, 0, 1, 2, 3, 5, 10, 25, 33, 50, 99, 100, 101, 250, 1000, rnd.randrange(0, 300)]))
    m[D + 0x0553] = rnd.choice([0, 1, 2, 5, 6, 9])
    for o in (0x11c, 0x11e, 0x120): struct.pack_into('<H', m, D + o, rnd.choice([0, 1, 5, 20, 33, 40]))
    struct.pack_into('<H', m, D + 0x7361, rnd.choice([0, 10, 3, 20]))
    struct.pack_into('<H', m, D + 0x9896, rnd.choice([0, 3, 12, 150]))
    struct.pack_into('<I', m, D + 0x98a6, rnd.choice([0, 7, 123456, 99999999, 2**31 - 1]))
    struct.pack_into('<H', m, D + 0x989a, rnd.choice([0, 5, 1234, 65535]))
    m[D + 0xf72b] = rnd.randrange(1, 5); m[D + 0xf72c] = rnd.randrange(1, 6)
    struct.pack_into('<I', m, D + 0x1848, rnd.getrandbits(32))
    return m
for k in range(500):
    m = base(R.rnd)
    f = R.rnd.randrange(2)
    R.run('hud', 0, 0x02bc, [f], hud, (f,), bytes(m))
for k in range(500):
    rnd = R.rnd; m = base(rnd)
    struct.pack_into('<H', m, D + 0x11a, rnd.choice([0, 0, 0, 2]))
    m[D + 0x552] = rnd.choice([0, 2, 3, 3, 3, 4, 5]); m[D + 0x135] = rnd.choice([0, 1, 5, 10, 11, 20])
    m[D + 0x134] = rnd.randrange(2)
    txt = rnd.choice([b'', b'Hello^World', b'^abc', b'A^', b'Rescue all the captives!^Go Harry', b'x' * 50 + b'^yy'])
    m[D + 0x98ba] = len(txt); m[D + 0x98bb:D + 0x98bb + len(txt)] = txt
    line = rnd.choice([b'', b'Hi', b'Some line of text'])
    # an empty line shown in state 3 draws 65536 characters of whatever follows the string (stack
    # garbage in the original): undefined, so not compared
    if m[D + 0x552] == 3 and m[D + 0x134] and not line: line = b'Hi'
    m[D + 0x1bfa] = len(line); m[D + 0x1bfb:D + 0x1bfb + len(line)] = line
    R.run('hud_message', 0, 0x05ca, [], msg, (), bytes(m))
for k in range(200):
    rnd = R.rnd; m = base(rnd)
    struct.pack_into('<H', m, D + 8, rnd.choice([1, 2, 4, 8]))
    px, py = struct.unpack_from('<hh', m, D + 0x734f)
    for i in range(1, 21):
        sl = rnd.randrange(1, 0x6f); struct.pack_into('<H', m, D + 0x9816 + 6 * i, sl)
        a = D + 0x3bce + sl * 128
        if rnd.random() < 0.4:
            m[a] = rnd.choice([0x1b, 0x1c, 0x4b])
            struct.pack_into('<hh', m, a + 1, px + rnd.randrange(-300, 300), py + rnd.randrange(-200, 200))
    R.run('radar', 0, 0x08e3, [], radar, (), bytes(m))
R.report()
