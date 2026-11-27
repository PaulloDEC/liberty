"""Front-end programs, observational test.

The original runs in the emulator; the port runs through mod_exec.  Both sides record the sequence
of distinct visible states (hash of VRAM page 0 + DAC + the text buffer).  The original is sampled
at its CRT Delay calls, at the heads of its key-polling busy loops, at every vertical-retrace
start it sees and after every full-palette upload; the port at the corresponding hooks (Delay,
idle, vsync, DAC upload).  The emulator gives one retrace per frame (as a CPU too slow to see the
same retrace twice), which is what the port's vsync does.  Keys are put straight into the key
table and its snapshot when a given number of distinct states has been seen (scan | 80h releases).
The state sequences, the exit codes and the HARRY.CFG / HARRY.TOP left behind must match.
Usage: t_fe.py [program-prefix]"""
import sys, os, ctypes, shutil, tempfile, hashlib
sys.path.insert(0, os.path.dirname(__file__)); sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
from pcemu import PC
from unicorn import UC_HOOK_CODE

# per program: DGROUP, key table, key snapshot, observation points (segment, offset) of the
# unrelocated image (CRT Delay first, then busy-loop heads in segment 0)
PROGS = {
    'harry0.-0': (0x50d, 0x882, 0x882 - 0x10000, 0x984, 0x983, [(0, 0x04bc), (0, 0x04c3), (0, 0x04fc), (0, 0x0503),
                                                   (0, 0x053c), (0, 0x0543), (0, 0x057c), (0, 0x0583), (0, 0x05bc),
                                                   (0, 0x05c3), (0, 0x05fb), (0, 0x0602), (0, 0x0b4a)]),
    'harry13.-0': (0x633, 0x8f0a, 0x81f6, 0x900c, 0x900b, [(0x478, 0x2a2)]),
    'harry1.-0': (0x402, 0, 0, 0, 0, [(0x2b5, 0x2a8)]),
    'harry11.-0': (0x5ad, 0x8e5c, 0x8148, 0x8f5e, 0x8f5d, [(0x413, 0x2a8), (0, 0x00dc), (0, 0x055e), (0, 0x064f), (0, 0x0656),
                                                   (0, 0x0717), (0, 0x071e), (0, 0x0802), (0, 0x0809), (0, 0x08cd),
                                                   (0, 0x08d4), (0, 0x0963)]),
    'harry10.-0': (0x6dc, 0x9178, 0x8464, 0x927a, 0x9279, [(0x521, 0x2a2)]),
    'harry8.-0': (0x77f, 0x928e, 0x857a, 0x9390, 0x938f, [(0x5c4, 0x2a2), (0, 0x0c3e)]),
    'harry15.-0': (0x6cb, 0xd23e, 0xc510, 0xd340, 0xd33f, [(0x4fb, 0x2a2)]),
    'harry14.-0': (0x7cb, 0x9da6, 0x9092, 0x9ea8, 0x9ea7, [(0x5fa, 0x2a2)]),
    'harry3.-0': (0x7c4, 0x9fac, 0x9298, 0xa0ae, 0xa0ad, [(0x5f3, 0x2a2)]),
    'harry4.-0': (0x605, 0x1ff0, 0x12c2, 0x20f2, 0x20f1, []),
    'harry2.-0': (0x6b9, 0x927c, 0x8568, 0x937e, 0x937d, [(0x4e9, 0x2a2)]),
    'harry9.-0': (0x872, 0xa698, 0x9984, 0xa79a, 0xa799, [(0x6b7, 0x2a8), (0, 0x1783), (0, 0x07ae), (0, 0x07dd), (0, 0x091b),
                                          (0, 0x094a), (0, 0x0ff5), (0, 0x1554), (0, 0x1577)]),
}


class ObsPC(PC):
    def setup(self, keys, ds, kt, ks, kh, kl):
        self.keys = keys; self.ki = 0; self.raw = []; self.last = None; self.calls = 0; self.still = 0; self.lastkey = 0; self.still_since = 0
        self.ds, self.kt, self.ks, self.kh, self.kl = ds, kt, ks, kh, kl; self.rt_frame = -1; self.idle_stop = True
    def wb(self, a, d):                   # writes from the emulator's own BIOS code (int 10h text)
        if a < 0xC0000 and a + len(d) > 0xA0000: self.dirty = True
        super().wb(a, d)
    def _vram_w(self, uc, access, addr, size, value, data):
        self.dirty = True; uc.hook_del(self.vh); self.vh = None
    def observe(self):
        self.calls += 1
        # cheap test first: no write to A000-BFFF since the last sample and the same DAC / CRTC
        dc = bytes(self.dac) + bytes([self.crtc[0xc], self.crtc[0xd]])
        if self.last is not None and not getattr(self, 'dirty', True) and dc == self.last_dc:
            self.still += 1; self._keys(); return
        self.dirty = False; self.last_dc = dc
        if getattr(self, 'vh', None) is None:
            from unicorn import UC_HOOK_MEM_WRITE
            self.vh = self.uc.hook_add(UC_HOOK_MEM_WRITE, self._vram_w, None, 0xA0000, 0xBFFFF)
        raw = self.rb(0xA0000, 64000) + bytes(self.dac) + self.rb(0xB8000, 4000) + bytes([self.crtc[0xc], self.crtc[0xd]])
        h = hashlib.sha1(raw).digest()
        self.still += 1
        if h != self.last:
            self.last = h; self.raw.append(raw); self.still = 0; self.still_since = self.time_us
            if os.environ.get('TS_DUMP'):
                from unicorn.x86_const import UC_X86_REG_CS, UC_X86_REG_IP
                self.ips = getattr(self, 'ips', []) + [(self.uc.reg_read(UC_X86_REG_CS) - self.base0, self.uc.reg_read(UC_X86_REG_IP))]
        self._keys()
    def _keys(self):
        # a key at state n, or (n < 0) once the screen has stayed the same for 200 samples
        def due(a):
            if a < 0: return self.still >= 200 and self.time_us - self.still_since >= 300000
            if a >= 100000: return a - 100000 + self.lastkey <= len(self.raw)
            return a <= len(self.raw)
        while self.ki < len(self.keys) and due(self.keys[self.ki][0]):
            if self.keys[self.ki][0] < 0: self.still = 0; self.still_since = self.time_us
            self.lastkey = len(self.raw)
            k = self.keys[self.ki][1]
            if k & 0x10000:                       # BIOS key: buffer, and a press + release on the port
                self.bios_keys.append((k & 0xff, (k >> 8) & 0xff))
                self.kbd_queue.append((k >> 8) & 0x7f); self.kbd_queue.append(((k >> 8) & 0x7f) | 0x80)
                self.ki += 1; continue
            v = 0 if k & 0x80 else 1
            if self.kl: self.wb(self.ds * 16 + self.kl, bytes([k & 0xff]))
            was = self.rb(self.ds * 16 + self.kt + (k & 0x7f), 1)[0]; ha = self.ds * 16 + self.kh
            if self.kh and v and not was: self.wb(ha, bytes([(self.rb(ha, 1)[0] + 1) & 0xff]))
            if self.kh and not v and was and self.rb(ha, 1)[0]: self.wb(ha, bytes([self.rb(ha, 1)[0] - 1]))
            self.wb(self.ds * 16 + self.kt + (k & 0x7f), bytes([v]))
            if self.ks >= 0: self.wb(self.ds * 16 + self.ks + (k & 0x7f), bytes([v]))
            self.ki += 1
    def _in(self, uc, port, size, ud):
        if port == 0x3DA:
            f = int(self.time_us // 14268)
            if f != self.rt_frame:
                self.rt_frame = f; self.observe(); return 9
            self.idle_hint = True
            return 1 if (self.time_us % 14268.0) / 14268.0 * 449 % 1 > 0.8 else 0
        return super()._in(uc, port, size, ud)
    def int16(self):                      # BIOS keyboard reads are sample points too (an empty
        # buffer is polled in a tight loop: there, at most once per emulated millisecond)
        if self.bios_keys or self.time_us - getattr(self, 'i16_t', -1e9) >= 1000:
            self.i16_t = self.time_us; self.observe()
        super().int16()
    def _out(self, uc, port, size, value, ud):
        if os.environ.get('TS_DACLOG') and port in (0x3C7, 0x3C8, 0x3C9) and len(self.raw) in (50, 51):
            from unicorn.x86_const import UC_X86_REG_CS, UC_X86_REG_IP
            print(f'    out {port:x} {value:02x} sub {self.dac_sub} w {self.dac_w:02x} at {uc.reg_read(UC_X86_REG_CS) - self.base0:04x}:{uc.reg_read(UC_X86_REG_IP):04x}')
        super()._out(uc, port, size, value, ud)
        if port == 0x3C9 and size == 1 and self.dac_w == 0 and self.dac_sub == 0: self.observe()

def run_orig(d, prog, args, keys):
    dg, kt, ks, kh, kl, pts = PROGS[prog]
    pc = ObsPC(d, mips=50)
    base = pc.load(prog.upper(), (' ' + args) if args else '')
    pc.setup(keys, base + dg, kt, ks, kh, kl); pc.base0 = base
    for seg, off in pts:
        a = (base + seg) * 16 + off
        pc.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: pc.observe(), None, a, a)
    n = 0
    while pc.running and n < 3000000:
        if pc.step(1) == 'hlt': break
        n += 1
        if os.environ.get('TS_PROG') and n % 20000 == 0:
            print(f'    orig step {n}: states {len(pc.raw)} still {pc.still} t {pc.time_us/1e6:.1f}s key {pc.ki}/{len(pc.keys)} at {pc.uc.reg_read(__import__("unicorn").x86_const.UC_X86_REG_CS)-pc.base0:04x}:{pc.uc.reg_read(__import__("unicorn").x86_const.UC_X86_REG_IP):04x}', flush=True)
    pc.observe()
    dd = os.environ.get('TS_DUMP')
    if dd:
        for i, r in enumerate(pc.raw): open(os.path.join(dd, f'orig_{i:04d}.bin'), 'wb').write(r)
        open(os.path.join(dd, 'orig_ips.txt'), 'w').write('\n'.join(f'{i} {c:04x}:{o:04x}' for i, (c, o) in enumerate(getattr(pc, 'ips', []))))
    return [fnv1a(r) for r in pc.raw], (pc.exit_code if not pc.running else -1)

port = T.Port(); lib = port.lib
lib.ts_fnv.restype = ctypes.c_uint64
def fnv1a(data): return lib.ts_fnv(data, len(data))
def run_port(d, prog, args, keys):
    ctypes.memmove(ctypes.addressof(ctypes.c_char.in_dll(lib, 'g_datadir')), d.encode() + b'\0', len(d) + 1)
    kk = (ctypes.c_int * (2 * len(keys) + 2))(*[x for k in keys for x in k])
    obs = (ctypes.c_uint64 * 65536)(); n = ctypes.c_int()
    rc = lib.ts_fe_run(prog.encode(), args.encode(), kk, len(keys), obs, ctypes.byref(n))
    return list(obs[:n.value]), rc

DN, UP, ENT, ESC, LT, RT, SPC = 0x50, 0x48, 0x1c, 0x01, 0x10, 0x11, 0x39   # (left / right: the CFG keys below)
def tap(at, k): return [(at, k), (at + 1, k | 0x80) if at >= 0 else (-1, k | 0x80)]
def rtap(n, k): return [(100000 + n, k), (100001, k | 0x80)]       # n states after the previous key
def taps(*ks): return sum((tap(-1, k) for k in ks), [])          # each once the screen is still
def bk(at, ch, scan): return [(at, 0x10000 | scan << 8 | (ord(ch) if isinstance(ch, str) else ch))]   # at -1: when still

SCEN = [  # (desc, program, args, keys, cfg sound byte)
    ('harry13 no sound, full run', 'harry13.-0', '-RUN', [], 0),
    ('harry13 enter on logo', 'harry13.-0', '-RUN', [(3, ENT)], 0),
    ('harry13 esc on second screen', 'harry13.-0', '-RUN', [(250, ESC)], 0),
    ('harry13 without -RUN', 'harry13.-0', '', [], 0),
    ('harry1 start-up', 'harry1.-0', '-RUN', [], 0),
    ('harry1 SB configured, none found', 'harry1.-0', '-RUN', [], 2),
    ('harry1 NOPAGE', 'harry1.-0', 'NOPAGE -RUN', [], 4),
    ('harry1 INFO', 'harry1.-0', '-RUN info', [], 1),
    ('harry1 INFO with SB', 'harry1.-0', 'INFO -RUN', [], 3),
    ('harry0 enter', 'harry0.-0', '-RUN', bk(-1, 13, 0x1c), 0),
    ('harry0 options', 'harry0.-0', '-RUN', bk(-1, 'n', 0x31) + bk(-1, 'T', 0x14) + bk(-1, 'p', 0x19) + bk(-1, 'm', 0x32)
     + bk(-1, 's', 0x1f) + bk(-1, 't', 0x14) + bk(-1, 0, 0x3b) + bk(-1, 27, 1), 2),
    ('harry0 joystick', 'harry0.-0', '-RUN', bk(-1, 'c', 0x2e) + bk(-1, 'x', 0x2d) + bk(-1, 13, 0x1c) + bk(-1, 13, 0x1c), 0),
    ('harry0 redefine keys', 'harry0.-0', '-RUN', bk(-1, 'k', 0x25) + taps(0x1e, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23)
     + bk(-1, 13, 0x1c), 0),
    ('harry0 redefine, esc', 'harry0.-0', '-RUN', bk(-1, 'k', 0x25) + taps(0x1e, 0x01) + bk(-1, 13, 0x1c), 0),
    ('harry11 easy, mission 1', 'harry11.-0', '-RUN', tap(40, UP) + tap(60, ENT) + taps(ENT), 0),
    ('harry11 hard, mission 3', 'harry11.-0', '-RUN', tap(40, DN) + tap(60, ENT) + taps(0x13, ENT), 0),
    ('harry11 mission 4 locked', 'harry11.-0', '-RUN', tap(40, SPC) + taps(RT, RT, RT, RT, LT, 0x12, ESC), 0),
    ('harry11 esc on difficulty', 'harry11.-0', '-RUN', tap(40, ESC), 0),
    ('harry11 shareware', 'harry11.-0', 'SHWR -RUN', tap(40, ENT) + taps(RT, ENT, ENT), 0),
    ('harry11 cheat', 'harry11.-0', 'CHEAT 3 7', [], 0),
    ('harry2 continue', 'harry2.-0', '-RUN', taps(ENT), 0),
    ('harry2 continue late', 'harry2.-0', '-RUN', tap(60, SPC), 0),
    ('harry2 run out', 'harry2.-0', '-RUN', [], 0),
    ('harry10 tally', 'harry10.-0', '-RUN', tap(400, ENT), 0, {0x1e: [3], 0x10: [2, 0], 0x1f: [95, 0, 0, 0], 0x19: [0x10, 0xff, 0, 0]}),
    ('harry10 key during count', 'harry10.-0', '-RUN', tap(60, SPC), 0, {0x1e: [9]}),
    ('harry10 nothing to count', 'harry10.-0', '-RUN', tap(150, ENT), 0),
    ('harry15 full run', 'harry15.-0', 'seb7.mod -RUN', [], 0),
    ('harry15 space on the title', 'harry15.-0', 'finale.mod -RUN', [(3, SPC)], 0),
    ('harry15 enter during the credits', 'harry15.-0', 'seb7.mod -RUN', [(60, ENT)], 0),
    ('harry14 space held, full run', 'harry14.-0', '-RUN', [(2, SPC)], 0),
    ('harry14 esc on the first caption', 'harry14.-0', '-RUN', [(4, ESC)], 0),
    ('harry14 enter while Diane talks', 'harry14.-0', '-RUN', [(2, SPC), (60, SPC | 0x80), (100, ENT)], 0),
    ('harry3 mission 1 briefing, space held', 'harry3.-0', 'MISSION1.DLG seb3.mod -RUN', [(2, SPC)], 0),
    ('harry3 ending and mission 3, space held', 'harry3.-0', 'MISSION3.DLG seb3.mod END MIS2END.DLG -RUN', [(2, SPC)], 0),
    ('harry3 esc', 'harry3.-0', 'MIS4END.DLG seb3.mod -RUN', [(40, ESC)], 0),
    ('harry4 mission 1', 'harry4.-0', 'MISSION1.ROB M1 -RUN', [], 0),
    ('harry4 mission 4', 'harry4.-0', 'MISSION4.ROB M4 -RUN', [], 0),
    ('harry8 name entry', 'harry8.-0', '-RUN', bk(-1, 'a', 0x1e) + bk(-1, 'B', 0x30) + bk(-1, 8, 0x0e) + bk(-1, '*', 0x09)
     + bk(-1, 'q', 0x10) + bk(-1, 'w', 0x11) + bk(-1, 'e', 0x12) + bk(-1, 'r', 0x13) + bk(-1, 't', 0x14) + bk(-1, 13, 0x1c), 0,
     {0x19: [0x40, 0x42, 0x0f, 0], 0x13: [5], 0x14: [1]}),
    ('harry8 arrow key and esc', 'harry8.-0', '-RUN', bk(-1, 0, 0x48) + bk(-1, 'z', 0x2c) + bk(-1, 13, 0x1c) + tap(-1, ESC), 0,
     {0x19: [0x40, 0x42, 0, 0], 0x13: [2], 0x14: [7]}),
    ('harry8 no high score', 'harry8.-0', '-RUN', [], 0, {0x19: [0, 0, 0, 0x80]}),
    ('harry8 cheat', 'harry8.-0', 'CHEAT 99 -RUN', bk(-1, 13, 0x1c) + bk(-1, 'x', 0x2d) + bk(-1, 13, 0x1c), 0),
    ('harry9 new game', 'harry9.-0', '-RUN', tap(150, ENT), 0),
    ('harry9 down x2, setup', 'harry9.-0', '-RUN', tap(150, DN) + tap(170, DN) + tap(200, ENT), 0),
    ('harry9 up to quit', 'harry9.-0', '-RUN', tap(150, UP) + tap(180, ENT), 0),
    ('harry9 esc then enter', 'harry9.-0', '-RUN', tap(150, ESC) + tap(190, ENT), 0),
    ('harry9 idle to attract', 'harry9.-0', '-RUN', [], 0),
    ('harry9 high scores', 'harry9.-0', '-RUN', tap(150, DN) + tap(160, DN) + tap(170, DN) + tap(180, ENT) + tap(184, ESC)
     + tap(200, UP) + tap(210, UP) + tap(220, UP) + tap(230, ENT), 0),
    ('harry9 help pages', 'harry9.-0', '-RUN', tap(150, DN) + tap(160, DN) + tap(170, DN) + tap(180, DN) + tap(190, ENT)
     + taps(*([DN] * 14 + [UP, ESC])) + rtap(20, UP) + rtap(10, UP) + rtap(10, UP) + rtap(10, UP) + rtap(10, ENT), 0),
    ('harry9 adverts', 'harry9.-0', '-RUN', tap(150, UP) + tap(160, UP) + tap(170, ENT) + taps(*([DN] * 6 + [UP, ESC]))
     + rtap(20, DN) + rtap(10, ENT), 0),
    ('harry9 restore list', 'harry9.-0', '-RUN', tap(150, DN) + tap(160, ENT) + taps(DN, DN, ENT, UP, ESC)
     + rtap(20, UP) + rtap(10, ENT), 0),
    ('harry9 restore a slot', 'harry9.-0', '-RUN', tap(150, DN) + tap(160, ENT) + taps(DN, ENT), 0),
]
if len(sys.argv) > 1: SCEN = [x for x in SCEN if x[1].startswith(sys.argv[1]) or x[0].startswith(sys.argv[1])]

def prepare(sound, over=None):
    d = tempfile.mkdtemp()
    for n in os.listdir(T.RUN):
        if n.upper() in ('HARRY.CFG', 'HARRY.TOP') or n.upper().endswith('.$$$') or n.upper().startswith('SLOT.'): continue
        shutil.copy2(os.path.join(T.RUN, n), d)
    # the movement keys are moved off the arrows so that only the scan-code tests react to them
    cfg = bytearray([sound, 0, 0, 1, 0, 0, 0x20, 0x02, 7] + [0] * 0x21 + [0x10, 0x11, 0x12, 0x13, 0x14, 0x15] + [0] * 5)
    for o, v in (over or {}).items(): cfg[o:o + len(v)] = bytes(v)
    open(os.path.join(d, 'HARRY.CFG'), 'wb').write(bytes(cfg))
    top = bytearray(100)
    for i, (name, score, lev) in enumerate([('HARRY', 123456, 0x43), ('zed', 99, 0x11), ('BAD SUM', 5, 0x22),
                                            ('ACE 7.', 1000000, 0x44), ('', 0, 0)]):
        e = i * 20; nm = name.encode(); top[e] = len(nm); top[e + 1:e + 1 + len(nm)] = nm
        top[e + 0xb:e + 0xf] = score.to_bytes(4, 'little'); top[e + 0xf] = lev
        s = sum(nm) + (1 if name == 'BAD SUM' else 0); top[e + 0x10:e + 0x14] = s.to_bytes(4, 'little')
    open(os.path.join(d, 'HARRY.TOP'), 'wb').write(bytes(top))
    for i, name in ((2, 'MY GAME'), (4, 'zone four')):
        rec = bytearray(0x4a); nm = name.encode(); rec[0] = len(nm); rec[1:1 + len(nm)] = nm
        rec[0x15:0x15 + 0x35] = bytes((i * 7 + k) & 0xff for k in range(0x35)); rec[0x28] = i; rec[0x29] = i + 1
        open(os.path.join(d, f'SLOT.{i}'), 'wb').write(bytes(b ^ 0x29 for b in rec))
    return d

def files(d):
    return [open(os.path.join(d, n), 'rb').read().hex() if os.path.exists(os.path.join(d, n)) else '' for n in ('HARRY.CFG', 'HARRY.TOP')]

ok = bad = 0
for desc, prog, args, keys, snd, *over in SCEN:
    over = over[0] if over else None
    d = prepare(snd, over); so, co = run_orig(d, prog, args, keys); fo = files(d); shutil.rmtree(d)
    d = prepare(snd, over); sp, cp = run_port(d, prog, args, keys); fp = files(d); shutil.rmtree(d)
    print(f'  {desc}: exit {co}/{cp}, states {len(so)}/{len(sp)}' + ('' if fo == fp else f', files differ'), flush=True)
    for nm, a, b in zip(('CFG', 'TOP'), fo, fp):
        if a != b: print(f'    {nm} orig {a}\n    {nm} port {b}')
    if so == sp and co == cp and fo == fp: ok += 1
    else:
        bad += 1
        i = next((i for i in range(min(len(so), len(sp))) if so[i] != sp[i]), min(len(so), len(sp)))
        print(f'FAIL {desc}: first state difference at {i}')
print(f'fe: {ok} passed, {bad} failed')
