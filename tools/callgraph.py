"""Print per-proc size and callees, from an hhdis listing."""
import sys, re, collections
lines = open(sys.argv[1]).read().split('\n')
procs = collections.OrderedDict(); cur = None
for l in lines:
    m = re.match(r'^(\S+):\s+; callers=(\d+)', l)
    if m: cur = m.group(1); procs[cur] = {'n': 0, 'callees': [], 'callers': int(m.group(2)), 'strs': [], 'ds': set()}; continue
    if cur and l.startswith('  ') and ':' in l[:8]:
        procs[cur]['n'] += 1
        m = re.search(r'\b(l?call)\s+(\S+)', l)
        if m and m.group(2) not in procs[cur]['callees']: procs[cur]['callees'].append(m.group(2))
        m = re.search(r'; "(.*)"', l)
        if m: procs[cur]['strs'].append(m.group(1))
        for d in re.findall(r'(?<![\w+-] )\[(0x[0-9a-f]+)\]', l): procs[cur]['ds'].add(d)
def pr(name, depth, seen, maxd):
    p = procs.get(name)
    if p is None: print('  '*depth + name); return
    tag = ' ...' if name in seen else ''
    sub = [c for c in p['callees'] if not c.startswith('SYS_') and not c.startswith('s16d2') and not c.startswith('s1667')]
    print('  '*depth + f'{name} [{p["n"]}]' + (f' {p["strs"][:3]}' if p['strs'] else '') + tag)
    if name in seen or depth >= maxd: return
    seen.add(name)
    for c in sub: pr(c, depth+1, seen, maxd)
if __name__ == '__main__':
    pr(sys.argv[2], 0, set(), int(sys.argv[3]) if len(sys.argv) > 3 else 6)
