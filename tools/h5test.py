"""Differential test harness for the HARRY5 port.

- make_snapshot(): run the original HARRY5 under pcemu to gameplay and save the whole machine at a
  frame head (entry of s0000_230d).
- Orig: call any original far routine from a snapshot (args pushed TP-style, returns at a HLT stub).
- Port: the C port as a shared library, with MEM/DSEG shared via ctypes.
- compare(): byte diff of DS (and optional extra linear ranges).
"""
import os, sys, struct, ctypes, random, subprocess, pickle
sys.path.insert(0, os.path.dirname(__file__))
from pcemu import PC, STUB_SEG, HLT_OFF, press, release
from unicorn import *
from unicorn.x86_const import *

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
RUN = os.path.join(ROOT, 'work', 'run')
H5_DGROUP = 0x1835

class Snapshot:
    def __init__(self, mem, regs, base, extra):
        self.mem, self.regs, self.base, self.extra = mem, regs, base, extra
    @property
    def ds(self): return self.base + H5_DGROUP
    def save(self, path): pickle.dump(self, open(path, 'wb'))
    @staticmethod
    def load(path): return pickle.load(open(path, 'rb'))

def break_at(pc, lin):
    """Stop emulation when execution reaches linear address lin (sets pc.hit)."""
    pc.hit = False
    def cb(uc, addr, size, ud):
        pc.hit = True; uc.emu_stop()
    h = pc.uc.hook_add(UC_HOOK_CODE, cb, None, lin, lin)
    pc.uc.ctl_flush_tb()
    return h

def make_snapshot(path, frame=200, keys=''):
    """Run HARRY5 to gameplay; snapshot at the entry of the frame routine, `frame` frames after
    gameplay starts. keys: 'frame:p|r:scan,...' relative to gameplay frames."""
    pc = PC(RUN, mips=10)
    pc.load('HARRY5.-0', ' -RUN')
    base = pc.base
    sched = {}
    for tok in [k for k in keys.split(',') if k]:
        f, kind, sc = tok.split(':'); sched.setdefault(int(f), []).append((kind, int(sc, 16)))
    # get past the mission screen: press Enter once the frame routine is not yet reached
    frame_lin = base * 16 + 0x230d
    h = break_at(pc, frame_lin)
    n = 0; steps = 0
    while True:
        pc.step(1); steps += 1
        if pc.hit:
            pc.hit = False
            for kind, sc in sched.get(n, []):
                (press if kind == 'p' else release)(pc, sc)
            if n == frame: break
            n += 1
            # step over the breakpoint instruction
            pc.uc.hook_del(h); pc.uc.ctl_flush_tb()
            pc.step(1)
            h = break_at(pc, frame_lin)
        elif steps % 400 == 0 and n == 0:
            pc.key(0x1c, 13)            # dismiss the mission start screen
    pc.uc.hook_del(h)
    snap = Snapshot(bytes(pc.uc.mem_read(0, 0x110000)), pc.save_ctx(), base,
                    {'dac': bytes(pc.dac), 'pit_div': pc.pit_div})
    snap.save(path)
    return snap

class Orig:
    """Calls original routines from a snapshot."""
    def __init__(self, snap):
        self.snap = snap
        self.pc = PC(RUN, mips=10)
        self.pc.base = snap.base; self.pc.prog = 'harry5.-0'; self.pc.psp = snap.base - 0x10
        self.pc.fast_retrace = True
        self.calls = []
    def reset(self, mem=None):
        self.pc.uc.mem_write(0, mem if mem is not None else self.snap.mem)
        self.pc.uc.ctl_flush_tb()
        self.pc.load_ctx(self.snap.regs)
    def call(self, seg, off, args=(), max_insns=50_000_000, regs=None):
        """Call far routine at unrelocated seg:off with word args pushed in order. Returns (ax, dx)."""
        pc = self.pc; uc = pc.uc
        ss = self.snap.regs[11]; sp = (self.snap.regs[7] - 0x400) & 0xFFFF
        uc.reg_write(UC_X86_REG_SS, ss)
        for a in list(args) + [STUB_SEG, HLT_OFF]:
            sp = (sp - 2) & 0xFFFF; pc.w16(ss * 16 + sp, a & 0xFFFF)
        uc.reg_write(UC_X86_REG_SP, sp)
        uc.reg_write(UC_X86_REG_DS, self.snap.ds)
        uc.reg_write(UC_X86_REG_FLAGS, 0x7002)       # IF=0: no timer IRQs during the call
        for r, v in (regs or {}).items(): uc.reg_write(r, v)
        cs = self.snap.base + seg
        uc.reg_write(UC_X86_REG_CS, cs); uc.reg_write(UC_X86_REG_IP, off)
        pc.running = True
        uc.emu_start(cs * 16 + off, STUB_SEG * 16 + HLT_OFF + 1, 0, max_insns)
        if not (pc.r(UC_X86_REG_CS) == STUB_SEG and pc.r(UC_X86_REG_IP) in (HLT_OFF, HLT_OFF + 1)):
            raise RuntimeError(f'routine {seg:04x}:{off:04x} did not return (at {pc.r(UC_X86_REG_CS):04x}:{pc.r(UC_X86_REG_IP):04x})')
        return pc.r(UC_X86_REG_AX), pc.r(UC_X86_REG_DX)
    def mem(self): return bytes(self.pc.uc.mem_read(0, 0x110000))

def build_port(extra_flags=()):
    src = os.path.join(ROOT, 'port', 'src')
    out = os.path.join(ROOT, 'work', 'libh5.so')
    files = [os.path.join(src, f) for f in sorted(os.listdir(src))
             if f.endswith('.c') and not f.startswith('sdl_') and f != 'main.c']
    cmd = ["gcc", "-O1", "-g", "-w", '-shared', '-fPIC', '-fno-strict-aliasing', '-fwrapv', '-Wall',
           '-Wno-unused-function', '-o', out] + list(extra_flags) + files
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode: raise RuntimeError(r.stderr)
    if r.stderr.strip(): print(r.stderr)
    return out

class Port:
    def __init__(self, path=None):
        self.lib = ctypes.CDLL(path or build_port())
        self.MEM = (ctypes.c_uint8 * 0x110000).in_dll(self.lib, 'MEM')
        self.DSEG = ctypes.c_uint16.in_dll(self.lib, 'DSEG')
    def load(self, mem, ds):
        ctypes.memmove(self.MEM, mem, 0x110000); self.DSEG.value = ds
    def mem(self): return bytes(self.MEM)
    def fn(self, name, restype=None, *argtypes):
        f = getattr(self.lib, name); f.restype = restype
        if argtypes: f.argtypes = argtypes
        return f

def conv_ranges(snap):
    """All conventional memory except the program stack (SS:0000-4000)."""
    ss = snap.regs[11]
    lo, hi = ss * 16, ss * 16 + 0x4000
    return [(0, lo), (hi, 0xA0000 - hi)]

def diff(a, b, ranges, names=None, limit=12):
    """Return list of (lin, a, b) differences within linear ranges [(start, len), ...]."""
    out = []
    for start, n in ranges:
        if a[start:start+n] == b[start:start+n]: continue
        for i in range(start, start + n):
            if a[i] != b[i]:
                out.append((i, a[i], b[i]))
                if len(out) >= limit: return out
    return out

def fmt_diff(d, ds):
    return ' '.join(f'DS:{i - ds*16:04x} o={x:02x} c={y:02x}' if 0 <= i - ds*16 < 0x10000 else f'{i:05x} o={x:02x} c={y:02x}' for i, x, y in d)
