"""s0000_32a8 map loader for every map (on top of the gameplay snapshot)."""
import sys, os, struct
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner, para_slack
import h5test as T
R = Runner(4); D = R.D
fn = R.port.fn('m_load_map', None)
maps = sorted(n[:-4].lower() for n in os.listdir(os.path.join(T.ROOT, 'work', 'ext', 'MAPS')) if n.upper().endswith('.GMF'))
for mp in maps:
    m = bytearray(R.snap.mem)
    mi = mp[1]
    for off, s in ((0xb9aa, mi), (0xb9c0, mp)):
        s = s.encode(); m[D + off] = len(s); m[D + off + 1:D + off + 1 + len(s)] = s
    struct.pack_into('<H', m, D + 0x9896, 0)
    ok = R.run('load_map', 0, 0x32a8, [], fn, (), bytes(m), lambda om: para_slack(om, D, (0xf2f2, 0xf2fc)))
    if not ok: print('map', mp)
R.report()
