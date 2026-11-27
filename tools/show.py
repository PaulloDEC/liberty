import sys
lines = open(sys.argv[1]).read().split('\n')
idx = {l.split(':')[0]: k for k, l in enumerate(lines) if l and not l.startswith(' ') and not l.startswith(';')}
for nm in sys.argv[2:]:
    n = 400
    if '+' in nm: nm, n = nm.split('+'); n = int(n)
    k = idx[nm]; out = [lines[k]]
    for l in lines[k+1:k+n]:
        if l and not l.startswith(' '): break
        if l: out.append(l)
    print('\n'.join(out)); print()
