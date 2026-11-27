"""Differential tests: first engine leaf routines."""
import sys, os, random, ctypes
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
snap = T.Snapshot.load(os.path.join(T.ROOT, 'work', 'snap_f60.pkl'))
orig, port = T.Orig(snap), T.Port()
ds = snap.ds; DSR = [(ds * 16, 0x10000)]
rnd = random.Random(1)
u8, u16, i16 = ctypes.c_uint8, ctypes.c_uint16, ctypes.c_int16
fails = 0
def check(name, seg, off, args, cfn, cargs, ret='ax8', mem_mut=None, n=1):
    global fails
    m = bytearray(snap.mem)
    if mem_mut: mem_mut(m)
    m = bytes(m)
    orig.reset(m); ax, dx = orig.call(seg, off, args)
    port.load(m, ds); r = cfn(*cargs)
    om, cm = orig.mem(), port.mem()
    d = T.diff(om, cm, DSR)
    rv_ok = True
    if ret == 'ax8': rv_ok = (ax & 0xFF) == (r & 0xFF)
    if d or not rv_ok:
        fails += 1
        if fails < 10: print(f'FAIL {name} args={args} ret o={ax:04x} c={r} {T.fmt_diff(d, ds)}')
    return not d and rv_ok

solid = port.fn('e_solid_at', u8, u16, u16)
tile = port.fn('e_fg_tile', u8, u16, u16)
spawn_a = port.fn('e_spawn_actor', None, u8, i16, i16, u8, u16)
spawn_s = port.fn('e_spawn_shot', None, u8, i16, i16, u8, u16, u8)
ok = 0; N = 400
for k in range(N):
    x, y = rnd.randrange(0, 60*16), rnd.randrange(0, 150*16)
    ok += check('solid_at', 0x463, 0xba10, [x, y], solid, [x, y])
    ok += check('fg_tile', 0x463, 0xbac4, [x, y], tile, [x, y])
def fill_slots(table, maxn):
    def f(m):
        for i in range(1, maxn + 1):
            m[ds*16 + table + i*128] = rnd.choice([0, 0, 1, 7, 0x24])
            for j in range(1, 128): m[ds*16 + table + i*128 + j] = rnd.randrange(256)
    return f
for k in range(150):
    a = [rnd.randrange(1, 255), rnd.randrange(-500, 3000), rnd.randrange(-500, 3000), rnd.randrange(256), rnd.choice([0, 0, 3, 50, 108, 109, 200])]
    ok += check('spawn_actor', 0x463, 0xb915, a, spawn_a, a, ret=None, mem_mut=fill_slots(0x3bce, 0x6e))
    b = a[:4] + [rnd.choice([0, 1, 5, 24, 25]), rnd.randrange(256)]
    ok += check('spawn_shot', 0x463, 0xb98f, b, spawn_s, b, ret=None, mem_mut=fill_slots(0x734e, 0x19))
print(f'engine1: {ok} passed, {fails} failed')
