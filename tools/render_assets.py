import sys, os, glob
sys.path.insert(0, os.path.dirname(__file__))
from hhfmt import *
from PIL import Image
src, dst = sys.argv[1], sys.argv[2]; os.makedirs(dst, exist_ok=True)
def img(w, h, pix, pal8):
    im = Image.frombytes('P', (w, h), pix); im.putpalette(pal8); return im
maps = {os.path.basename(f): gmf(open(f,'rb').read()) for f in sorted(glob.glob(f'{src}/MAPS/*.GMF'))}
for k, g in maps.items():
    print(k, 'size', g['w'], g['h'], 'start', g['startx'], g['starty'], 'flags', g['flags'], 'sprites', len(g['sprites']),
          'unk0', g['unk0'], g['unk1'], 'unk10', g['unk10'].hex(), 'tail', len(g['tail']), 'tf', sorted(set(g['tileflags'])))
pal1 = pal6to8(maps['M1Z1.GMF']['pal'])
# PCX
for f in sorted(glob.glob(f'{src}/*/*.PC[XC]')):
    d = open(f,'rb').read()
    try:
        w, h, pix, pal, end = pcx(d)
        img(w, h, pix, pal if pal else pal1).save(f'{dst}/{os.path.basename(f)}.png')
    except Exception as e: print('PCX fail', f, e)
# CHR tilesets with mission palette
for m in range(1, 5):
    t = chr_tiles(open(f'{src}/HARRY/MISSION{m}.CHR','rb').read())
    pal = pal6to8(maps[f'M{m}Z1.GMF']['pal'])
    sheet = Image.new('P', (16*16, 16*16)); sheet.putpalette(pal)
    for i, tile in enumerate(t): sheet.paste(img(16, 16, tile, pal), ((i%16)*16, (i//16)*16))
    sheet.save(f'{dst}/MISSION{m}_tiles.png')
    for z in range(1, 6):
        g = maps[f'M{m}Z{z}.GMF']; pal = pal6to8(g['pal'])
        for layer in ('bg', 'fg'):
            im = Image.new('P', (g['w']*16, g['h']*16)); im.putpalette(pal)
            for y in range(g['h']):
                for x in range(g['w']):
                    ti = g[layer][y*g['w']+x]
                    if ti < len(t): im.paste(img(16,16,t[ti],pal), (x*16, y*16))
            im.save(f'{dst}/M{m}Z{z}_{layer}.png')
# HSB sprites contact sheet
sp, end = hsb(open(f'{src}/../../orig/HARRY.HSB','rb').read())
print('HSB', len(sp), 'end', end)
hdrs = {}
x = y = rowh = 0; sheet = Image.new('P', (1024, 2400)); sheet.putpalette(pal1)
for i, (hd, w, h, pix) in enumerate(sp):
    hdrs[hd] = hdrs.get(hd, 0) + 1
    if w == 0 or h == 0: continue
    if x + w > 1024: x = 0; y += rowh + 2; rowh = 0
    sheet.paste(img(w, h, pix, pal1), (x, y)); x += w + 2; rowh = max(rowh, h)
sheet.crop((0, 0, 1024, y + rowh)).save(f'{dst}/HSB_sheet.png')
print('HSB header values', sorted(hdrs.items())[:20], len(hdrs))
for f in sorted(glob.glob(f'{src}/*/*.ICO')) + sorted(glob.glob(f'{src}/*/*.BBK')):
    d = open(f,'rb').read(); fr, end = ico(d)
    print(os.path.basename(f), len(d), 'ICO frames', len(fr), 'end', end, [(w,h) for w,h,_ in fr[:8]])
