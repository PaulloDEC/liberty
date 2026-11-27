"""Demo playback s0000_41ac, pause s0000_408c (P not held), quit s0000_42c1 (demo mode)."""
import sys, os, struct
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner
R = Runner(12); D = R.D
play = R.port.fn('m_demo_play', None); pause = R.port.fn('m_pause', None); quit_ = R.port.fn('m_quit_prompt', None)
for k in range(200):
    rnd = R.rnd; m = bytearray(R.snap.mem)
    n = rnd.randrange(10, 200) * 5
    for i in range(n): m[D + 0x1c2e + i] = rnd.randrange(256)
    struct.pack_into('<HH', m, D + 0x33a0, rnd.randrange(0, n // 5 - 1) * 5, n)
    for j in range(0x80): m[D + 0xf832 + j] = 1 if rnd.random() < 0.03 else 0
    R.run('demo_play', 0, 0x41ac, [], play, (), bytes(m))
for k in range(20):
    m = bytearray(R.snap.mem); m[D + 0xac62 + 0x19] = 0
    R.run('pause', 0, 0x408c, [], pause, (), bytes(m))
    m[D + 0x0fec] = 1
    R.run('quit_demo', 0, 0x42c1, [], quit_, (), bytes(m))
import ctypes
ol = R.port.fn('m_outline', None, ctypes.c_uint32, *([ctypes.c_uint16] * 5), ctypes.c_uint8)
for k in range(60):
    rnd = R.rnd; m = bytearray(R.snap.mem)
    x1 = rnd.randrange(0, 300); y1 = rnd.randrange(0, 190); x2 = x1 + rnd.randrange(-2, 30); y2 = y1 + rnd.randrange(1, 12); c = rnd.randrange(256)
    x2 &= 0xffff
    R.run('outline', 0, 0x25ed, [0xa000, 0, x1, y1, x2, y2, 0x140, c], ol, (0xa0000000, x1, y1, x2, y2, 0x140, c), bytes(m))
R.report()
