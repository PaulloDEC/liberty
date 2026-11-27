"""End-to-end with random keyboard play (not a demo): key events are applied at frame
boundaries to both sides identically (via the port's kb_isr on the emulator's memory).  Frames
where the port would block waiting for a key (level intro after a death) are resynchronised.
Usage: t_e2e_play.py frames seed [mission zone]"""
import sys, os, struct, ctypes, random
sys.path.insert(0, os.path.dirname(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
from pcemu import PC
from unicorn import UC_HOOK_CODE
from actor_common import Runner
N = int(sys.argv[1]) if len(sys.argv) > 1 else 300
rnd = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 1)
R = Runner(1); D = R.D
R.exclude(0x46c, 5)
step = R.port.fn('ts_session_step', ctypes.c_int, ctypes.c_int, ctypes.c_int)
kb = R.port.fn('kb_isr', None, ctypes.c_uint8)
argv = (ctypes.c_char_p * 2)(b'harry5', b'-RUN')
ctypes.c_int.in_dll(R.port.lib, 'tp_argc').value = 2
ctypes.c_void_p.in_dll(R.port.lib, 'tp_argv').value = ctypes.cast(argv, ctypes.c_void_p).value
cfgp = os.path.join(T.RUN, 'HARRY.CFG'); cfg0 = open(cfgp, 'rb').read()
if len(sys.argv) > 4:
    cfg = bytearray(cfg0); cfg[0x13], cfg[0x14] = int(sys.argv[3]), int(sys.argv[4]); open(cfgp, 'wb').write(cfg)
try:
    pc = PC(T.RUN, mips=10)
    pc.load('HARRY5.-0', ' -RUN')
    base = pc.base
    loop_lin = base * 16 + 0x43e4; isr_lin = (base + 0x463) * 16 + 0xbcc5; reset_lin = base * 16 + 0x404e
    nisr = [0]; nbefore = [None]
    pc.uc.hook_add(UC_HOOK_CODE, lambda uc, a, s, u: nisr.__setitem__(0, nisr[0] + 1), None, isr_lin, isr_lin)
    pc.uc.hook_add(UC_HOOK_CODE, lambda uc, a, s, u: nbefore.__setitem__(0, nisr[0]), None, reset_lin, reset_lin)
    held = set()
    def run_to_loop(limit=400000):
        h = T.break_at(pc, loop_lin); n = 0
        while not pc.hit and pc.running:
            if pc.step(1) == 'hlt': break
            n += 1
            if n % 3000 == 0: pc.key(0x1c, 13)           # get past "Ready" / prompts
            if n > limit: break
        pc.uc.hook_del(h); pc.uc.ctl_flush_tb()
        return pc.hit
    assert run_to_loop()
    # keys: arrows, Ctrl, Alt, Space, 1-7, R, PgUp, PgDn
    KEYS = [0x48, 0x50, 0x4b, 0x4d, 0x1d, 0x38, 0x39, 2, 3, 4, 5, 6, 7, 8, 0x13, 0x49, 0x51]
    def keyevent(mem):
        evs = []
        if rnd.random() < 0.3:
            k = rnd.choice(KEYS)
            if k in held: held.discard(k); evs.append(k | 0x80)
            else: held.add(k); evs.append(k)
        if not evs: return mem
        R.port.load(mem, R.ds)
        for e in evs: kb(e)
        new = R.port.mem()
        for a, n in ((D + 0xf832, 0x80), (D + 0xf933, 2)): pc.uc.mem_write(a, new[a:a + n])
        return bytes(pc.uc.mem_read(0, 0x110000))
    prev = keyevent(bytes(pc.uc.mem_read(0, 0x110000)))
    ok = bad = resync = 0; seen = set()
    for k in range(N):
        nisr[0] = 0; nbefore[0] = None
        pc.step(1)
        if not run_to_loop():
            print('original left the loop at frame', k, 'exit code', hex(pc.exit_code)); break
        cur = bytes(pc.uc.mem_read(0, 0x110000)); seen.add(cur[D + 0x98ac])
        R.port.load(prev, R.ds)
        r = step(nisr[0], nisr[0] if nbefore[0] is None else nbefore[0])
        # frames with many timer interrupts (fades, the level intro) cannot be replayed with the
        # interrupts at the right places: resynchronised instead of compared
        if r == -0x2000 or r < -0x1000 or nisr[0] > 4:
            resync += 1
        else:
            hp_o, hp_s, he_o, he_s = struct.unpack_from('<HHHH', cur, D + 0x1824)
            save = R.RANGES; R.exclude(hp_s * 16 + hp_o, max(0, he_s * 16 + he_o - hp_s * 16 - hp_o))
            d = T.diff(cur, R.port.mem(), R.RANGES); R.RANGES = save
            if d:
                bad += 1
                if bad <= 5: print(f'FAIL frame {k} isr={nisr[0]} state={cur[D + 0x98ac]:#x}', T.fmt_diff(d, R.ds)[:500])
            else: ok += 1
        prev = keyevent(cur)
    print('player states seen:', sorted(hex(x) for x in seen), 'score', struct.unpack_from('<I', cur, D + 0x98a6)[0], 'lives', cur[D + 0x553])
    print(f'e2e_play: {ok} passed, {bad} failed, {resync} resynced')
finally:
    open(cfgp, 'wb').write(cfg0)
