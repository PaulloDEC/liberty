"""INT 8 handler s0463_bcc5/bccd (e_timer_tick) and palette cycling s10f8_0570."""
import sys, os, struct
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner
R = Runner(5); D = R.D
# the BIOS tick count (0040:006C) is advanced by the chained BIOS handler: platform territory
rr = []
for a, n in R.RANGES:
    if a <= 0x46c < a + n: rr += [(a, 0x46c - a), (0x471, a + n - 0x471)]
    else: rr.append((a, n))
R.RANGES = rr
tick = R.port.fn('e_timer_tick', None)
cyc = R.port.fn('g_pal_cycle', None, __import__('ctypes').c_uint8, __import__('ctypes').c_uint8, __import__('ctypes').c_int8)
for k in range(400):
    m = bytearray(R.snap.mem); rnd = R.rnd
    m[D + 0xb90] = rnd.randrange(256); struct.pack_into('<H', m, D + 0xb92, rnd.randrange(65536))
    m[D + 0xb94] = rnd.choice([0, 0, 0, 1]); m[D + 0x054c] = rnd.randrange(2); m[D + 0x3908] = 0
    m[D + 0xf2d6] = rnd.randrange(2)
    for i in range(1, 6):
        lo = rnd.randrange(0, 250); hi = lo + rnd.randrange(0, 6)
        struct.pack_into('<BB', m, D + 0xf2ca + 2*i, hi if rnd.random() < 0.7 else 0, lo if rnd.random() < 0.9 else 0)
    m[D + 0xf74c] = rnd.randrange(2); struct.pack_into('<H', m, D + 0x9896, rnd.choice([0, 2]))
    m[D + 0xaa77] = rnd.randrange(6); m[D + 0xaa78] = rnd.randrange(6); m[D + 0xaa76] = rnd.randrange(256)
    m[D + 0xf718] = rnd.choice([0, 4])
    m[D + 0x5ba] = rnd.randrange(2); struct.pack_into('<h', m, D + 0x5b8, rnd.choice([0, 3]))
    for j in range(0x80): m[D + 0xf832 + j] = 1 if rnd.random() < 0.05 else 0
    R.run('timer_isr', 0x463, 0xbcc5, [0x0002], tick, (), bytes(m))
for k in range(200):
    m = bytearray(R.snap.mem); rnd = R.rnd
    lo = rnd.randrange(0, 254); hi = min(255, lo + rnd.randrange(0, 20)); d = rnd.choice([1, 1, -1])
    if d < 0 and hi == lo: hi = lo + 1
    R.run('pal_cycle', 0x10f8, 0x0570, [lo, hi, d & 0xffff], cyc, (lo, hi, d), bytes(m))
R.report()
