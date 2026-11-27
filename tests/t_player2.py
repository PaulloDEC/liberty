import sys, os, random, ctypes, struct
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
snap = T.Snapshot.load(os.path.join(T.ROOT, 'work', 'snap_f60.pkl'))
orig, port = T.Orig(snap), T.Port()
ctypes.memmove(ctypes.addressof(ctypes.c_char.in_dll(port.lib, 'g_datadir')), (T.RUN + '\0').encode(), len(T.RUN) + 1)
ds = snap.ds; D = ds * 16; RANGES = T.conv_ranges(snap) + [(0xA0000, 0x10000)]
rnd = random.Random(9)
stats = {}
def run(name, seg, off, args, cfn, cargs, m):
    orig.reset(m); orig.call(seg, off, args); port.load(m, ds); cfn(*cargs)
    d = T.diff(orig.mem(), port.mem(), RANGES)
    s = stats.setdefault(name, [0, 0]); s[0 if not d else 1] += 1
    if d and s[1] <= 3: print(f'FAIL {name} {args} {T.fmt_diff(d, ds)}')
fgseg = struct.unpack_from('<H', snap.mem, D + 0xf2fc)[0]; W_ = struct.unpack_from('<H', snap.mem, D + 0xf2f4)[0]
def place_tile_under(m, tiles):
    x, y = struct.unpack_from('<hh', m, D + 0x734f)
    for dy, dx in ((0x25, 0x10), (0x15, 0x10), (0x15, 0)):
        idx = ((y + dy) >> 4) * W_ + ((x + dx) >> 4)
        if rnd.random() < 0.7: m[fgseg * 16 + idx] = rnd.choice(tiles)
for k in range(400):
    m = bytearray(snap.mem)
    x, y = struct.unpack_from('<hh', m, D + 0x734f)
    struct.pack_into('<hh', m, D + 0x734f, x + rnd.randrange(-20, 20), y + rnd.randrange(-12, 12))
    m[D + 0xf72b] = rnd.randrange(1, 5)
    place_tile_under(m, [0x2e, 0x2f, 0x30, 0x31, 0x32, 0x34, 0x40, 0x42, 0x44, 0x46, 0x52, 0x54, 0x64, 0x66, 0x88, 0x89, 1, 5])
    run('conveyors', 0, 0x1fa1, [], port.fn('m_conveyors', None), [], bytes(m))
for k in range(50):
    m = bytearray(snap.mem); m[D + 0x98aa] = rnd.randrange(5)
    run('check_dying', 0, 0x1f6f, [], port.fn('m_check_dying', None), [], bytes(m))
for k in range(150):
    m = bytearray(snap.mem); m[D + 0x989e] = rnd.randrange(1, 7)
    for a in (0x989f, 0x98a0, 0x98a1, 0x98a2, 0x98a3): m[D + a] = rnd.choice([0, 0, 3])
    if rnd.random() < 0.5: struct.pack_into('<H', m, D + 0xec0, 0xffff)
    run('check_weapon', 0, 0x21f7, [], port.fn('m_check_weapon', None), [], bytes(m))
for name, fn_, off in (('fire2', 'm_fire_w2', 0x19f7), ('fire3', 'm_fire_w3', 0x19dd), ('fire4', 'm_fire_w4', 0x1a26),
                       ('fire5', 'm_fire_w5', 0x1a40), ('fire6', 'm_fire_w6', 0x1983), ('flame', 'm_fire_flame', 0x0b8f)):
    for k in range(40):
        m = bytearray(snap.mem); m[D + 0xac5d] = rnd.randrange(2); m[D + 0x735e] = rnd.randrange(2)
        m[D + 0xf718] = rnd.choice([0, 4])
        for i in range(1, 26):
            if rnd.random() < 0.3: m[D + 0x734e + i*128] = rnd.choice([0, 5])
        run(name, 0, off, [], port.fn(fn_, None), [], bytes(m))
for n, (p, f) in stats.items(): print(f'{n}: {p} passed, {f} failed')
