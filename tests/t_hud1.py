import sys, os, random, ctypes, struct
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
snap = T.Snapshot.load(os.path.join(T.ROOT, 'work', 'snap_f60.pkl'))
orig, port = T.Orig(snap), T.Port()
ctypes.memmove(ctypes.addressof(ctypes.c_char.in_dll(port.lib, 'g_datadir')), (T.RUN + '\0').encode(), len(T.RUN) + 1)
ds = snap.ds; D = ds * 16
RANGES = T.conv_ranges(snap) + [(0xA0000, 0x10000)]
rnd = random.Random(8)
u8, u16, u32 = ctypes.c_uint8, ctypes.c_uint16, ctypes.c_uint32
stats = {}
def run(name, seg, off, args, cfn, cargs, m):
    orig.reset(m); orig.call(seg, off, args); port.load(m, ds); cfn(*cargs)
    d = T.diff(orig.mem(), port.mem(), RANGES)
    s = stats.setdefault(name, [0, 0]); s[0 if not d else 1] += 1
    if d and s[1] <= 3: print(f'FAIL {name} {args} {T.fmt_diff(d, ds)}')
nicons = 0
while struct.unpack_from('<H', snap.mem, D + 0xed96 + nicons*21 + 5)[0]: nicons += 1
print('icons', nicons)
icon = port.fn('g_icon', None, u16, u16, u16, u8)
for k in range(150):
    m = bytearray(snap.mem)
    if rnd.random() < 0.5: struct.pack_into('<H', m, D + 0xec0, 0xffff)
    a = [rnd.randrange(nicons), rnd.randrange(0, 300), rnd.randrange(0, 180), rnd.randrange(2)]
    run('icon', 0x10f8, 0x1b7b, a, icon, a, bytes(m))
txt = port.fn('g_text', None, u16, u16, u32, u8)
for k in range(100):
    m = bytearray(snap.mem); s = bytes(rnd.randrange(0x20, 0x7f) for _ in range(rnd.randrange(0, 20)))
    m[D + 0x9000] = len(s); m[D + 0x9001:D + 0x9001 + len(s)] = s
    a = [rnd.randrange(0, 200), rnd.randrange(0, 190), ds, 0x9000, rnd.randrange(2)]
    run('text', 0x10f8, 0x21d2, a, txt, [a[0], a[1], (ds << 16) | 0x9000, a[4]], bytes(m))
vf = port.fn('g_vfill', None, u16, u16, u16, u16, u8)
for k in range(60):
    x1 = rnd.randrange(300); y1 = rnd.randrange(200); a = [x1, y1, x1 + rnd.randrange(0, 20), y1 + rnd.randrange(-3, 15), rnd.randrange(256)]
    run('vfill', 0x10f8, 0x2264, a, vf, a, snap.mem)
rc = port.fn('g_rect', None, u32, u16, u16, u16, u16, u16, u8)
b0 = struct.unpack_from('<HH', snap.mem, D + 0xf2e2)
for k in range(60):
    x1 = rnd.randrange(390); y1 = rnd.randrange(150); a = [x1, y1, x1 + rnd.randrange(0, 15), y1 + rnd.randrange(0, 10), 0x198, rnd.randrange(256)]
    run('rect', 0x10f8, 0x0143, [b0[1], b0[0]] + a, rc, [(b0[1] << 16) | b0[0]] + a, snap.mem)
fl = port.fn('g_flash', None); run('flash', 0x10f8, 0x02d5, [], fl, [], snap.mem)
fo = port.fn('g_fade_out', None)
for k in range(3):
    m = bytearray(snap.mem); m[D + 0xeb0] = k & 1; m[D + 0xf610] = rnd.randrange(256)
    run('fade_out', 0x10f8, 0x1744, [], fo, [], bytes(m))
for n, (p, f) in stats.items(): print(f'{n}: {p} passed, {f} failed')
