"""fe_dump.py DIR I [J]: side-by-side PNG of the original's and the port's state I (and J) dumped by
t_fe.py with TS_DUMP=DIR, plus a list of differing pixels / DAC entries."""
import sys, os
from PIL import Image
d = sys.argv[1]
def img(p):
    b = open(p, 'rb').read(); v, dac = b[:64000], b[64000:64768]
    pal = [min(255, c * 4 + c // 16) for c in dac]
    im = Image.frombytes('P', (320, 200), v); im.putpalette(pal); return im.convert('RGB'), b
for i in map(int, sys.argv[2:]):
    a, ra = img(os.path.join(d, f'orig_{i:04d}.bin')); b, rb = img(os.path.join(d, f'port_{i:04d}.bin'))
    w = Image.new('RGB', (650, 200)); w.paste(a, (0, 0)); w.paste(b, (330, 0)); w.save(os.path.join(d, f'cmp_{i:04d}.png'))
    dv = [k for k in range(64000) if ra[k] != rb[k]]; dp = [k // 3 for k in range(64000, 64768) if ra[k] != rb[k]]
    print(i, 'vram diffs', len(dv), [(k % 320, k // 320, ra[k], rb[k]) for k in dv[:8]], 'dac entries', sorted(set(dp))[:16])
