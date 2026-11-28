#!/usr/bin/env python3
"""liberty_assets.py - turn Liberty's new art (PNG) into the files Liberty reads.

  python liberty_assets.py <art folder> <game folder>

Reads from the art folder (any that are present):
  font_sheet.png + font.json   the menu font (as made by font_rip.py; indexed PNG, 16 x 6 cells
                               from ' ', glyphs at the cell's left on its baseline)
  main_menu.png                the main menu picture without its text, 320x200, indexed with
                               the menu's palette (INFOCOM.PCX)
  main_menu_wide.png           the same widened for widescreen (any width up to 640, the 320-wide
                               picture in the middle)
and writes into <game folder>/liberty/:
  menufont.jft   the font: for codes 0..127, u16 width, u16 height, then the pixels as shade
                 levels: 0 none, 1 the brightest colour of the glyph, 2 the next, ... (the game
                 picks the colours when it draws, so one font serves white, yellow, ...)
  mainmenu.pcx, mainmenw.pcx   the pictures as 8-bit PCX (their own palette is kept but Liberty
                 uses the menu's)
Needs Python 3 with Pillow and numpy.
"""
import json, os, struct, sys

import numpy as np
from PIL import Image


def write_pcx(path, im):
    a = np.array(im); h, w = a.shape; bpl = w + (w & 1)
    hdr = struct.pack('<BBBBHHHHHH48sBBHH58s', 10, 5, 1, 8, 0, 0, w - 1, h - 1, 320, 200, bytes(48), 0, 1, bpl, 1, bytes(58))
    out = bytearray(hdr)
    for y in range(h):
        row = list(a[y]) + ([0] if bpl > w else [])
        x = 0
        while x < bpl:
            v = row[x]; n = 1
            while x + n < bpl and row[x + n] == v and n < 63:
                n += 1
            if n > 1 or v >= 0xC0:
                out += bytes([0xC0 | n, v])
            else:
                out.append(v)
            x += n
    pal = (im.getpalette() or [])[:768]
    out += bytes([12]) + bytes(pal + [0] * (768 - len(pal)))
    open(path, 'wb').write(out)


def font(src, dst):
    meta = json.load(open(os.path.join(src, 'font.json')))
    im = Image.open(os.path.join(src, 'font_sheet.png'))
    if im.mode != 'P':
        sys.exit('font_sheet.png must be an indexed (palette) PNG')
    pal = im.getpalette(); sheet = np.array(im)
    lum = lambda v: 0.3 * pal[v * 3] + 0.59 * pal[v * 3 + 1] + 0.11 * pal[v * 3 + 2]
    used = sorted({int(v) for v in np.unique(sheet) if v}, key=lum, reverse=True)
    level = np.zeros(256, np.uint8)
    for k, v in enumerate(used):
        level[v] = k + 1
    cw, ch, cols = meta['cell_w'], meta['cell_h'], meta['columns']
    out = bytearray(); n = 0
    for code in range(128):
        k = code - meta['first_code']
        cell = None
        if 0 <= k < cols * meta['rows']:
            cell = sheet[(k // cols) * ch:(k // cols + 1) * ch, (k % cols) * cw:(k % cols + 1) * cw]
            xs = np.where(cell.any(0))[0]
            cell = level[cell[:, :xs.max() + 1]] if len(xs) else None
        if cell is None:
            w = max(1, meta['space_width'] - 2)
            out += struct.pack('<HH', w, ch) + bytes(w * ch)
        else:
            out += struct.pack('<HH', cell.shape[1], ch) + cell.astype(np.uint8).tobytes(); n += 1
    open(os.path.join(dst, 'menufont.jft'), 'wb').write(out)
    print(f'menufont.jft: {n} glyphs, {len(used)} shades, height {ch}, baseline row {meta["baseline_row"]}')


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, game = sys.argv[1:]
    dst = os.path.join(game, 'liberty'); os.makedirs(dst, exist_ok=True)
    if os.path.exists(os.path.join(src, 'font_sheet.png')):
        font(src, dst)
    for name, out, wmax in (('main_menu.png', 'mainmenu.pcx', 320), ('main_menu_wide.png', 'mainmenw.pcx', 640)):
        p = os.path.join(src, name)
        if os.path.exists(p):
            im = Image.open(p)
            if im.mode != 'P' or im.size[1] != 200 or im.size[0] > wmax:
                sys.exit(f'{name}: must be an indexed PNG, 200 high, at most {wmax} wide')
            write_pcx(os.path.join(dst, out), im); print(out, im.size)


if __name__ == '__main__':
    main()
