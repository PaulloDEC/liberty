import sys, os, ctypes
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner
R = Runner(12); i16, u16 = ctypes.c_int16, ctypes.c_uint16
f = R.port.fn('e_brute', None, i16, u16, u16, u16)
PARAMS = {3: [0x14, 0x5a, 0x60, 0x5e], 4: [0x14, 0x61, 0x67, 0x65]}
for k in range(800):
    typ = R.rnd.choice(list(PARAMS)); p = PARAMS[typ]
    m = bytearray(R.snap.mem)
    a = R.actor_state(m, R.rnd.randrange(1, 0x6f), typ, {0xd: R.rnd.choice([0, 1, 1, 3, 4, 4, 0xa])})
    import struct
    if m[a + 0xd] == 3: struct.pack_into('<H', m, a + 0xb, R.rnd.randrange(0x66, 0x71))
    if m[a + 0xd] == 4: struct.pack_into('<H', m, a + 0x24, R.rnd.randrange(0, 10))
    R.run('brute', 0x463, 0x1e45, p, f, p, bytes(m))
R.report()
