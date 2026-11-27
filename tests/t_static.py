import sys, os, ctypes
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner
R = Runner(13); i16, u16, u8 = ctypes.c_int16, ctypes.c_uint16, ctypes.c_uint8
f = R.port.fn('e_static_enemy', None, i16, u16, u16, i16, i16, i16, i16, u8)
p = [0x1e, 0x70, 0x76, 0x2a, 0x30, 3, 2, 1]
for k in range(500):
    m = bytearray(R.snap.mem); R.actor_state(m, R.rnd.randrange(1, 0x6f), 0xe, {0xd: R.rnd.choice([0, 1, 1, 1, 2])})
    R.run('static', 0x463, 0x1999, p, f, p, bytes(m))
R.report()
