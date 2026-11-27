"""Fuzzy procedure matching across modules: each proc's instruction stream is normalised
(numbers > 0xFF and call/jump targets masked) and hashed; reports, per module, how much code
matches HARRY5 procedures (already ported or not) and which procs are shared between modules.
Usage: procmatch.py [report|map MODULE]"""
import re, sys, os, hashlib, collections
ASM = os.path.join(os.path.dirname(__file__), '..', '..', 'work', 'asm')
PORTED = set(open(os.path.join(os.path.dirname(__file__), 'ported.txt')).read().split())
def procs(mod):
    out = collections.OrderedDict(); cur = None
    for l in open(os.path.join(ASM, mod + '.asm')):
        m = re.match(r'^(s[0-9a-f]{4}_[0-9a-f]{4}):', l)
        if m: cur = m.group(1); out[cur] = []; continue
        m = re.match(r'^  [0-9a-f]{4}: [0-9a-f]+\s+(\S+)\s*(.*?)(\s+;.*)?$', l)
        if m and cur:
            mn, op = m.group(1), m.group(2)
            op = re.sub(r'\b(s[0-9a-f]{4}_[0-9a-f]{4}|SYS_\w+\??|\.[0-9a-f]{4})\b', 'T', op)
            op = re.sub(r'0x[0-9a-f]{3,4}\b', 'N', op)
            out[cur].append(mn + ' ' + op)
    return out
def sig(lines): return hashlib.sha1('\n'.join(lines).encode()).hexdigest()[:12]
MODS = ['HARRY5', 'CARNAGE', 'HARRY0', 'HARRY1', 'HARRY2', 'HARRY3', 'HARRY4', 'HARRY7', 'HARRY8', 'HARRY9',
        'HARRY10', 'HARRY11', 'HARRY13', 'HARRY14', 'HARRY15', 'HARRY99']
P = {m: procs(m) for m in MODS}
h5 = {}
for p, ls in P['HARRY5'].items(): h5.setdefault(sig(ls), []).append(p)
if len(sys.argv) > 2 and sys.argv[1] == 'map':
    m = sys.argv[2]
    for p, ls in P[m].items():
        s = sig(ls); hits = h5.get(s, [])
        tag = ('PORTED ' if any(h in PORTED for h in hits) else 'h5 ') + ','.join(hits) if hits else ''
        print(p, len(ls), tag)
    sys.exit()
allsig = collections.defaultdict(set)
for m in MODS[1:]:
    for p, ls in P[m].items(): allsig[sig(ls)].add(m)
tot_unique = 0; seen = set()
for m in MODS[1:]:
    n = sum(len(v) for v in P[m].values())
    in_h5 = sum(len(v) for p, v in P[m].items() if sig(v) in h5)
    ported = sum(len(v) for p, v in P[m].items() if any(h in PORTED for h in h5.get(sig(v), [])))
    new = 0
    for p, v in P[m].items():
        s = sig(v)
        if s in h5 or s in seen: continue
        seen.add(s); new += len(v)
    tot_unique += new
    print(f'{m:8} {n:6} insns; same as HARRY5 {in_h5:6} (ported {ported:6}); new unique {new:6}')
print('total new unique instructions:', tot_unique)
