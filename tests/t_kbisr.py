import sys, os, random, ctypes, struct
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
snap = T.Snapshot.load(os.path.join(T.ROOT, 'work', 'snap_f60.pkl'))
orig, port = T.Orig(snap), T.Port()
ds = snap.ds; D = ds * 16; RANGES = T.conv_ranges(snap)
rnd = random.Random(7); isr = port.fn('kb_isr', None, ctypes.c_uint8)
ok = bad = 0
for trial in range(60):
    m = bytearray(snap.mem)
    for i in range(0x80): m[D + 0xf832 + i] = rnd.choice([0] * 8 + [1, 0xff, 0x80])
    m[D + 0xf934] = rnd.randrange(4); m[D + 0xf86a] = 0          # keep Alt up (emergency exit)
    m = bytes(m); orig.reset(m); port.load(m, ds)
    for k in range(20):
        sc = rnd.choice([rnd.randrange(0x80) | rnd.choice([0, 0x80]), 0xe0, 0xff])
        if sc & 0x7f == 0x38: sc = 0x1c
        orig.pc.port60 = sc; orig.call(0x14b1, 0x0021, [0x7002]); isr(sc)
    d = T.diff(orig.mem(), port.mem(), RANGES)
    if d: bad += 1; print('FAIL', T.fmt_diff(d, ds))
    else: ok += 1
print(f'kb_isr sequences: {ok} passed, {bad} failed')
