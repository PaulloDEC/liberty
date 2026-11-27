import sys, os, random, ctypes, struct
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
snap = T.Snapshot.load(os.path.join(T.ROOT, 'work', 'snap_f60.pkl'))
orig, port = T.Orig(snap), T.Port()
ctypes.memmove(ctypes.addressof(ctypes.c_char.in_dll(port.lib, 'g_datadir')), (T.RUN + '\0').encode(), len(T.RUN) + 1)
ds = snap.ds; D = ds * 16; RANGES = T.conv_ranges(snap) + [(0xA0000, 0x10000)]
rnd = random.Random(10)
u8, u16, u32 = ctypes.c_uint8, ctypes.c_uint16, ctypes.c_uint32
stats = {}
def run(name, seg, off, args, cfn, cargs, m, retmask=0):
    orig.reset(m); ax, _ = orig.call(seg, off, args); port.load(m, ds); r = cfn(*cargs)
    d = T.diff(orig.mem(), port.mem(), RANGES)
    ok = not d and (not retmask or (ax & retmask) == (r & retmask))
    s = stats.setdefault(name, [0, 0, set()]); s[0 if ok else 1] += 1
    if retmask: s[2].add(r & retmask)
    if not ok and s[1] <= 3: print(f'FAIL {name} {args} o={ax:04x} c={r} {T.fmt_diff(d, ds)}')
def scatter(m, n_act, n_shot):
    """Pull actors and shots close to the player / each other so collisions happen."""
    px, py = struct.unpack_from('<hh', m, D + 0x734f)
    for i in rnd.sample(range(1, 0x6f), n_act):
        a = D + 0x3bce + i*128
        if m[a] == 0: m[a] = rnd.choice([3, 5, 0x31, 0x24]); struct.pack_into('<H', m, a + 0xb, rnd.randrange(1, 300))
        struct.pack_into('<hh', m, a + 1, px + rnd.randrange(-40, 40), py + rnd.randrange(-40, 40))
        m[a + 0x12] = rnd.choice([0, 1, 5, 0x80]); m[a + 0x2e] = rnd.choice([0, 0, 2])
        struct.pack_into('<HH', m, a + 0x1f, rnd.randrange(60), rnd.randrange(60))
    for i in rnd.sample(range(1, 26), n_shot):
        s = D + 0x734e + i*128
        m[s] = rnd.choice([0, 0x25, 8]); struct.pack_into('<H', m, s + 0xb, rnd.randrange(1, 300))
        struct.pack_into('<hh', m, s + 1, px + rnd.randrange(-40, 40), py + rnd.randrange(-40, 40))
        m[s + 0x2e] = rnd.choice([0, 1, 3])
for k in range(300):
    m = bytearray(snap.mem); scatter(m, 30, 12); i = rnd.randrange(1, 0x6f)
    struct.pack_into('<H', m, D + 0x8156, i)
    struct.pack_into('<H', m, D + 0x9898, rnd.choice([0, 0, 5])); struct.pack_into('<h', m, D + 0x989c, rnd.choice([100, 0, -1]))
    m[D + 0x3bce + i*128] = rnd.choice([3, 0x31, 5])
    run('face', 0x463, 0x073f, [], port.fn('e_face_player', None), [], bytes(m))
    run('hit_by_shot', 0x463, 0x0a80, [], port.fn('e_actor_hit_by_shot', u16), [], bytes(m), 0xFFFF)
    run('touch_player', 0x463, 0x0c1d, [], port.fn('e_actor_touches_player', u8), [], bytes(m), 0xFF)
    struct.pack_into('<H', m, D + 0x8156, rnd.randrange(1, 26))
    run('shot_hits', 0x463, 0x091e, [], port.fn('e_shot_hits_actor', u8), [], bytes(m), 0xFF)
for k in range(100):
    m = bytearray(snap.mem)
    m[D + 0x5ba] = rnd.choice([0, 0, 1]); struct.pack_into('<h', m, D + 0x5b8, rnd.choice([0, 0, 3, -2]))
    m[D + 0x5b6] = rnd.randrange(5); m[D + 0x5b7] = rnd.randrange(5); m[D + 0xf718] = rnd.choice([0, 4])
    for j in range(40): m[D + 0xaaf4 + j] = rnd.randrange(16)
    run('msg_tick', 0x463, 0x041b, [], port.fn('e_msg_tick', None), [], bytes(m))
    m[D + 0xaaf2] = rnd.choice([0, 0, 4])
    run('msg_line_tick', 0x463, 0x0146, [], port.fn('e_msg_line_tick', None), [], bytes(m))
    s = bytes(rnd.randrange(0x20, 0x7f) for _ in range(rnd.randrange(1, 40))); m[D + 0x9000] = len(s); m[D + 0x9001:D + 0x9001 + len(s)] = s
    run('show_msg', 0x463, 0x00ff, [ds, 0x9000, 0], port.fn('e_show_msg', None, u32), [(ds << 16) | 0x9000], bytes(m))
for n, (p, f, vals) in stats.items(): print(f'{n}: {p} passed, {f} failed' + (f' (distinct results {len(vals)})' if vals else ''))
