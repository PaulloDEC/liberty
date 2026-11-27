import sys, os, random, ctypes, struct
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
snap = T.Snapshot.load(os.path.join(T.ROOT, 'work', 'snap_f60.pkl'))
orig, port = T.Orig(snap), T.Port()
ds = snap.ds; D = ds * 16; DSR = [(D, 0x10000)]
rnd = random.Random(2)
u8, u16, i16, i8, u32 = ctypes.c_uint8, ctypes.c_uint16, ctypes.c_int16, ctypes.c_int8, ctypes.c_uint32
stats = {}
def run(name, seg, off, args, cfn, cargs, m, retmask=0xFF):
    orig.reset(m); ax, dx = orig.call(seg, off, args)
    port.load(m, ds); r = cfn(*cargs)
    d = T.diff(orig.mem(), port.mem(), DSR)
    ok = not d and (retmask == 0 or (ax & retmask) == ((r or 0) & retmask))
    s = stats.setdefault(name, [0, 0, {}]); s[0 if ok else 1] += 1
    if ok and retmask: s[2][r] = s[2].get(r, 0) + 1
    if not ok and s[1] <= 5: print(f'FAIL {name} {args} o={ax:04x} c={r} {T.fmt_diff(d, ds)}')

rand = port.fn('tp_random', u16, u16)
for k in range(300):
    m = bytearray(snap.mem); struct.pack_into('<I', m, D + 0x1848, rnd.getrandbits(32)); m = bytes(m)
    rng = rnd.choice([1, 2, 7, 100, 0x8000, 0xffff, rnd.randrange(65536)])
    run('random', 0x16d2, 0x1346, [rng], rand, [rng], m, 0xFFFF)

touch = port.fn('e_player_touches', u8, u8)
for k in range(300):
    m = bytearray(snap.mem)
    # move player near some actor and randomise frames
    i = rnd.randrange(1, 0x6f); a = D + 0x3bce + i * 128
    ax_, ay_ = struct.unpack_from('<hh', m, a + 1)
    struct.pack_into('<hh', m, D + 0x734f, ax_ + rnd.randrange(-40, 40), ay_ + rnd.randrange(-40, 40))
    if rnd.random() < 0.3: m[a + 0x23] = 1
    if rnd.random() < 0.2: m[a] = 0x32; struct.pack_into('<HH', m, a + 0x1f, rnd.randrange(80), rnd.randrange(80))
    t = m[a] if rnd.random() < 0.7 else rnd.randrange(256)
    run('player_touches', 0x463, 0x077c, [t], touch, [t], bytes(m))

walk = port.fn('e_walk', u8, u32, i8)
for k in range(600):
    m = bytearray(snap.mem)
    if rnd.random() < 0.3: off = 0x734e
    else:
        while True:
            i = rnd.randrange(1, 0x6f); off = 0x3bce + i * 128
            if m[D + off]: break
    x, y = struct.unpack_from('<hh', m, D + off + 1)
    struct.pack_into('<hh', m, D + off + 1, x + rnd.randrange(-24, 24), y + rnd.randrange(-24, 24))
    dx = rnd.randrange(-8, 9)
    ptr = (ds << 16) | off
    run('walk', 0x463, 0x04ad, [ds, off, dx & 0xFFFF], walk, [ptr, dx], bytes(m))
for n, (p, f, hist) in stats.items(): print(f'{n}: {p} passed, {f} failed  results={dict(sorted(hist.items())[:6])}')
