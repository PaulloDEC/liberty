"""DS address translation between modules: procedures that are the same code (procmatch
signature) are aligned instruction by instruction, and every DS address used by the reference
module's copy is paired with the other module's.  Output: for each module, the pairs
(ref_addr -> mod_addr) with conflicts reported.  Usage: xlat.py REF MOD [--c NAME]"""
import re, sys, os, collections
sys.argv += [] 
HERE = os.path.dirname(os.path.abspath(__file__)); ASM = os.path.join(HERE, '..', '..', 'work', 'asm')
def raw(mod):
    out = collections.OrderedDict(); cur = None
    for l in open(os.path.join(ASM, mod + '.asm')):
        m = re.match(r'^(s[0-9a-f]{4}_[0-9a-f]{4}):', l)
        if m: cur = m.group(1); out[cur] = []; continue
        m = re.match(r'^  [0-9a-f]{4}: [0-9a-f]+\s+(\S+)\s*(.*?)(\s+;.*)?$', l)
        if m and cur: out[cur].append((m.group(1), m.group(2)))
    return out
def norm(mn, op):
    op = re.sub(r'\b(s[0-9a-f]{4}_[0-9a-f]{4}|SYS_\w+\??|\.[0-9a-f]{4})\b', 'T', op)
    return mn + ' ' + re.sub(r'0x[0-9a-f]{3,4}\b', 'N', op)
def dsrefs(ins, nxt):
    """DS addresses referenced by one instruction (memory operand without base, or
    'mov di, imm' followed by 'push ds')"""
    mn, op = ins; out = []
    for m in re.finditer(r'\[(0x[0-9a-f]+)\]', op): out.append(int(m.group(1), 16))
    if mn == 'mov' and re.match(r'di, 0x[0-9a-f]+$', op) and nxt and nxt[0] == 'push' and nxt[1] == 'ds':
        out.append(int(op.split(', ')[1], 16))
    return out
def pairs(ref, mod):
    R, M = raw(ref), raw(mod)
    sigs = collections.defaultdict(list)
    for p, ls in R.items(): sigs['\n'.join(norm(*i) for i in ls)].append(p)
    m = collections.defaultdict(collections.Counter)
    for p, ls in M.items():
        k = '\n'.join(norm(*i) for i in ls)
        if k not in sigs: continue
        rl = R[sigs[k][0]]
        for i, (a, b) in enumerate(zip(rl, ls)):
            ra = dsrefs(a, rl[i + 1] if i + 1 < len(rl) else None)
            ma = dsrefs(b, ls[i + 1] if i + 1 < len(ls) else None)
            for x, y in zip(ra, ma): m[x][y] += 1
    return m
if __name__ == '__main__':
    ref, mod = sys.argv[1], sys.argv[2]
    m = pairs(ref, mod)
    conf = {k: v for k, v in m.items() if len(v) > 1}
    deltas = collections.Counter((v.most_common(1)[0][0] - k) & 0xffff for k, v in m.items())
    print(f'{len(m)} addresses, {len(conf)} conflicts; deltas: {[(hex(d), n) for d, n in deltas.most_common(8)]}')
    for k, v in sorted(conf.items())[:10]: print('  conflict', hex(k), {hex(a): n for a, n in v.items()})
