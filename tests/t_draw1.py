import sys, os, random, ctypes, struct
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
snap = T.Snapshot.load(os.path.join(T.ROOT, 'work', 'snap_f60.pkl'))
orig, port = T.Orig(snap), T.Port()
ctypes.c_char.in_dll(port.lib, 'g_datadir')
ctypes.memmove(ctypes.addressof(ctypes.c_char.in_dll(port.lib, 'g_datadir')), (T.RUN + '\0').encode(), len(T.RUN) + 1)
ds = snap.ds; D = ds * 16
rnd = random.Random(4)
u8, u16, i16, u32 = ctypes.c_uint8, ctypes.c_uint16, ctypes.c_int16, ctypes.c_uint32
RANGES = T.conv_ranges(snap)      # all conventional memory except the stack
stats = {}
def run(name, seg, off, args, cfn, cargs, m, retmask=0):
    orig.reset(m); ax, _ = orig.call(seg, off, args); port.load(m, ds); r = cfn(*cargs)
    d = T.diff(orig.mem(), port.mem(), RANGES)
    ok = not d and (not retmask or (ax & retmask) == (r & retmask))
    s = stats.setdefault(name, [0, 0]); s[0 if ok else 1] += 1
    if not ok and s[1] <= 4: print(f'FAIL {name} {args} o={ax:04x} c={r} {T.fmt_diff(d, ds)}')
nframes = struct.unpack_from('<H', snap.mem, D + 0xf2ca)[0]
print('frames', nframes, 'loaded', sum(snap.mem[D + 0xc396 + f*21] for f in range(nframes)))
fd = port.fn('g_frame_data', u32, u16)
for k in range(150):
    f = rnd.randrange(nframes)
    run('frame_data', 0x10f8, 0x17b3, [f], fd, [f], snap.mem, 0xFFFF)
spr = port.fn('g_sprite', None, u16, i16, i16, u8, u8)
for k in range(300):
    while True:
        f = rnd.randrange(nframes)
        if struct.unpack_from('<H', snap.mem, D + 0xc396 + f*21 + 5)[0] > 1: break
    a = [f, rnd.randrange(-80, 330), rnd.randrange(-80, 180), rnd.choice([0, 0, 1]), rnd.choice([0, 0, 0, 15, 200])]
    run('sprite', 0x10f8, 0x1983, [x & 0xFFFF for x in a], spr, a, snap.mem)
vis = port.fn('e_on_screen', u8, u32)
for k in range(300):
    m = bytearray(snap.mem); i = rnd.randrange(1, 0x6f); off = 0x3bce + i*128
    struct.pack_into('<hh', m, D + off + 1, rnd.randrange(-300, 1400), rnd.randrange(-300, 2600))
    if rnd.random() < 0.2: m[D + off] = rnd.choice([0xf, 0x31, 0x32, 0x38])
    run('on_screen', 0x463, 0xbafa, [ds, off], vis, [(ds << 16) | off], bytes(m), 0xFF)
for fn_, off_ in (('e_draw_actors', 0xb669), ('e_draw_shots', 0xb75a), ('e_draw_front', 0xb80a)):
    f_ = port.fn(fn_, None)
    for k in range(25):
        m = bytearray(snap.mem)
        for i in range(1, 0x6f):
            a = D + 0x3bce + i * 128
            if m[a] and rnd.random() < 0.3: m[a + 0x11] = rnd.choice([0, 7]); m[a + 0x23] = rnd.choice([0, 1])
        run(fn_, 0x463, off_, [], f_, [], bytes(m))
dp = port.fn('m_draw_player', None)
for k in range(30):
    m = bytearray(snap.mem); m[D + 0x98ac] = rnd.choice([0, 0x12, 0x13, 0x15]); m[D + 0x735f] = rnd.choice([0, 9]); m[D + 0x735e] = rnd.choice([0, 1])
    run('draw_player', 0x0000, 0x3e35, [0], dp, [], bytes(m))
for n, (p, f) in stats.items(): print(f'{n}: {p} passed, {f} failed')
