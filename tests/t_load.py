"""Loaders on the bank layer: PCX s10f8_03c5.  Compared: VRAM, the palette buffers and the bank
unit's eof/size variables (the original's temp file, file records and freed heap scratch are not
part of the port's model)."""
import sys, os, struct, ctypes
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner
import h5test as T
R = Runner(3); D = R.D
pcx = R.port.fn('g_load_pcx', None, ctypes.c_uint32)
NAMES = [n for n in sorted(os.listdir(os.path.join(T.ROOT, 'work', 'ext', 'HARRY'))) if n.upper().endswith('.PCX')]
RANGES = [(0xA0000, 0x10000), (D + 0xf308, 0x300), (D + 0xbd96, 0x300), (D + 0xc096, 0x300), (D + 0xf9ba, 1), (D + 0xf9da, 4)]
stats = [0, 0]
for name in NAMES:
    for mono in (0,):
        m = bytearray(R.snap.mem)
        s = name.lower().encode(); m[D + 0x9000] = len(s); m[D + 0x9001:D + 0x9001 + len(s)] = s
        m[D + 0x0eb7] = 0; m[D + 0xf71a] = mono
        R.orig.reset(bytes(m)); R.orig.call(0x10f8, 0x03c5, [R.ds, 0x9000])
        R.port.load(bytes(m), R.ds); pcx((R.ds << 16) | 0x9000)
        d = T.diff(R.orig.mem(), R.port.mem(), RANGES)
        stats[0 if not d else 1] += 1
        if d: print('FAIL', name, T.fmt_diff(d, R.ds)[:300])
print(f'load_pcx: {stats[0]} passed, {stats[1]} failed')

def pstr(m, off, s):
    s = s.encode(); m[D + off] = len(s); m[D + off + 1:D + off + 1 + len(s)] = s
def check(name, seg, off, fn, ranges_fn, m):
    R.orig.reset(bytes(m)); R.orig.call(seg, off, [R.ds, 0x9000])
    R.port.load(bytes(m), R.ds); fn((R.ds << 16) | 0x9000)
    om = R.orig.mem(); rr = ranges_fn(om)
    d = T.diff(om, R.port.mem(), rr)
    s = R.stats.setdefault(name, [0, 0]); s[0 if not d else 1] += 1
    if d: print('FAIL', name, T.fmt_diff(d, R.ds)[:400])
u32 = ctypes.c_uint32
# frames: descriptor words +9/+0Bh come from an uninitialised local in the original
def fr_ranges(om):
    rr = []
    for i in range(0x200):
        e = D + 0xc396 + i * 21; rr += [(e, 9), (e + 0xd, 8)]
    return rr + [(D + 0xf2ca, 2)]
m = bytearray(R.snap.mem); pstr(m, 0x9000, 'harry.hsb')
check('load_frames', 0x10f8, 0x0712, R.port.fn('g_load_frames', None, u32), fr_ranges, m)
m = bytearray(R.snap.mem); pstr(m, 0x9000, 'alien.ICO')
check('load_icons', 0x10f8, 0x091a, R.port.fn('g_load_icons', None, u32), lambda om: [(D + 0xed96, 0x42f)], m)
for n in ('mission1.chr', 'mission2.chr', 'mission3.chr', 'mission4.chr'):
    m = bytearray(R.snap.mem); pstr(m, 0x9000, n)
    b1o, b1s = struct.unpack_from('<HH', m, D + 0xf2e6)
    check('load_tiles', 0x10f8, 0x0a6a, R.port.fn('g_load_tiles', None, u32),
          lambda om: [(b1s * 16 + b1o, 0x10000), (D + 0xba12, 0x100)], m)
def heap_ranges(segoffs):
    def f(om):
        rr = [(D + 0x1824, 0x0c)]
        for so in segoffs:
            sg = struct.unpack_from('<H', om, D + so)[0]
            if sg: 
                sz = struct.unpack_from('<H', om, (sg - 1) * 16 + 0xe)[0]
                rr += [(D + so, 2), ((sg - 1) * 16 + 0xa, sz - 0x10 + 6 if sz else 6)]
        return rr
    return f
m = bytearray(R.snap.mem); pstr(m, 0x9000, 'font-d.fnt')
check('load_font', 0x10f8, 0x1d24, R.port.fn('g_load_font', None, u32), lambda om: heap_ranges([0xbd12])(om) + [(D + 0xbd14, 2)], m)
m = bytearray(R.snap.mem); pstr(m, 0x9000, 'harry1.jft')
check('load_bigfont', 0x10f8, 0x1dbf, R.port.fn('g_load_bigfont', None, u32), heap_ranges([0xbb12 + 2 * c for c in range(256)]), m)
# proportional text on top of the original's loaded font
m = bytearray(R.snap.mem); pstr(m, 0x9000, 'harry1.jft')
R.orig.reset(bytes(m)); R.orig.call(0x10f8, 0x1dbf, [R.ds, 0x9000]); fm = R.orig.mem()
bt = R.port.fn('g_bigtext', None, ctypes.c_uint16, ctypes.c_uint16, u32)
for k, (x, y, txt) in enumerate([(0x7e, 0x96, 'ZONE 3'), (0x74, 0x96, 'BOSS ZONE'), (0x64, 0xb4, 'Loading level...'),
                                  (300, 190, 'Clipped right and bottom'), (0, 0, '<F2> Save')]):
    m = bytearray(fm); pstr(m, 0x9100, txt)
    R.orig.reset(bytes(m)); R.orig.call(0x10f8, 0x2023, [x & 0xffff, y & 0xffff, R.ds, 0x9100])
    R.port.load(bytes(m), R.ds); bt(x & 0xffff, y & 0xffff, (R.ds << 16) | 0x9100)
    d = T.diff(R.orig.mem(), R.port.mem(), [(0xA0000, 0x10000), (D + 0xf2e0, 2)])
    st = R.stats.setdefault('bigtext', [0, 0]); st[0 if not d else 1] += 1
    if d: print('FAIL bigtext', txt, T.fmt_diff(d, R.ds)[:300])
R.report()

