"""Player state handlers + sound + input."""
import sys, os, random, ctypes, struct
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
snap = T.Snapshot.load(os.path.join(T.ROOT, 'work', 'snap_f60.pkl'))
orig, port = T.Orig(snap), T.Port()
ctypes.memmove(ctypes.addressof(ctypes.c_char.in_dll(port.lib, 'g_datadir')), (T.RUN + '\0').encode(), len(T.RUN) + 1)
ds = snap.ds; D = ds * 16; RANGES = T.conv_ranges(snap)
rnd = random.Random(6)
u8, i8 = ctypes.c_uint8, ctypes.c_int8
stats = {}
def run(name, seg, off, args, cfn, cargs, m):
    orig.reset(m); orig.call(seg, off, args); port.load(m, ds); cfn(*cargs)
    d = T.diff(orig.mem(), port.mem(), RANGES)
    s = stats.setdefault(name, [0, 0]); s[0 if not d else 1] += 1
    if d and s[1] <= 3: print(f'FAIL {name} {args} {T.fmt_diff(d, ds)}')
def perturb(m):
    for k in range(6): m[D + 0xac5a + k] = rnd.choice([0, 0, 1])          # input flags
    x, y = struct.unpack_from('<hh', m, D + 0x734f)
    struct.pack_into('<hh', m, D + 0x734f, x + rnd.randrange(-30, 30), y + rnd.randrange(-30, 30))
    m[D + 0x735e] = rnd.randrange(2)
    struct.pack_into('<H', m, D + 0x7361, rnd.randrange(10))
    struct.pack_into('<H', m, D + 0x18ec, rnd.choice([0, 3, 0x1f4, 0x1f8, 0x209, 0x20a]))
    for v in (0x13f, 0x142, 0x144, 0x146): m[D + v] = rnd.randrange(11)
    m[D + 0x19f8] = rnd.choice([0, 0, 1])
    struct.pack_into('<I', m, D + 0x1848, rnd.getrandbits(32))
for name, fn_, off in (('stand', 'm_state_stand', 0x13b6), ('respawn', 'm_state_respawn', 0x0be1),
                       ('duck', 'm_state_duck', 0x0c3c), ('walk_r', 'm_state_walk_right', 0x0c75),
                       ('walk_l', 'm_state_walk_left', 0x0d21), ('fidget', 'm_state_fidget', 0x1355)):
    f = port.fn(fn_, None)
    for k in range(200):
        m = bytearray(snap.mem); perturb(m)
        run(name, 0, off, [], f, [], bytes(m))
snd = port.fn('e_sound', None, u8, u8, u8, i8)
for k in range(200):
    m = bytearray(snap.mem); m[D + 0xf718] = rnd.choice([0, 1, 4])
    a = [rnd.randrange(256), rnd.randrange(256), rnd.randrange(256), rnd.randrange(0, 17)]
    run('sound', 0x463, 0x018f, a, snd, a, bytes(m))
poll = port.fn('in_poll', None)
for k in range(200):
    m = bytearray(snap.mem)
    for i in range(0x100): m[D + 0xac62 + i] = rnd.choice([0] * 6 + [1, 2, 0x80])
    for i in range(0x80): m[D + 0xf832 + i] = rnd.choice([0] * 6 + [1, 3])
    m[D + 0xf719] = rnd.choice([0, 1]); m[D + 0x0b9c] = rnd.choice([0, 1]); m[D + 0x0fec] = rnd.choice([0, 0, 1])
    for i in range(8): m[D + 0xb988 + i] = rnd.choice([0, 1]); m[D + 0xac5a + i] = rnd.randrange(3)
    run('in_poll', 0x104b, 0x000d, [], poll, [], bytes(m))
for n, (p, f) in stats.items(): print(f'{n}: {p} passed, {f} failed')
for name, fn_, off in (('fall', 'm_state_fall', 0x10ed), ('jet', 'm_state_jet', 0x0e13)):
    f = port.fn(fn_, None); stats.pop(name, None)
    for k in range(400):
        m = bytearray(snap.mem); perturb(m)
        m[D + 0x14d] = rnd.randrange(17); m[D + 0x14e] = rnd.randrange(-16, 17) & 0xff
        m[D + 0x148] = rnd.randrange(17); m[D + 0x149] = rnd.randrange(-16, 17) & 0xff
        m[D + 0x98a4] = rnd.choice([0, 3, 4, 5, 19, 20, 100]); m[D + 0x14a] = rnd.randrange(2)
        m[D + 0x4] = rnd.randrange(2); m[D + 0x14c] = rnd.randrange(2); m[D + 0x117] = rnd.randrange(60)
        m[D + 0xf72b] = rnd.choice([1, 2]); m[D + 0xf72c] = rnd.randrange(1, 6)
        run(name, 0, off, [], f, [], bytes(m))
    print(f'{name}: {stats[name][0]} passed, {stats[name][1]} failed')
