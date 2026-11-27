"""Print ported-instruction coverage of HARRY5 and the largest unported procedures."""
import re, collections, os, sys
here = os.path.dirname(os.path.abspath(__file__))
asm = open(os.path.join(here, '..', '..', 'work', 'asm', 'HARRY5.asm')).read().split('\n')
names = set(open(os.path.join(here, 'ported.txt')).read().split())
cnt = collections.Counter(); callers = {}; cur = None
for l in asm:
    m = re.match(r'^(s[0-9a-f]{4}_[0-9a-f]{4}):\s*;?\s*(.*)', l)
    if m: cur = m.group(1); callers[cur] = m.group(2)[:70]; continue
    if re.match(r'^  [0-9a-f]{4}: ', l): cnt[cur] += 1
tot = sum(cnt.values()); cov = sum(n for p, n in cnt.items() if p in names)
print(f'HARRY5: {cov}/{tot} instructions ported ({100*cov/tot:.1f}%)')
seg = collections.Counter()
for p, n in cnt.items():
    if p not in names: seg[p[:5]] += n
print('unported by segment:', dict(seg.most_common()))
k = int(sys.argv[1]) if len(sys.argv) > 1 else 0
for p, n in sorted(cnt.items(), key=lambda x: -x[1])[:10**6]:
    if k and p not in names and (len(sys.argv) < 3 or p.startswith(sys.argv[2])):
        print(p, n, callers[p]); k -= 1
