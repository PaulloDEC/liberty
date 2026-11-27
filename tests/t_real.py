"""TP 6-byte Real RTL (mul 130c, div 1312, IntToReal 1320, Round 132c) vs tpreal.c."""
import sys, os, struct, ctypes, random
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner
from unicorn.x86_const import *
R = Runner(11); o = R.orig; rnd = R.rnd
f = R.port.fn('tpr_test', None, ctypes.c_int, ctypes.POINTER(ctypes.c_uint16), ctypes.POINTER(ctypes.c_uint16))
def port(op, ins):
    a = (ctypes.c_uint16 * 6)(*ins); out = (ctypes.c_uint16 * 3)(); f(op, a, out); return tuple(out)
def orig(off, ins):
    o.reset(bytes(R.snap.mem))
    regs = dict(zip((UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_DX, UC_X86_REG_CX, UC_X86_REG_SI, UC_X86_REG_DI), ins))
    o.call(0x16d2, off, [], regs=regs)
    return tuple(o.pc.r(r) for r in (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_DX))
def realof(v):  # via the original's IntToReal so inputs are valid reals
    return orig(0x1320, (v & 0xffff, 0, (v >> 16) & 0xffff, 0, 0, 0))
consts = [(0x87, 0, 0x4800), (0x86, 0, 0x400), (0x86, 0, 0x2000)]
stats = [0, 0]
def chk(name, a, b):
    stats[a == b] += 1
    if a != b and stats[0] < 6: print('FAIL', name, [hex(x) for x in a], [hex(x) for x in b])
vals = list(range(-300, 301)) + [rnd.randrange(-2**31, 2**31) for _ in range(200)]
for v in vals:
    chk(('i2r', v), orig(0x1320, (v & 0xffff, 0, (v >> 16) & 0xffff, 0, 0, 0)), port(2, (v & 0xffff, (v >> 16) & 0xffff, 0, 0, 0, 0)))
for k in range(1500):
    if k < 600:
        x = realof(rnd.randrange(-300, 300)); y = rnd.choice(consts)
    else:
        x = tuple(rnd.randrange(65536) for _ in range(3)); y = tuple(rnd.randrange(65536) for _ in range(3))
        x = ((x[0] & 0xff00) | rnd.randrange(0x60, 0xa0), x[1], x[2]); y = ((y[0] & 0xff00) | rnd.randrange(0x60, 0xa0), y[1], y[2])
    chk('mul', orig(0x130c, x + y), port(0, x + y))
    chk('div', orig(0x1312, x + y), port(1, x + y))
    q = port(1, x + y)
    if (q[0] & 0xff) and (q[0] & 0xff) < 0xa0:
        chk('round', orig(0x132c, q + (0, 0, 0))[0::2], port(3, q + (0, 0, 0))[0::2])
print(f'real: {stats[1]} passed, {stats[0]} failed')
