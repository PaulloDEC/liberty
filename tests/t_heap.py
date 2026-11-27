import sys, os, random, ctypes, struct
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
snap = T.Snapshot.load(os.path.join(T.ROOT, 'work', 'snap_f60.pkl'))
orig, port = T.Orig(snap), T.Port()
ctypes.memmove(ctypes.addressof(ctypes.c_char.in_dll(port.lib, 'g_datadir')), (T.RUN + '\0').encode(), len(T.RUN) + 1)
ds = snap.ds; D = ds * 16; RANGES = T.conv_ranges(snap)
rnd = random.Random(5)
u16, u32 = ctypes.c_uint16, ctypes.c_uint32
hp = struct.unpack_from('<HH', snap.mem, D + 0x1824); he = struct.unpack_from('<HH', snap.mem, D + 0x1828)
print('HeapPtr %04x:%04x HeapEnd %04x:%04x maxavail ~%d' % (hp[1], hp[0], he[1], he[0], (he[1]-hp[1])*16))
fd = port.fn('g_frame_data', u32, u16); nfr = struct.unpack_from('<H', snap.mem, D + 0xf2ca)[0]
ok = bad = 0
for trial in range(40):
    m = bytearray(snap.mem)
    struct.pack_into('<HH', m, D + 0x1828, 0, hp[1] + rnd.randrange(40, 600))     # tight heap
    m = bytes(m)
    # run a sequence of frame loads on both sides
    orig.reset(m); port.load(m, ds)
    seq = [rnd.randrange(nfr) for _ in range(60)]
    try:
        for f in seq:
            a, d_ = orig.call(0x10f8, 0x17b3, [f]); r = fd(f)
            if ((d_ << 16) | a) != r: raise AssertionError(f'ptr mismatch frame {f}')
        d = T.diff(orig.mem(), port.mem(), RANGES)
        if d: raise AssertionError(T.fmt_diff(d, ds))
        ok += 1
    except AssertionError as e:
        bad += 1
        if bad < 4: print('FAIL', e)
print(f'heap/eviction sequences: {ok} passed, {bad} failed')
