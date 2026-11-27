"""xmap.py MOD [REF...]: for each proc of MOD outside segment 0000, the procs with the same
normalised signature in the reference modules (default HARRY5 HARRY13 HARRY1)."""
import sys
sys.argv, args = sys.argv[:1], sys.argv[1:]
import procmatch as PM
mod = args[0]; refs = args[1:] or ['HARRY5', 'HARRY13', 'HARRY1']
idx = {}
for r in refs:
    for p, ls in PM.P[r].items(): idx.setdefault(PM.sig(ls), []).append(f'{r[5:] or r}:{p}')
for p, ls in PM.P[mod].items():
    if p.startswith('s0000_'): continue
    hits = idx.get(PM.sig(ls), [])
    print(f'{p} {len(ls):4d}  ' + ' '.join(hits[:4]) + ('  PORTED' if any(h.split(':')[1] in PM.PORTED for h in hits if h.startswith('5:')) else ''))
