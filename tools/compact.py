"""Compact listing of procs: no bytes, DS names substituted, 'ptr' noise removed.
usage: compact.py LISTING ds_names.txt proc [proc...]"""
import sys, re
lines = open(sys.argv[1]).read().split('\n')
names = {}
for ln in open(sys.argv[2]):
    ln = ln.split('#')[0].split()
    if len(ln) >= 2: names[int(ln[0], 16)] = ln[1]
idx = {l.split(':')[0]: k for k, l in enumerate(lines) if l and not l.startswith(' ') and not l.startswith(';')}
def dsname(m):
    v = int(m.group(1), 16)
    if v in names: return '[' + names[v] + ']'
    # field inside a named array/record? find nearest lower name within 0x80
    lo = max([k for k in names if k <= v and v - k < 0x80] or [None], key=lambda k: k if k is not None else -1)
    if lo is not None and lo != v: return f'[{names[lo]}+{v-lo:#x}]'
    return m.group(0)
def simp(s):
    s = s.replace('word ptr ', 'w').replace('byte ptr ', 'b').replace('dword ptr ', 'd').replace('   ; RELOC', '')
    s = re.sub(r'(?<=[ ,w b d])\[(0x[0-9a-f]+)\]', dsname, s)
    s = re.sub(r'\[di \+ (0x[0-9a-f]+)\]', lambda m: '[di+' + (names.get(int(m.group(1),16)) or m.group(1)) + ']', s)
    return s
for nm in sys.argv[3:]:
    k = idx[nm]; print(lines[k].split(';')[0] + ' ;' + lines[k].split(';')[1] if ';' in lines[k] else lines[k])
    for l in lines[k+1:]:
        if l and not l.startswith(' '): break
        if not l.strip() or '--- gap' in l: continue
        if l.startswith('  .'): print(l.strip()); continue
        parts = l.split(None, 2)
        if len(parts) < 3: continue
        addr, rest = parts[0], parts[2]
        print('  ' + simp(rest.strip()))
    print()
