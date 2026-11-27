"""CARNAGE.EXE launcher vs carnage.c: the original runs in the emulator with DOS EXEC intercepted;
both sides get the same scripted exit codes and must request the same programs with the same
command tails, and leave the same HARRY.CFG / HARRY.TOP at every EXEC."""
import sys, os, ctypes, shutil, struct, tempfile, random
sys.path.insert(0, os.path.dirname(__file__)); sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
from pcemu import PC
from unicorn.x86_const import *

SCEN = [  # (description, CARNAGE args, script of exit codes per program, with defaults)
    ('first run, quit', ['SKIP'], [], True),
    ('intro, credits, demo, quit', [], [('harry15.-0', 0), ('harry5.-0', 0x96)], False),
    ('new game: zone, mission, game over, continue', ['SKIP'],
     [('harry9.-0', 0), ('harry5.-0', 0x98), ('harry5.-0', 0x7b), ('harry5.-0', 0x65), ('harry2.-0', 0),
      ('harry5.-0', 0x65), ('harry2.-0', 0x64), ('harry15.-0', 0x0a)], False),
    ('continue, restart, abort', ['SKIP', 'NOLEV'], [('harry9.-0', 1), ('harry5.-0', 0x6f), ('harry5.-0', 0x98), ('harry5.-0', 0xfd)], False),
    ('setup, hiscores, attract', ['SKIP', '/C'], [('harry9.-0', 2), ('harry9.-0', 3), ('harry9.-0', 0x64),
      ('harry15.-0', 0), ('harry5.-0', 0), ('harry15.-0', 0x0a)], False),
    ('mission 4 complete', ['SKIP'], [('harry9.-0', 0), ('harry11.-0', 0), ('harry5.-0', 0x7b), ('harry5.-0', 0x7b),
      ('harry5.-0', 0x7b), ('harry5.-0', 0x7b), ('harry15.-0', 0x0a)], False),
    ('shareware', ['SKIP', 'SHWR'], [('harry9.-0', 0), ('harry5.-0', 0x7b), ('harry15.-0', 0x0a)], False),
]

def script_codes(script):
    q = list(script)
    def code(prog):
        for i, (p, c) in enumerate(q):
            if p == prog: q.pop(i); return c
        return 6 if prog == 'harry9.-0' else 0x0a if prog == 'harry15.-0' else 0
    return code

def snapshot_files(d):
    out = []
    for n in ('HARRY.CFG', 'HARRY.TOP'):
        p = os.path.join(d, n); out.append(open(p, 'rb').read() if os.path.exists(p) else b'')
    return out

def run_orig(d, args, code):
    pc = PC(d, mips=50)
    log = []; last = [0]
    def h21(pc):
        ah = pc.r(UC_X86_REG_AX) >> 8
        if ah == 0x4b:
            ds, dx = pc.r(UC_X86_REG_DS), pc.r(UC_X86_REG_DX)
            name = bytes(pc.uc.mem_read(ds * 16 + dx, 80)).split(b'\0')[0].decode().lower()
            es, bx = pc.r(UC_X86_REG_ES), pc.r(UC_X86_REG_BX)
            to, ts = struct.unpack('<HH', bytes(pc.uc.mem_read(es * 16 + bx + 2, 4)))
            n = pc.uc.mem_read(ts * 16 + to, 1)[0]
            tail = bytes(pc.uc.mem_read(ts * 16 + to + 1, n)).decode()
            log.append((name, tail.strip(), snapshot_files(d)))
            exists = os.path.exists(os.path.join(d, name.upper())) or os.path.exists(os.path.join(d, name))
            if not exists: pc.set_cf(True); pc.w(UC_X86_REG_AX, 2); return True
            last[0] = code(name); pc.set_cf(False); pc.w(UC_X86_REG_AX, 0); return True
        if ah == 0x4d: pc.w(UC_X86_REG_AX, last[0]); pc.set_cf(False); return True
        return False
    pc.int_hooks[0x21] = h21
    pc.load('CARNAGE.EXE', ''.join(' ' + a for a in args))
    n = 0
    while pc.running and n < 200000:
        if pc.step(1) == 'hlt': break
        n += 1
    return log, pc.exit_code

port = T.Port(); lib = port.lib
EXEC = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_char_p, ctypes.c_char_p)
def run_port(d, args, code):
    log = []
    ctypes.create_string_buffer(d.encode())
    ctypes.memmove(ctypes.addressof(ctypes.c_char.in_dll(lib, 'g_datadir')), d.encode() + b'\0', len(d) + 1)
    def ex(prog, a):
        prog = prog.decode(); log.append((prog, a.decode().strip(), snapshot_files(d)))
        if not os.path.exists(os.path.join(d, prog.upper())) and not os.path.exists(os.path.join(d, prog)): return -1
        return code(prog)
    cb = EXEC(ex)
    ctypes.c_void_p.in_dll(lib, 'carnage_exec').value = ctypes.cast(cb, ctypes.c_void_p).value
    argv = (ctypes.c_char_p * (len(args) + 1))(b'carnage', *[a.encode() for a in args])
    rc = lib.ts_carnage(len(args) + 1, argv)
    return log, rc

ok = bad = 0
for desc, args, script, first in SCEN:
    res = []
    for side in (run_orig, run_port):
        d = tempfile.mkdtemp()
        for n in os.listdir(T.RUN):
            if n.upper() in ('HARRY.CFG', 'HARRY.TOP') or n.upper().endswith('.$$$'): continue
            shutil.copy(os.path.join(T.RUN, n), d)
        if not first:
            open(os.path.join(d, 'HARRY.CFG'), 'wb').write(bytes([2, 0, 0, 1] + [0] * 0x26 + [0x4b, 0x4d, 0x48, 0x50, 0x38, 0x1d] + [0] * 5))
            open(os.path.join(d, 'HARRY.TOP'), 'wb').write(bytes(range(100)))
        res.append(side(d, args, script_codes(script)))
        shutil.rmtree(d)
    (lo, co), (lp, cp) = res
    same = [ (a[0], a[1]) for a in lo ] == [ (b[0], b[1]) for b in lp ] and all(a[2] == b[2] for a, b in zip(lo, lp))
    if same: ok += 1
    else:
        bad += 1
        print('FAIL', desc)
        for i in range(max(len(lo), len(lp))):
            a = lo[i] if i < len(lo) else None; b = lp[i] if i < len(lp) else None
            print('  orig', a and (a[0], a[1], a[2][0].hex()), '\n  port', b and (b[0], b[1], b[2][0].hex()))
print(f'carnage: {ok} passed, {bad} failed')
