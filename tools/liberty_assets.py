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
  the branding pictures (indexed, 320x200, each with its own palette), <b> = carnage | halloween:
    title_screen_<b>.png, unknown_logo_only_<b>.png,       the four pictures that name the game
    difficulty_screen_<b>_original.png,                    (ALIEN-6, ALIEN-8, DL and CONFIG2.PCX)
    config_screen_<b>_original.png
    difficulty_screen_<b>_blanked.png,                     the difficulty and set-up screens
    config_screen_<b>_blanked.png                          without their words (new menus)
and writes into <game folder>/liberty/:
  menufont.jft   the font: for codes 0..127, u16 width, u16 height, then the pixels as shade
                 levels: 0 none, 1 the brightest colour of the glyph, 2 the next, ... (the game
                 picks the colours when it draws, so one font serves white, yellow, ...)
  mainmenu.pcx, mainmenw.pcx   the pictures as 8-bit PCX (their own palette is kept but Liberty
                 uses the menu's)
  <b>/alien-6.pcx, <b>/alien-8.pcx, <b>/dl.pcx, <b>/config2.pcx   a brand's own pictures, used in
                 place of the game's when that branding is chosen (the game's are Alien Carnage)
  <b>/dl_blank.pcx, <b>/config_blank.pcx   the wordless screens for the new menus

The widescreen package (names as extract_art.py gives the game's pictures, <BANK>_<NAME>):
  HARRY_HARRY1.JFT_updated.png    the game's own font sheet (extract_art.py's layout), edited ->
                                  menufont.jft (the layout is read from the game's HARRY1.JFT, a
                                  glyph may grow into the gaps round it)
  <BANK>_<NAME>_wide.png          a full-screen picture widened (any width up to 640, the
  <BANK>_<NAME>_wide_original.png   320-wide original in the middle) -> wide/<name>.pcx;
  <BANK>_<NAME>_wide_blanked.png    _blanked (words removed, for real text) -> wide/<name>_blank.pcx
  <BANK>_<NAME>_alpha.png         a picture with see-through parts (RGBA) -> over/<name>.pcx: the
                                  see-through colour number is in the PCX header's byte 64
  carnage/, halloween/            the brand files: .pcx copied, <name>_wide.png -> <name>_wide.pcx
  mainmenu.pcx, mainmenw.pcx      copied
  Colours are matched to the original picture's palette (its colour numbers kept where the
  pixel is unchanged, so palette effects still work); a colour not in it takes the nearest.
These need the game folder (the original pictures and font come from its data banks).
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


# ---- the widescreen package ----
def _bank(game, cache={}):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import extract_art as ea
    if not cache:
        for f in os.listdir(game):
            if f.upper().endswith('.-0'):
                try:
                    b = ea.read_bank(os.path.join(game, f))
                except Exception:
                    b = None
                if b:
                    cache[f.upper().split('.')[0]] = {k: (v[-1] if isinstance(v, tuple) else v) for k, v in b.items()}
    return ea, cache


def _original(game, bank, name):
    ea, banks = _bank(game)
    d = banks.get(bank, {}).get(name)
    if d is None:
        return None, None
    w, h, pix, pal = ea.pcx(d)
    return np.frombuffer(bytes(pix), np.uint8).reshape(h, w), np.array(list(pal)[:768], int).reshape(-1, 3)


def _match(rgb, pal, orig=None, x0=0, y0=0):
    """colour numbers for an RGB picture: the original's where the pixel is unchanged, else the
    number the original uses most for that colour, else the nearest palette colour"""
    h, w = rgb.shape[:2]
    out = np.zeros((h, w), np.uint8)
    best = {}
    if orig is not None:
        cnt = {}
        for i, n in zip(*np.unique(orig, return_counts=True)):
            c = tuple(pal[i]); cnt.setdefault(c, []).append((n, i))
        best = {c: max(v)[1] for c, v in cnt.items()}
    for i in range(len(pal) - 1, -1, -1):
        best.setdefault(tuple(pal[i]), i)
    snapped = 0
    flat = rgb.reshape(-1, 3); idx = out.reshape(-1)
    cols, inv = np.unique(flat, axis=0, return_inverse=True)
    for k, c in enumerate(cols):
        t = tuple(int(v) for v in c)
        d = np.abs(pal - c).max(1)
        if t in best:
            v = best[t]
        elif d.min() <= 4:                      # the same colour, give or take the 6-bit rounding
            v = best[tuple(pal[int(np.argmin(d))])]
        else:
            v = int(np.argmin(((pal - c) ** 2).sum(1))); snapped += int((inv == k).sum())
        idx[inv.reshape(-1) == k] = v
    if orig is not None:
        oh, ow = orig.shape
        sub = rgb[y0:y0 + oh, x0:x0 + ow]
        same = np.abs(sub - pal[orig]).max(-1) <= 4
        out[y0:y0 + oh, x0:x0 + ow][same] = orig[same]
    return out, snapped


def _save_indexed(path, idx, pal, key=None):
    im = Image.fromarray(idx, 'P'); im.putpalette([int(v) for v in pal.reshape(-1)][:768])
    write_pcx(path, im)
    if key is not None:
        d = bytearray(open(path, 'rb').read()); d[64] = key; open(path, 'wb').write(d)


def package(src, game, dst):
    import glob, re, shutil
    for f in sorted(glob.glob(os.path.join(src, '*.png'))):
        base = os.path.basename(f)
        m = re.match(r'^([A-Z]+)_(.+?)(_wide_original|_wide_blanked|_wide|_alpha|_updated)\.png$', base)
        if not m:
            continue
        bank, name, kind = m.groups()
        if kind == '_updated' and name.upper().endswith('.JFT'):
            game_font(f, game, bank, name, dst); continue
        orig, pal = _original(game, bank, name)
        if orig is None:
            print(f'{base}: {bank}.-0 has no {name}; skipped'); continue
        im = Image.open(f)
        stem = name.lower()[:-4] if name.lower().endswith(('.pcx', '.pcc')) else name.lower()
        if kind == '_alpha':
            a = np.array(im.convert('RGBA')); rgb = a[..., :3].astype(int); opaque = a[..., 3] >= 128
            idx, snapped = _match(rgb, pal, orig if orig.shape == opaque.shape else None)
            used = set(np.unique(idx[opaque]).tolist())
            key = next(k for k in range(255, -1, -1) if k not in used)
            idx[~opaque] = key
            os.makedirs(os.path.join(dst, 'over'), exist_ok=True)
            _save_indexed(os.path.join(dst, 'over', stem + '.pcx'), idx, pal, key)
            print(f'over/{stem}.pcx {im.size} see-through {key}' + (f', {snapped} pixels snapped' if snapped else ''))
            continue
        rgb = np.array(im.convert('RGB')).astype(int)
        W, H = im.size
        if H != 200 or W > 640 or W < 320:
            sys.exit(f'{base}: must be 200 high and 320..640 wide')
        idx, snapped = _match(rgb, pal, orig, (W - 320) // 2, 0)
        os.makedirs(os.path.join(dst, 'wide'), exist_ok=True)
        out = stem + ('_blank' if kind == '_wide_blanked' else '') + '.pcx'
        _save_indexed(os.path.join(dst, 'wide', out), idx, pal)
        print(f'wide/{out} {im.size}' + (f', {snapped} pixels snapped to the nearest colour' if snapped else ''))
    for b in ('carnage', 'halloween'):
        d = os.path.join(src, b)
        if not os.path.isdir(d):
            continue
        os.makedirs(os.path.join(dst, b), exist_ok=True)
        for f in sorted(os.listdir(d)):
            p = os.path.join(d, f)
            if f.lower().endswith('.pcx'):
                shutil.copyfile(p, os.path.join(dst, b, f.lower()))
            elif f.lower().endswith('_wide.png'):
                stem = f.lower()[:-9]
                op = os.path.join(d, stem + '.pcx')
                if not os.path.exists(op):
                    op = os.path.join(dst, b, stem + '.pcx')
                if not os.path.exists(op):
                    print(f'{b}/{f}: no {stem}.pcx beside it; skipped'); continue
                o = Image.open(op); orig = np.array(o); pal = np.array(o.getpalette()[:768], int).reshape(-1, 3)
                im = Image.open(p); rgb = np.array(im.convert('RGB')).astype(int)
                idx, snapped = _match(rgb, pal, orig, (im.size[0] - 320) // 2, 0)
                _save_indexed(os.path.join(dst, b, stem + '_wide.pcx'), idx, pal)
                print(f'{b}/{stem}_wide.pcx {im.size}' + (f', {snapped} snapped' if snapped else ''))
    for f in ('mainmenu.pcx', 'mainmenw.pcx'):
        if os.path.exists(os.path.join(src, f)):
            shutil.copyfile(os.path.join(src, f), os.path.join(dst, f))


def game_font(path, game, bank, name, dst):
    """the game's font sheet as extract_art.py lays it out (640 wide, 2 pixel gaps), edited:
    each glyph is read from its own box and whatever touches it in the gaps round it"""
    ea, banks = _bank(game)
    d = banks.get(bank, {}).get(name)
    if d is None:
        sys.exit(f'{os.path.basename(path)}: {bank}.-0 has no {name}')
    g = ea.wh_list(d)
    sheet = np.array(Image.open(path))
    shade = {0: 0, 244: 0, 254: 1, 214: 1, 253: 2, 6: 2}     # 214 / 6: an editor's renumbering
    odd = set(np.unique(sheet).tolist()) - set(shade)
    if odd:
        sys.exit(f'{os.path.basename(path)}: unexpected colour numbers {sorted(odd)}')
    lv = np.vectorize(shade.get)(sheet).astype(np.uint8)
    spots, x, y, rowh, rows = [], 0, 0, 0, []
    for w, h, _ in g:
        if x + w > 640:
            rows.append((y, rowh)); x = 0; y += rowh + 2; rowh = 0
        spots.append((x, y, w, h)); x += w + 2; rowh = max(rowh, h)
    rows.append((y, rowh))
    rowh_of = {ry: rh for ry, rh in rows}
    owner = np.full(lv.shape, -1, int)                          # each glyph's own box
    for c, (sx, sy, w, h) in enumerate(spots):
        owner[sy:sy + h, sx:sx + w] = c
    claimed = owner.copy()
    # grow each glyph into the gaps: free lit pixels joined to it (8-neighbours), within its row
    changed = True
    while changed:
        changed = False
        ys, xs = np.where((lv > 0) & (claimed < 0))
        for py, px in zip(ys, xs):
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    qy, qx = py + dy, px + dx
                    if 0 <= qy < lv.shape[0] and 0 <= qx < lv.shape[1] and claimed[qy, qx] >= 0 and lv[qy, qx] > 0:
                        claimed[py, px] = claimed[qy, qx]; changed = True; break
                if claimed[py, px] >= 0:
                    break
    stray = int(((lv > 0) & (claimed < 0)).sum())
    out = bytearray()
    for c, (sx, sy, w, h) in enumerate(spots):
        ys, xs = np.where((claimed == c) & (lv > 0))
        x0 = min([sx] + list(xs)); x1 = max([sx + w - 1] + list(xs))
        y1 = max([sy + h - 1] + list(ys))
        y1 = min(y1, sy + rowh_of[sy] - 1)
        gw, gh = (x1 - x0 + 1, y1 - sy + 1) if w and h or len(xs) else (w, h)
        pix = np.zeros((gh, gw), np.uint8)
        if gw and gh:
            sel = claimed[sy:sy + gh, x0:x0 + gw] == c
            pix[sel] = lv[sy:sy + gh, x0:x0 + gw][sel]
        if (gw, gh) != (w, h):
            print(f'  glyph {c} {chr(c)!r}: {w}x{h} -> {gw}x{gh}')
        out += struct.pack('<HH', gw, gh) + pix.tobytes()
    open(os.path.join(dst, 'menufont.jft'), 'wb').write(out)
    print(f'menufont.jft: {len(spots)} glyphs from {os.path.basename(path)}' + (f' ({stray} lit pixels belong to no glyph)' if stray else ''))


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, game = sys.argv[1:]
    dst = os.path.join(game, 'liberty'); os.makedirs(dst, exist_ok=True)
    if os.path.exists(os.path.join(src, 'font_sheet.png')):
        font(src, dst)
    package(src, game, dst)
    for name, out, wmax in (('main_menu.png', 'mainmenu.pcx', 320), ('main_menu_wide.png', 'mainmenw.pcx', 640)):
        p = os.path.join(src, name)
        if os.path.exists(p):
            im = Image.open(p)
            if im.mode != 'P' or im.size[1] != 200 or im.size[0] > wmax:
                sys.exit(f'{name}: must be an indexed PNG, 200 high, at most {wmax} wide')
            write_pcx(os.path.join(dst, out), im); print(out, im.size)
    for b in ('carnage', 'halloween'):
        for name, out in (('title_screen_%s.png', 'alien-6.pcx'), ('unknown_logo_only_%s.png', 'alien-8.pcx'),
                          ('difficulty_screen_%s_original.png', 'dl.pcx'), ('config_screen_%s_original.png', 'config2.pcx'),
                          ('difficulty_screen_%s_blanked.png', 'dl_blank.pcx'), ('config_screen_%s_blanked.png', 'config_blank.pcx')):
            p = os.path.join(src, name % b)
            if not os.path.exists(p):
                continue
            im = Image.open(p)
            if im.mode != 'P' or im.size != (320, 200):
                sys.exit(f'{name % b}: must be an indexed PNG, 320x200')
            os.makedirs(os.path.join(dst, b), exist_ok=True)
            write_pcx(os.path.join(dst, b, out), im); print(f'{b}/{out}')


if __name__ == '__main__':
    main()
