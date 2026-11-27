"""Leaf-first ordering of procs in given segments, with instruction counts."""
import sys, re, collections
sys.setrecursionlimit(10000)
lines = open(sys.argv[1]).read().split('\n'); segs = sys.argv[2].split(',')
procs = collections.OrderedDict(); cur = None
for l in lines:
    m = re.match(r'^(\S+):\s+; callers=(\d+)', l)
    if m: cur = m.group(1); procs[cur] = [0, []]; continue
    if cur and l.startswith('  ') and ':' in l[:8]:
        procs[cur][0] += 1
        m = re.search(r'\b(l?call)\s+(s[0-9a-f]{4}_[0-9a-f]{4})', l)
        if m and m.group(2) not in procs[cur][1]: procs[cur][1].append(m.group(2))
mine = [p for p in procs if p[1:5] in segs]
done, out = set(), []
def visit(p, stack):
    if p in done or p in stack: return
    stack.add(p)
    for c in procs[p][1]:
        if c in procs and c[1:5] in segs: visit(c, stack)
    stack.discard(p); done.add(p); out.append(p)
for p in mine: visit(p, set())
tot = 0
for p in out:
    tot += procs[p][0]
    ext = [c for c in procs[p][1] if c[1:5] not in segs]
    print(f'{p} {procs[p][0]:4d} cum={tot:6d} ext={" ".join(ext)}')
