"""s10c7_0128 pre-level screen, s149c_0014 CFG load, s0000_4455 asset loading (frames/font/icons;
SFX off), s10f8_2340 gfx init."""
import sys, os, struct, ctypes
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner, para_slack
R = Runner(14); D = R.D
argv = (ctypes.c_char_p * 2)(b'harry5', b'-RUN')
ctypes.c_int.in_dll(R.port.lib, 'tp_argc').value = 2
ctypes.c_void_p.in_dll(R.port.lib, 'tp_argv').value = ctypes.cast(argv, ctypes.c_void_p).value
pre = R.port.fn('m_prelevel', None)
def big_slack(om): return para_slack(om, D, [0xbb12 + 2 * c for c in range(256)])
for k in range(12):
    rnd = R.rnd; m = bytearray(R.snap.mem)
    m[D + 0xf72b] = rnd.randrange(1, 5); m[D + 0xf72c] = rnd.randrange(1, 6); m[D + 0x0fec] = rnd.choice([0, 0, 1])
    R.run('prelevel', 0x10c7, 0x0128, [], pre, (), bytes(m), big_slack)
for k in range(2):
    m = bytearray(R.snap.mem); m[D + 0xf71c] = 1
    R.run('load_assets', 0, 0x4455, [], R.port.fn('m_load_assets', None), (), bytes(m),
          lambda om: para_slack(om, D, [0xbd12]) + [(D + 0xc396 + i * 21 + 9, 4) for i in range(0x200)])
m = bytearray(R.snap.mem)
R.run('load_cfg', 0x149c, 0x0014, [], R.port.fn('m_load_cfg', None), (), bytes(m))
R.report()
