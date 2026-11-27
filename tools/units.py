"""Split each TP module into code segments (units) and fingerprint them to find shared units."""
import sys, os, glob, hashlib, struct
sys.path.insert(0, os.path.dirname(__file__)); from mz import MZ
from capstone import *
cs = Cs(CS_ARCH_X86, CS_MODE_16)
def module_segments(m):
    segs = m.segvals()
    ds = None
    # DS: the TP System init loads DS from a relocated imm; take max seg value below SS that isn't a code target
    # Heuristic: highest seg value referenced is DGROUP when it's > all far call targets.
    calls = set()
    for i in cs.disasm(bytes(m.image[m.cs*16+m.ip:m.cs*16+m.ip+0x100]), 0):
        if i.mnemonic == 'lcall' and '[' not in i.op_str: calls.add(int(i.op_str.split(',')[0], 16))
        if i.mnemonic == 'push' and i.op_str == 'bp': break
    system = max(calls)
    allseg = sorted(set(segs) | {0})
    ds = [s for s in allseg if s > system]
    ds = ds[0] if ds else None
    code = [s for s in allseg if ds is None or s < ds]
    bounds = []
    for i, s in enumerate(code):
        e = code[i+1] if i+1 < len(code) else ds
        bounds.append((s, s*16, e*16))
    return bounds, ds, system, calls
def fingerprint(m, start, end):
    b = bytearray(m.image[start:end])
    for a in m.reloc_addrs:
        if start <= a < end - 1: b[a-start] = b[a-start+1] = 0
    return hashlib.sha1(b).hexdigest()[:10]
if __name__ == '__main__':
    files = sys.argv[1:]; table = {}
    for f in files:
        m = MZ(f); bounds, ds, system, calls = module_segments(m)
        name = os.path.basename(f)
        print(f'{name}: DS={ds:04x} System={system:04x} code=0x{ds*16:x} data={(m.ss-ds)*16:x}')
        for s, a, e in bounds:
            fp = fingerprint(m, a, e); table.setdefault(fp, []).append((name, s, e-a))
    print()
    for fp, v in sorted(table.items(), key=lambda kv: (-len(kv[1]), kv[1][0][2])):
        print(fp, f'size={v[0][2]:5x} n={len(v):2}', ' '.join(f'{n.split(".")[0]}:{s:04x}' for n, s, _ in v))

def fuzzy(m, start, end):
    ops = [i.mnemonic for i in cs.disasm(bytes(m.image[start:end]), 0)]
    return hashlib.sha1(' '.join(ops).encode()).hexdigest()[:10]
def fuzzy_table(files):
    table = {}
    for f in files:
        m = MZ(f); bounds, ds, system, calls = module_segments(m)
        name = os.path.basename(f).split('.')[0]
        for s, a, e in bounds: table.setdefault((fuzzy(m, a, e), e-a), []).append((name, s))
    return table
