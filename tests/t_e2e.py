"""End-to-end: run HARRY5 in demo mode in the emulator; at every pass of the session loop
(0000:43E4, the call to the player tick) take the whole memory, and check that the port's
loop body (ts_session_step) turns frame k's memory into frame k+1's, given the same number of
timer interrupts.  Usage: t_e2e.py [frames] [mission zone]"""
import sys, os, struct, ctypes, shutil
sys.path.insert(0, os.path.dirname(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
from pcemu import PC
from unicorn import UC_HOOK_CODE
from actor_common import Runner
N = int(sys.argv[1]) if len(sys.argv) > 1 else 200
R = Runner(1); D = R.D
step = R.port.fn('ts_session_step', ctypes.c_int, ctypes.c_int, ctypes.c_int)
R.exclude(0x46c, 5)                      # BIOS tick count: advanced by the chained BIOS handler
argv = (ctypes.c_char_p * 3)(b'harry5', b'*DEMOMODE*', b'-RUN')
ctypes.c_int.in_dll(R.port.lib, 'tp_argc').value = 3
ctypes.c_void_p.in_dll(R.port.lib, 'tp_argv').value = ctypes.cast(argv, ctypes.c_void_p).value
if len(sys.argv) > 3:                      # choose the level via HARRY.CFG in the sandbox
    cfgp = os.path.join(T.RUN, 'HARRY.CFG'); cfg = bytearray(open(cfgp, 'rb').read())
    cfg[0x13], cfg[0x14] = int(sys.argv[2]), int(sys.argv[3]); open(cfgp, 'wb').write(cfg)
pc = PC(T.RUN, mips=10)
pc.load('HARRY5.-0', ' *DEMOMODE* -RUN')
base = pc.base
loop_lin = base * 16 + 0x43e4; isr_lin = (base + 0x463) * 16 + 0xbcc5
nisr = [0]; nbefore = [None]
pc.uc.hook_add(UC_HOOK_CODE, lambda uc, a, s, u: nisr.__setitem__(0, nisr[0] + 1), None, isr_lin, isr_lin)
reset_lin = base * 16 + 0x404e             # tick_count := 0 after the 27 Hz wait
pc.uc.hook_add(UC_HOOK_CODE, lambda uc, a, s, u: nbefore.__setitem__(0, nisr[0]), None, reset_lin, reset_lin)
def run_to_loop():
    h = T.break_at(pc, loop_lin)
    while not pc.hit:
        if pc.step(1) == 'hlt' or not pc.running: break
    pc.uc.hook_del(h); pc.uc.ctl_flush_tb()
    return pc.hit
assert run_to_loop(), 'session loop not reached'
prev = bytes(pc.uc.mem_read(0, 0x110000))
ok = bad = 0
for k in range(N):
    nisr[0] = 0; nbefore[0] = None
    pc.step(1)                                   # leave the breakpoint
    if not run_to_loop(): print('original left the loop at frame', k); break
    cur = bytes(pc.uc.mem_read(0, 0x110000))
    R.port.load(prev, R.ds)
    step(nisr[0], nisr[0] if nbefore[0] is None else nbefore[0])
    hp_o, hp_s, he_o, he_s = struct.unpack_from('<HHHH', cur, D + 0x1824)
    save = R.RANGES; R.exclude(hp_s * 16 + hp_o, max(0, he_s * 16 + he_o - hp_s * 16 - hp_o))
    d = T.diff(cur, R.port.mem(), R.RANGES); R.RANGES = save
    if d:
        bad += 1
        if bad <= 5: print(f'FAIL frame {k} isr={nisr[0]}', T.fmt_diff(d, R.ds)[:500])
    else: ok += 1
    prev = cur
print(f'e2e: {ok} passed, {bad} failed')
