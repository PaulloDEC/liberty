import sys, os, random, ctypes, struct
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
snap = T.Snapshot.load(os.path.join(T.ROOT, 'work', 'snap_f60.pkl'))
orig, port = T.Orig(snap), T.Port()
ds = snap.ds; D = ds * 16
rnd = random.Random(3)
u8, u16, i16 = ctypes.c_uint8, ctypes.c_uint16, ctypes.c_int16
buf0 = struct.unpack_from('<HH', snap.mem, D + 0xf2e2); B0 = buf0[1] * 16
RANGES = [(D, 0x10000), (B0, 0x10010), (0xA0000, 0x10000)]
stats = {}
def run(name, seg, off, args, cfn, cargs, m):
    orig.reset(m); orig.call(seg, off, args); port.load(m, ds); cfn(*cargs)
    d = T.diff(orig.mem(), port.mem(), RANGES)
    s = stats.setdefault(name, [0, 0]); s[0 if not d else 1] += 1
    if d and s[1] <= 4: print(f'FAIL {name} {args} {T.fmt_diff(d, ds)}')
to, tm = port.fn('g_tile_opaque', None, u8, i16, i16), port.fn('g_tile_masked', None, u8, i16, i16)
for k in range(150):
    a = [rnd.randrange(256), rnd.randrange(-20, 170), rnd.randrange(-20, 420)]
    run('tile_opaque', 0x10f8, 0x14d8, [a[2], a[1], a[0]], to, a, snap.mem)
    run('tile_masked', 0x10f8, 0x0b24, [a[2], a[1], a[0]], tm, a, snap.mem)
dl = port.fn('g_draw_layer', None, u16, u8)
for k in range(60):
    m = bytearray(snap.mem)
    for lay in (0xf2ea, 0xf2f4):
        struct.pack_into('<HH', m, D + lay + 4, rnd.randrange(0, 900), rnd.randrange(0, 2300))
    mode = rnd.randrange(2); lay = rnd.choice([0xf2ea, 0xf2f4])
    run('draw_layer', 0x10f8, 0x1588, [ds, lay, mode], dl, [lay, mode], bytes(m))
pr = port.fn('g_present', None)
for k in range(5):
    run('present', 0x10f8, 0x16f4, [], pr, [], snap.mem)
for n, (p, f) in stats.items(): print(f'{n}: {p} passed, {f} failed')
