"""Minimal DOS PC emulator on Unicorn, enough to run the Turbo Pascal modules of
Halloween Harry / Alien Carnage unmodified (including the CARNAGE.EXE launcher's EXEC chain).

Provides: real-mode memory, MZ loading with PSP/environment, DOS INT 21h subset (files mapped to a
sandbox directory, memory blocks, EXEC/exit codes), BIOS INT 10h/16h/1Ah/33h subset, PIT-driven
IRQ0, keyboard IRQ1 with port 60h, VGA mode 13h memory + DAC + 3DAh retrace, virtual time.

Virtual time is driven by instruction slices: every `slice` instructions = slice/MIPS microseconds.
"""
import os, struct, sys, collections
from unicorn import *
from unicorn.x86_const import *

sys.path.insert(0, os.path.dirname(__file__))
from mz import MZ

STUB_SEG = 0xF000          # default interrupt handlers (one IRET per vector at F000:1000+n)
INT8_OFF = 0x2000          # BIOS timer handler
HLT_OFF = 0x3000           # far return target used by call_far()
INT9_OFF = 0x2100          # BIOS keyboard handler (EOI only)

class ExitProgram(Exception):
    pass

class PC:
    def __init__(self, gamedir, mips=20.0, slice_insns=4000, log=None):
        self.dir = gamedir
        self.log = log or (lambda *a: None)
        self.uc = uc = Uc(UC_ARCH_X86, UC_MODE_16)
        uc.mem_map(0, 0x110000)
        self.mips = mips; self.slice = slice_insns
        self.time_us = 0.0
        # IVT + stubs
        stub = bytearray(0x4000)
        for n in range(256): stub[0x1000 + n] = 0xCF
        int8 = bytes.fromhex('1e50b840008ed8ff066c007504ff066e00b020e62058' '1fcf')
        stub[INT8_OFF:INT8_OFF+len(int8)] = int8
        stub[HLT_OFF] = 0xF4
        int9 = bytes.fromhex('50e460b020e62058cf')
        stub[INT9_OFF:INT9_OFF+len(int9)] = int9
        uc.mem_write(STUB_SEG * 16, bytes(stub))
        ivt = bytearray(1024)
        for n in range(256): struct.pack_into('<HH', ivt, n*4, 0x1000 + n, STUB_SEG)
        struct.pack_into('<HH', ivt, 8*4, INT8_OFF, STUB_SEG)
        struct.pack_into('<HH', ivt, 9*4, INT9_OFF, STUB_SEG)
        uc.mem_write(0, bytes(ivt))
        # BIOS data area
        bda = bytearray(256)
        struct.pack_into('<H', bda, 0x13, 640)         # memory size KB
        bda[0x49] = 3; struct.pack_into('<H', bda, 0x4A, 80); struct.pack_into('<H', bda, 0x63, 0x3D4)
        bda[0x84] = 24; struct.pack_into('<H', bda, 0x1A, 0x1E); struct.pack_into('<H', bda, 0x1C, 0x1E)
        uc.mem_write(0x400, bytes(bda))
        # DOS memory: free list of paragraphs [0x0100, 0xA000)
        self.blocks = {}                                 # seg -> paras (allocated)
        self.mem_lo, self.mem_hi = 0x0100, 0xA000
        # files
        self.handles = {}; self.next_handle = 5
        self.dta = 0
        self.findstate = None
        self.stdout = bytearray()
        # hardware
        self.dac = bytearray(768); self.dac_w = 0; self.dac_r = 0; self.dac_sub = 0
        self.seq_idx = 0; self.seq = bytearray(8); self.gc_idx = 0; self.gc = bytearray(16)
        self.crtc_idx = 0; self.crtc = bytearray(32)
        self.video_mode = 3
        self.pit_div = 0x10000; self.pit_latch_lo = None; self.pit_mode = 0
        self.pic_imr = 0xB8; self.pic_isr = 0
        self.irq_acc = 0.0
        self.port60 = 0; self.kbd_queue = collections.deque()   # scancodes for IRQ1
        self.bios_keys = collections.deque()                     # (ascii, scan) for INT 16h
        self.port61 = 0
        self.joy = 0xFF
        self.frames = []                                         # captured frames (by hooks)
        self.exit_code = 0; self.last_child_exit = 0
        self.ctx_stack = []                                      # EXEC parent contexts
        self.running = True
        self.insn_count = 0
        self.int_hooks = {}                                      # optional overrides: n -> fn(pc)->bool
        self.on_slice = None
        self.budget = 0
        uc.hook_add(UC_HOOK_INTR, self._intr)
        uc.hook_add(UC_HOOK_INSN, self._in, None, 1, 0, UC_X86_INS_IN)
        uc.hook_add(UC_HOOK_INSN, self._out, None, 1, 0, UC_X86_INS_OUT)

    def _block(self, uc, addr, size, ud):
        # approximate instruction count by block size; stop precisely at a block boundary
        self.budget -= (size + 2) // 3
        if self.budget <= 0: uc.emu_stop()

    # ---------------------------------------------------------------- helpers
    def r(self, reg): return self.uc.reg_read(reg)
    def w(self, reg, v): self.uc.reg_write(reg, v & 0xFFFF)
    def rb(self, a, n): return bytes(self.uc.mem_read(a, n))
    def wb(self, a, d): self.uc.mem_write(a, bytes(d))
    def r16(self, a): return struct.unpack('<H', self.rb(a, 2))[0]
    def w16(self, a, v): self.wb(a, struct.pack('<H', v & 0xFFFF))
    def asciiz(self, a):
        s = bytearray()
        while True:
            c = self.rb(a + len(s), 1)[0]
            if c == 0 or len(s) > 255: return s.decode('latin-1')
            s.append(c)
    def set_cf(self, on):
        f = self.r(UC_X86_REG_FLAGS)
        self.uc.reg_write(UC_X86_REG_FLAGS, (f | 1) if on else (f & ~1))
    def ds_dx(self): return self.r(UC_X86_REG_DS) * 16 + self.r(UC_X86_REG_DX)
    def ax(self): return self.r(UC_X86_REG_AX)

    # ---------------------------------------------------------------- memory blocks
    def free_ranges(self):
        used = sorted(self.blocks.items()); out = []; p = self.mem_lo
        for s, n in used:
            if s > p: out.append((p, s - p))
            p = max(p, s + n)
        if p < self.mem_hi: out.append((p, self.mem_hi - p))
        return out
    def alloc(self, paras):
        for s, n in self.free_ranges():
            if n >= paras: self.blocks[s] = paras; return s, None
        return None, max([n for s, n in self.free_ranges()] or [0])
    def resize(self, seg, paras):
        if seg not in self.blocks: return False, 0
        nxt = min([s for s in self.blocks if s > seg] + [self.mem_hi])
        if seg + paras <= nxt: self.blocks[seg] = paras; return True, paras
        return False, nxt - seg

    # ---------------------------------------------------------------- program loading
    def path(self, name):
        name = name.replace('\\', '/').split('/')[-1].split(':')[-1]
        for f in os.listdir(self.dir):
            if f.lower() == name.lower(): return os.path.join(self.dir, f)
        return os.path.join(self.dir, name.upper())
    def load(self, progname, tail, env_seg=None):
        m = MZ(self.path(progname))
        img_paras = (len(m.image) + 15) // 16
        need = 0x10 + img_paras + m.minalloc
        want = 0x10 + img_paras + m.maxalloc
        if env_seg is None:
            env = b'PATH=C:\\\x00COMSPEC=C:\\COMMAND.COM\x00\x00\x01\x00C:\\GAME\\' + progname.upper().encode() + b'\x00'
            env_seg, _ = self.alloc((len(env) + 15) // 16); self.wb(env_seg * 16, env)
        frees = self.free_ranges(); big = max(frees, key=lambda x: x[1])
        if big[1] < need: raise RuntimeError('not enough memory to load ' + progname)
        psp = big[0]; size = min(big[1], want); self.blocks[psp] = size
        base = psp + 0x10
        self.wb(base * 16, m.loaded(base))
        self.uc.ctl_flush_tb()      # stale translations of the previous program's code must go
        p = bytearray(256); p[0:2] = b'\xcd\x20'; struct.pack_into('<H', p, 2, psp + size)
        struct.pack_into('<H', p, 0x2C, env_seg)
        t = tail.encode('latin-1')[:126]; p[0x80] = len(t); p[0x81:0x81+len(t)] = t; p[0x81+len(t)] = 13
        self.wb(psp * 16, p)
        uc = self.uc
        for reg, v in ((UC_X86_REG_CS, base + m.cs), (UC_X86_REG_IP, m.ip), (UC_X86_REG_SS, base + m.ss),
                       (UC_X86_REG_SP, m.sp), (UC_X86_REG_DS, psp), (UC_X86_REG_ES, psp), (UC_X86_REG_AX, 0)):
            uc.reg_write(reg, v)
        uc.reg_write(UC_X86_REG_FLAGS, 0x7202)
        self.psp = psp; self.prog = progname.lower(); self.base = base; self.mz = m
        self.log(f'load {progname} "{tail}" psp={psp:04x} base={base:04x} size={size:x}')
        return base

    REGS = [UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX, UC_X86_REG_SI, UC_X86_REG_DI,
            UC_X86_REG_BP, UC_X86_REG_SP, UC_X86_REG_CS, UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_SS,
            UC_X86_REG_IP, UC_X86_REG_FLAGS]
    def save_ctx(self): return [self.uc.reg_read(r) for r in self.REGS]
    def load_ctx(self, c):
        for r, v in zip(self.REGS, c): self.uc.reg_write(r, v)

    # ---------------------------------------------------------------- interrupts
    def raise_int(self, n):
        """Deliver interrupt n through the IVT (push flags/cs/ip)."""
        uc = self.uc
        if not hasattr(self, 'injlog'): self.injlog = collections.deque(maxlen=10)
        self.injlog.append((n, self.r(UC_X86_REG_CS), self.r(UC_X86_REG_IP)))
        sp = self.r(UC_X86_REG_SP); ss = self.r(UC_X86_REG_SS)
        for v in (self.r(UC_X86_REG_FLAGS), self.r(UC_X86_REG_CS), self.r(UC_X86_REG_IP)):
            sp = (sp - 2) & 0xFFFF; self.w16(ss * 16 + sp, v)
        self.w(UC_X86_REG_SP, sp)
        uc.reg_write(UC_X86_REG_FLAGS, self.r(UC_X86_REG_FLAGS) & ~0x300)
        off, seg = struct.unpack('<HH', self.rb(n * 4, 4))
        uc.reg_write(UC_X86_REG_CS, seg); uc.reg_write(UC_X86_REG_IP, off)

    def _intr(self, uc, intno, ud):
        n = intno
        if n == 0x0D or n == 6:
            raise RuntimeError(f'CPU exception {n} at {self.r(UC_X86_REG_CS):04x}:{self.r(UC_X86_REG_IP):04x}')
        # unicorn delivers INT n with IP after the instruction; real dispatch if vector was hooked
        off, seg = struct.unpack('<HH', self.rb(n * 4, 4))
        if n in self.int_hooks and self.int_hooks[n](self): return
        if not (seg == STUB_SEG and off == 0x1000 + n) and not (n == 8 and off == INT8_OFF) and not (n == 9 and off == INT9_OFF):
            self.raise_int(n); return
        try:
            {0x21: self.int21, 0x10: self.int10, 0x16: self.int16, 0x1A: self.int1a,
             0x33: self.int33, 0x11: self.int11, 0x12: self.int12, 0x15: self.int15,
             0x2F: lambda: None, 0x08: lambda: None, 0x1C: lambda: None, 0x09: lambda: None,
             0x67: lambda: None, 0x20: lambda: self.dos_exit(0)}.get(n, lambda: self.unhandled(n))()
        except ExitProgram:
            uc.emu_stop()

    def unhandled(self, n):
        self.log(f'unhandled int {n:02x} ax={self.ax():04x} at {self.r(UC_X86_REG_CS):04x}:{self.r(UC_X86_REG_IP):04x}')

    def int11(self): self.w(UC_X86_REG_AX, 0x0026)
    def int12(self): self.w(UC_X86_REG_AX, 640)
    def int15(self): self.set_cf(True); self.w(UC_X86_REG_AX, 0x8600)
    def int33(self):
        if self.ax() == 0: self.w(UC_X86_REG_AX, 0); self.w(UC_X86_REG_BX, 0)
    def int1a(self):
        if self.r(UC_X86_REG_AX) >> 8 == 0:
            t = struct.unpack('<I', self.rb(0x46C, 4))[0]
            self.w(UC_X86_REG_CX, t >> 16); self.w(UC_X86_REG_DX, t); self.w(UC_X86_REG_AX, 0)
    def int16(self):
        ah = self.ax() >> 8
        if ah in (0, 0x10):
            if not self.bios_keys:
                # block: let caller spin by rewinding IP to the INT instruction
                self.w(UC_X86_REG_IP, self.r(UC_X86_REG_IP) - 2); self.idle_hint = True
                if getattr(self, 'idle_stop', False): self.uc.emu_stop()     # (the rest of the slice idles)
                return
            a, s = self.bios_keys.popleft(); self.w(UC_X86_REG_AX, (s << 8) | a)
        elif ah in (1, 0x11):
            f = self.r(UC_X86_REG_FLAGS)
            if self.bios_keys:
                a, s = self.bios_keys[0]; self.w(UC_X86_REG_AX, (s << 8) | a)
                self.uc.reg_write(UC_X86_REG_FLAGS, f & ~0x40)
            else:
                self.uc.reg_write(UC_X86_REG_FLAGS, f | 0x40); self.idle_hint = True
                if getattr(self, 'idle_stop', False): self.uc.emu_stop()
        elif ah in (2, 0x12): self.w(UC_X86_REG_AX, self.rb(0x417, 1)[0])
    def int10(self):
        ax = self.ax(); ah = ax >> 8; al = ax & 0xFF
        if ah == 0:
            self.video_mode = al & 0x7F; self.wb(0x449, bytes([self.video_mode]))
            if not (al & 0x80) and self.video_mode == 0x13: self.wb(0xA0000, bytes(65536))
            if not (al & 0x80) and self.video_mode == 3: self.wb(0xB8000, b'\x20\x07' * 0x2000)
            self.log(f'set video mode {al:02x}')
        elif ah == 0x0F: self.w(UC_X86_REG_AX, (80 << 8) | self.video_mode); self.w(UC_X86_REG_BX, 0)
        elif ax == 0x1010:
            i = self.r(UC_X86_REG_BX) & 0xFF
            self.dac[i*3:i*3+3] = bytes([self.r(UC_X86_REG_DX) >> 8 & 63, self.r(UC_X86_REG_CX) >> 8 & 63, self.r(UC_X86_REG_CX) & 63])
        elif ax == 0x1012:
            i, n = self.r(UC_X86_REG_BX), self.r(UC_X86_REG_CX)
            d = self.rb(self.r(UC_X86_REG_ES) * 16 + self.r(UC_X86_REG_DX), n * 3)
            self.dac[i*3:i*3+n*3] = bytes(c & 63 for c in d)
        elif ax == 0x1017:
            i, n = self.r(UC_X86_REG_BX), self.r(UC_X86_REG_CX)
            self.wb(self.r(UC_X86_REG_ES) * 16 + self.r(UC_X86_REG_DX), self.dac[i*3:i*3+n*3])
        elif ax == 0x1A00: self.w(UC_X86_REG_AX, 0x1A); self.w(UC_X86_REG_BX, 0x0008)
        elif ah == 0x12 and (self.r(UC_X86_REG_BX) & 0xFF) == 0x10: self.w(UC_X86_REG_BX, 0x0003)
        elif ah in (0x0E, 0x09, 0x0A):
            self.stdout.append(al)
        # others ignored (cursor etc.)

    # ---------------------------------------------------------------- DOS
    def dos_exit(self, code):
        self.log(f'exit {self.prog} code={code}')
        # free program blocks
        for s in [s for s in self.blocks if s >= self.psp]:
            pass
        self.blocks.pop(self.psp, None)
        env = self.r16(self.psp * 16 + 0x2C)
        self.blocks.pop(env, None)
        if self.ctx_stack:
            ctx, psp, prog, base, mz = self.ctx_stack.pop()
            self.load_ctx(ctx); self.psp, self.prog, self.base, self.mz = psp, prog, base, mz
            self.last_child_exit = code; self.set_cf(False)
            # restore parent's int 22h/23h/24h not modelled
            return
        self.exit_code = code; self.running = False
        raise ExitProgram()

    def int21(self):
        ax = self.ax(); ah = ax >> 8; al = ax & 0xFF
        cf = False
        if ah == 0x30: self.w(UC_X86_REG_AX, 0x0005); self.w(UC_X86_REG_BX, 0); self.w(UC_X86_REG_CX, 0)
        elif ah == 0x25:
            self.wb(al * 4, struct.pack('<HH', self.r(UC_X86_REG_DX), self.r(UC_X86_REG_DS)))
        elif ah == 0x35:
            off, seg = struct.unpack('<HH', self.rb(al * 4, 4)); self.w(UC_X86_REG_BX, off); self.w(UC_X86_REG_ES, seg)
        elif ah == 0x4A:
            ok, mx = self.resize(self.r(UC_X86_REG_ES), self.r(UC_X86_REG_BX))
            if not ok: cf = True; self.w(UC_X86_REG_AX, 8); self.w(UC_X86_REG_BX, mx)
        elif ah == 0x48:
            s, mx = self.alloc(self.r(UC_X86_REG_BX))
            if s is None: cf = True; self.w(UC_X86_REG_AX, 8); self.w(UC_X86_REG_BX, mx)
            else: self.w(UC_X86_REG_AX, s)
        elif ah == 0x49: self.blocks.pop(self.r(UC_X86_REG_ES), None)
        elif ah in (0x3C, 0x3D):
            name = self.asciiz(self.ds_dx()); p = self.path(name)
            try:
                if ah == 0x3C: f = open(p, 'w+b')
                else:
                    mode = al & 3
                    f = open(p, 'rb' if mode == 0 else 'r+b')
                h = self.next_handle; self.next_handle += 1; self.handles[h] = f
                self.w(UC_X86_REG_AX, h); self.log(f'open {name} -> {h}')
            except OSError:
                cf = True; self.w(UC_X86_REG_AX, 2); self.log(f'open {name} FAILED')
        elif ah == 0x3E:
            f = self.handles.pop(self.r(UC_X86_REG_BX), None)
            if f: f.close()
        elif ah == 0x3F:
            h = self.r(UC_X86_REG_BX); n = self.r(UC_X86_REG_CX)
            if h in self.handles:
                d = self.handles[h].read(n); self.wb(self.ds_dx(), d); self.w(UC_X86_REG_AX, len(d))
            elif h == 0: self.w(UC_X86_REG_AX, 0)
            else: cf = True; self.w(UC_X86_REG_AX, 6)
        elif ah == 0x40:
            h = self.r(UC_X86_REG_BX); n = self.r(UC_X86_REG_CX); d = self.rb(self.ds_dx(), n)
            if h in self.handles:
                if n == 0: self.handles[h].truncate()
                else: self.handles[h].write(d)
            else: self.stdout += d
            self.w(UC_X86_REG_AX, n)
        elif ah == 0x42:
            h = self.r(UC_X86_REG_BX); off = (self.r(UC_X86_REG_CX) << 16) | self.r(UC_X86_REG_DX)
            if off & 0x80000000: off -= 1 << 32
            if h in self.handles:
                p = self.handles[h].seek(off, al); self.w(UC_X86_REG_AX, p); self.w(UC_X86_REG_DX, p >> 16)
            else: cf = True; self.w(UC_X86_REG_AX, 6)
        elif ah == 0x41:
            try: os.remove(self.path(self.asciiz(self.ds_dx())))
            except OSError: cf = True; self.w(UC_X86_REG_AX, 2)
        elif ah == 0x43:
            if os.path.exists(self.path(self.asciiz(self.ds_dx()))): self.w(UC_X86_REG_CX, 0x20)
            else: cf = True; self.w(UC_X86_REG_AX, 2)
        elif ah == 0x44:
            h = self.r(UC_X86_REG_BX)
            if al == 0: self.w(UC_X86_REG_DX, 0x80D3 if h < 5 else 0x0002)
            elif al == 8: self.w(UC_X86_REG_AX, 1)
            else: self.w(UC_X86_REG_AX, 0)
        elif ah == 0x4B:
            name = self.asciiz(self.ds_dx()); pb = self.r(UC_X86_REG_ES) * 16 + self.r(UC_X86_REG_BX)
            envs, toff, tseg = struct.unpack('<HHH', self.rb(pb, 6))
            n = self.rb(tseg * 16 + toff, 1)[0]; tail = self.rb(tseg * 16 + toff + 1, n).decode('latin-1')
            self.ctx_stack.append((self.save_ctx(), self.psp, self.prog, self.base, self.mz))
            try:
                self.load(name, tail, envs if envs else None)
            except Exception as e:
                ctx = self.ctx_stack.pop(); self.load_ctx(ctx[0]); cf = True; self.w(UC_X86_REG_AX, 2)
                self.log(f'exec {name} failed: {e}')
            return
        elif ah == 0x57 and al == 0:
            h = self.r(UC_X86_REG_BX)
            if h in self.handles:
                import time as _t
                t = _t.localtime(os.stat(self.handles[h].name).st_mtime)
                self.w(UC_X86_REG_CX, (t.tm_hour << 11) | (t.tm_min << 5) | (t.tm_sec // 2))
                self.w(UC_X86_REG_DX, ((t.tm_year - 1980) << 9) | (t.tm_mon << 5) | t.tm_mday)
            else: cf = True; self.w(UC_X86_REG_AX, 6)
        elif ah == 0x4C: self.dos_exit(al); return
        elif ah == 0x4D: self.w(UC_X86_REG_AX, self.last_child_exit)
        elif ah == 0x2A: self.w(UC_X86_REG_CX, 1994); self.w(UC_X86_REG_DX, 0x0A1F); self.w(UC_X86_REG_AX, 1)
        elif ah == 0x2C:
            t = int(self.time_us // 10000); self.w(UC_X86_REG_CX, ((t // 360000 % 24) << 8) | (t // 6000 % 60))
            self.w(UC_X86_REG_DX, ((t // 100 % 60) << 8) | (t % 100))
        elif ah == 0x19: self.w(UC_X86_REG_AX, (ax & 0xFF00) | 2)
        elif ah == 0x0E: self.w(UC_X86_REG_AX, (ax & 0xFF00) | 5)
        elif ah == 0x47: self.wb(self.r(UC_X86_REG_DS) * 16 + self.r(UC_X86_REG_SI), b'GAME\x00')
        elif ah == 0x3B: pass
        elif ah == 0x1A: self.dta = self.ds_dx()
        elif ah == 0x2F: self.w(UC_X86_REG_ES, self.dta >> 4); self.w(UC_X86_REG_BX, self.dta & 15)
        elif ah in (0x4E, 0x4F):
            if ah == 0x4E:
                import fnmatch
                pat = self.asciiz(self.ds_dx()).replace('\\', '/').split('/')[-1].lower()
                self.findstate = sorted(f for f in os.listdir(self.dir) if fnmatch.fnmatch(f.lower(), pat.replace('*.*', '*')))
            if not self.findstate: cf = True; self.w(UC_X86_REG_AX, 18)
            else:
                f = self.findstate.pop(0); st = os.stat(os.path.join(self.dir, f))
                rec = bytearray(43); rec[21] = 0x20; struct.pack_into('<I', rec, 26, st.st_size)
                nm = f.upper().encode()[:12]; rec[30:30+len(nm)] = nm
                self.wb(self.dta, rec)
        elif ah == 0x33: self.w(UC_X86_REG_DX, 0)
        elif ah in (0x62, 0x51): self.w(UC_X86_REG_BX, self.psp)
        elif ah == 0x50: pass
        elif ah == 0x09:
            a = self.ds_dx()
            while True:
                c = self.rb(a, 1)[0]; a += 1
                if c == 0x24: break
                self.stdout.append(c)
        elif ah in (0x02, 0x06):
            self.stdout.append(self.r(UC_X86_REG_DX) & 0xFF)
        elif ah == 0x0B: self.w(UC_X86_REG_AX, ax & 0xFF00)
        elif ah == 0x36: self.w(UC_X86_REG_AX, 64); self.w(UC_X86_REG_BX, 30000); self.w(UC_X86_REG_CX, 512); self.w(UC_X86_REG_DX, 40000)
        elif ah == 0x58: self.w(UC_X86_REG_AX, 0)
        elif ah == 0x29: self.w(UC_X86_REG_AX, ax & 0xFF00)
        else:
            self.log(f'unhandled int21 ah={ah:02x} at {self.r(UC_X86_REG_CS):04x}:{self.r(UC_X86_REG_IP):04x}')
            cf = True; self.w(UC_X86_REG_AX, 1)
        self.set_cf(cf)

    # ---------------------------------------------------------------- ports
    def frame_phase(self):
        return (self.time_us % 14268.0) / 14268.0
    def _in(self, uc, port, size, ud):
        v = 0xFF
        if getattr(self, 'sb_ready', False) and 0x220 <= port <= 0x22F:   # a DSP that is always ready
            return 0xAA if port == 0x22A else 0x00
        if port == 0x3DA and getattr(self, 'fast_retrace', False):
            self.rt_toggle = not getattr(self, 'rt_toggle', False)
            v = 9 if self.rt_toggle else 0
        elif port == 0x3DA:
            ph = self.frame_phase()
            v = (8 | 1) if ph > 0.95 else (1 if (ph * 449) % 1 > 0.8 else 0)
            self.idle_hint = True
        elif port == 0x3C9:
            v = self.dac[self.dac_r * 3 + self.dac_sub]; self.dac_sub += 1
            if self.dac_sub == 3: self.dac_sub = 0; self.dac_r = (self.dac_r + 1) & 255
        elif port == 0x3C5: v = self.seq[self.seq_idx & 7]
        elif port == 0x3CF: v = self.gc[self.gc_idx & 15]
        elif port == 0x3D5: v = self.crtc[self.crtc_idx & 31]
        elif port == 0x60: v = self.port60
        elif port == 0x61: v = self.port61
        elif port == 0x21: v = self.pic_imr
        elif port == 0x20: v = 0
        elif port == 0x201: v = self.joy; self.idle_hint = True
        elif port in (0x40, 0x42):
            # counter read: derive from virtual time
            cnt = int(self.pit_div - (self.time_us * 1.193182) % self.pit_div) & 0xFFFF
            if self.pit_latch_lo is None: self.pit_latch_lo = cnt; v = cnt & 0xFF
            else: v = self.pit_latch_lo >> 8; self.pit_latch_lo = None
        elif 0x220 <= port <= 0x22F: v = 0xFF
        elif port == 0x388: v = 0xFF
        return v & (0xFF if size == 1 else 0xFFFF)
    def _out(self, uc, port, size, value, ud):
        if size == 2:
            self._out(uc, port, 1, value & 0xFF, ud); self._out(uc, port + 1, 1, value >> 8, ud); return
        v = value & 0xFF
        if port == 0x3C8: self.dac_w = v; self.dac_sub = 0
        elif port == 0x3C7: self.dac_r = v; self.dac_sub = 0
        elif port == 0x3C9:
            self.dac[self.dac_w * 3 + self.dac_sub] = v & 63; self.dac_sub += 1
            if self.dac_sub == 3: self.dac_sub = 0; self.dac_w = (self.dac_w + 1) & 255
        elif port == 0x3C4: self.seq_idx = v
        elif port == 0x3C5: self.seq[self.seq_idx & 7] = v
        elif port == 0x3CE: self.gc_idx = v
        elif port == 0x3CF: self.gc[self.gc_idx & 15] = v
        elif port == 0x3D4: self.crtc_idx = v
        elif port == 0x3D5: self.crtc[self.crtc_idx & 31] = v
        elif port == 0x43:
            self.pit_mode = v
        elif port == 0x40:
            if self.pit_latch_lo is None: self.pit_latch_lo = v
            else:
                d = self.pit_latch_lo | (v << 8); self.pit_div = d if d else 0x10000; self.pit_latch_lo = None
                self.log(f'PIT divisor {self.pit_div} ({1193182/self.pit_div:.2f} Hz)')
        elif port == 0x21: self.pic_imr = v
        elif port == 0x20:
            if v == 0x20:
                # EOI: clear highest in-service
                for b in range(8):
                    if self.pic_isr & (1 << b): self.pic_isr &= ~(1 << b); break
        elif port == 0x61: self.port61 = v

    # ---------------------------------------------------------------- running
    def pending_irq(self):
        if self.pic_isr: return None
        if self.irq_acc >= 1.0 and not (self.pic_imr & 1): return 0
        if self.kbd_queue and not (self.pic_imr & 2): return 1
        return None
    def step(self, max_slices=1):
        uc = self.uc
        for _ in range(max_slices):
            if not self.running: return
            self.idle_hint = False
            pc = self.r(UC_X86_REG_CS) * 16 + self.r(UC_X86_REG_IP)
            try:
                uc.emu_start(pc, 0x110000, 0, self.slice)
            except UcError as e:
                raise RuntimeError(f'{e} at {self.r(UC_X86_REG_CS):04x}:{self.r(UC_X86_REG_IP):04x} prog={self.prog}')
            if not self.running: return
            if self.r(UC_X86_REG_CS) == STUB_SEG and self.r(UC_X86_REG_IP) == HLT_OFF + 1:
                return 'hlt'
            dt = self.slice / self.mips
            self.time_us += dt; self.insn_count += self.slice
            self.irq_acc += dt * 1.193182 / self.pit_div
            if self.on_slice: self.on_slice(self)
            if self.r(UC_X86_REG_FLAGS) & 0x200:
                irq = self.pending_irq()
                if irq == 0:
                    self.irq_acc -= 1.0; self.pic_isr |= 1; self.raise_int(8)
                elif irq == 1:
                    self.port60 = self.kbd_queue.popleft(); self.pic_isr |= 2; self.raise_int(9)
    def run(self, max_slices=10**9):
        n = 0
        while self.running and n < max_slices:
            self.step(); n += 1

    # ---------------------------------------------------------------- output
    def frame_rgb(self):
        vram = self.rb(0xA0000, 64000); pal = bytes(min(255, c * 255 // 63) for c in self.dac)
        from PIL import Image
        im = Image.frombytes('P', (320, 200), vram); im.putpalette(pal); return im.convert('RGB')
    def key(self, scan, ascii_=0, hold_slices=0):
        """Queue a key press+release on the keyboard IRQ and the BIOS buffer."""
        self.kbd_queue.append(scan); self.kbd_queue.append(scan | 0x80)
        self.bios_keys.append((ascii_, scan))

def text_screen(pc):
    d = pc.rb(0xB8000, 4000)
    return '\n'.join(bytes(d[r*160:(r+1)*160:2]).decode('cp437').rstrip() for r in range(25))

def enable_trace(pc, n=64):
    import collections
    pc.trace = collections.deque(maxlen=n)
    def hb(uc, addr, size, ud):
        pc.trace.append((addr >> 4, addr & 15, pc.prog))
    pc.uc.hook_add(UC_HOOK_BLOCK, hb)

def press(pc, scan): pc.kbd_queue.append(scan)
def release(pc, scan): pc.kbd_queue.append(scan | 0x80)
