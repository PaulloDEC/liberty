#!/usr/bin/env python3
"""font_rip.py - build a font from text copied out of the game's menu pictures.

  python font_rip.py rip  <montage.png> <transcript.txt> <out folder>
  python font_rip.py build <out folder>            (after editing font_sheet.png)

rip: the montage is an indexed PNG of lines of text on a plain background (the game's palette
     indices kept); the transcript has the same lines (blank lines ignored).  Each line is cut
     into glyphs (connected pixels; i/j dots and the like join the glyph below them; glyphs whose
     pixels touch are split at the column that matches the transcript), each glyph is placed on
     the line's baseline, and every instance of a character is compared.  Writes:
       font_sheet.png   the font for editing: an indexed 16x8 grid of cells, character code
                        32 + col + 16 * row (space to ~); each glyph sits at the cell's left edge
                        with its baseline on the cell's baseline row.  Draw new characters into
                        empty cells the same way.  The glyph's width is its rightmost pixel.
       font_guide.png   the same, enlarged, with the character, the baseline and the cells
                        marked (for reading; not used by build)
       variants/        every character seen in more than one form: each form enlarged, with
                        how often and where it occurs
       report.txt       characters found, missing, and with variants (shape or colour)
       font.json        metrics: cell size, baseline, letter gap, space width, chosen forms
rip and build both write:
       FONT.JFT         the game's proportional-font format (HARRY1.JFT): for each character
                        code from 0, u16 width, u16 height, then the pixels (0 = transparent);
                        all glyphs the cell height, top at ascent above the baseline.
Needs Python 3 with Pillow and numpy.
"""
import json, os, struct, sys
from collections import Counter, defaultdict

import numpy as np
from PIL import Image, ImageDraw

COLS, ROWS = 16, 6            # 96 cells: codes 32..127


class Inst:
    def __init__(self, body, mask, col, g, line, top):
        self.body, self.mask, self.col, self.g, self.line, self.top = body, mask, col, g, line, top


def lines_of(ink):
    rows = ink.any(1); out = []; y = 0
    while y < len(rows):
        if rows[y]:
            s = y
            while y < len(rows) and rows[y]:
                y += 1
            out.append((s, y))
        else:
            y += 1
    return out


def components(mask):
    """8-connected components: list of (ys, xs)"""
    h, w = mask.shape; seen = np.zeros_like(mask, bool); out = []
    for y in range(h):
        for x in range(w):
            if mask[y, x] and not seen[y, x]:
                st = [(y, x)]; seen[y, x] = True; pts = []
                while st:
                    cy, cx = st.pop(); pts.append((cy, cx))
                    for dy in (-1, 0, 1):
                        for dx in (-1, 0, 1):
                            ny, nx = cy + dy, cx + dx
                            if 0 <= ny < h and 0 <= nx < w and mask[ny, nx] and not seen[ny, nx]:
                                seen[ny, nx] = True; st.append((ny, nx))
                out.append((np.array([p[0] for p in pts]), np.array([p[1] for p in pts])))
    return out


def cut_line(a, bgi, s, e, n_expected):
    """glyph boxes (x0, x1, pixel mask) of one text line, left to right"""
    sub = a[s:e]; ink = sub != bgi
    comps = components(ink)
    groups = []                       # [x0, x1, set of comp ids]
    for i, (ys, xs) in enumerate(sorted(comps, key=lambda c: c[1].min())):
        x0, x1 = xs.min(), xs.max() + 1
        small = len(xs) <= 4
        # a small piece (a dot) joins the glyph it sits over; big pieces only if they share columns
        # with a glyph's main body for most of their width (pieces of one letter)
        joined = False
        for g in groups:
            ov = min(x1, g[1]) - max(x0, g[0])
            if ov > 0 and (small or ov >= (x1 - x0) * 0.8):
                g[0] = min(g[0], x0); g[1] = max(g[1], x1); g[2].append((ys, xs)); joined = True; break
        if not joined:
            groups.append([x0, x1, [(ys, xs)]])
    groups.sort(key=lambda g: g[0])
    out = []
    for x0, x1, parts in groups:
        m = np.zeros(ink.shape, bool)
        for ys, xs in parts:
            m[ys, xs] = True
        out.append((x0, x1, m))
    return out


def split_touching(glyphs, chars, wid):
    """glyphs whose pixels touch come out as one piece.  While there are fewer pieces than
    characters, try splitting each piece at each column and keep the split that makes the piece
    widths agree best with the usual widths of the characters they line up with"""
    def score(gs):
        return sum(abs((x1 - x0) - wid[c]) for (x0, x1, m), c in zip(gs, chars) if c in wid) + \
               sum(3 for (x0, x1, m), c in zip(gs, chars) if c not in wid and (x1 - x0) > 10)
    while len(glyphs) < len(chars):
        best = None
        for i, (x0, x1, m) in enumerate(glyphs):
            for cut in range(x0 + 2, x1 - 2):
                left = m.copy(); left[:, cut:] = False
                right = m.copy(); right[:, :cut] = False
                if not left.any() or not right.any():
                    continue
                cand = glyphs[:i] + [(x0, cut, left), (cut, x1, right)] + glyphs[i + 1:]
                sc = (score(cand), m[:, cut].sum())
                if best is None or sc < best[0]:
                    best = (sc, cand)
        if best is None:
            break
        glyphs = best[1]
    return glyphs


def rip(montage, transcript, dst):
    os.makedirs(dst, exist_ok=True)
    im = Image.open(montage)
    if im.mode != 'P':
        sys.exit("the montage must be an indexed (palette) PNG, with the game's colours")
    pal = im.getpalette()
    pal = pal + [0] * (768 - len(pal))
    lumtab = np.array([0.3 * pal[i * 3] + 0.59 * pal[i * 3 + 1] + 0.11 * pal[i * 3 + 2] for i in range(256)])
    a = np.array(im); bgi = a[0, 0]
    lumtab[bgi] = 0
    text = [l.rstrip('\n') for l in open(transcript, encoding='utf-8') if l.strip()]
    lines = lines_of(a != bgi)
    if len(lines) != len(text):
        sys.exit(f"{len(lines)} text lines in the picture, {len(text)} in the transcript")

    inst = defaultdict(list)          # char -> [(shape key, colour key, glyph array, line no, top rel baseline)]
    gaps, spaces = [], []
    no_desc = set("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefhiklmnorstuvwxz0123456789")
    # pass 1: the usual width of each character, from lines that cut cleanly
    widths = defaultdict(list)
    cuts = []
    for (s, e), t in zip(lines, text):
        chars = [c for c in t if c != ' ']
        glyphs = cut_line(a, bgi, s, e, len(chars))
        cuts.append(glyphs)
        if len(glyphs) == len(chars):
            for (x0, x1, m), c in zip(glyphs, chars):
                widths[c].append(x1 - x0)
    wid = {c: Counter(v).most_common(1)[0][0] for c, v in widths.items()}
    for ln, ((s, e), t) in enumerate(zip(lines, text)):
        chars = [c for c in t if c != ' ']
        glyphs = cuts[ln]
        if len(glyphs) < len(chars):
            glyphs = split_touching(glyphs, chars, wid)
        if len(glyphs) != len(chars):
            print(f"line {ln + 1}: {len(glyphs)} glyphs for {len(chars)} characters: {t!r}  (skipped)")
            continue
        boxes = []
        for (x0, x1, m), c in zip(glyphs, chars):
            ys = np.where(m.any(1))[0]
            boxes.append((x0, x1, ys.min(), ys.max() + 1, m, c))
        bottoms = [b[3] for b in boxes if b[5] in no_desc]
        base = Counter(bottoms).most_common(1)[0][0] if bottoms else max(b[3] for b in boxes)
        # spacing: gaps between letters of a word, and the gap where the transcript has a space
        words = t.split(' '); idx = 0
        for wi, w in enumerate(words):
            for j in range(len(w)):
                if j > 0:
                    gaps.append(boxes[idx][0] - boxes[idx - 1][1])
                idx += 1
            if wi < len(words) - 1 and w and idx < len(boxes):
                spaces.append(boxes[idx][0] - boxes[idx - 1][1])
        for x0, x1, y0, y1, m, c in boxes:
            g = np.where(m[y0:y1, x0:x1], a[s + y0:s + y1, x0:x1], 0).astype(np.uint8)
            lum = lumtab[g]
            body = lum >= lum.max() * 0.6          # the letter itself; darker pixels are edge shading
            inst[c].append(Inst((g.shape, body.tobytes()), (g.shape, (g != 0).tobytes()), g.tobytes(), g, ln + 1, y0 - base))

    gap = Counter(gaps).most_common(1)[0][0] if gaps else 1
    space = Counter(spaces).most_common(1)[0][0] if spaces else 4
    # each character's form: the commonest letter shape, then its commonest edge shading and
    # colouring (from the plain white text when there is any: lines in the commonest colours)
    chosen = {}; report = []
    for c, L in sorted(inst.items()):
        bodies = Counter(i.body for i in L)
        best = bodies.most_common(1)[0][0]
        masks = Counter(i.mask for i in L if i.body == best).most_common(1)[0][0]
        col = Counter(i.col for i in L if i.mask == masks and i.body == best).most_common(1)[0][0]
        pick = next(i for i in L if i.body == best and i.mask == masks and i.col == col)
        chosen[c] = (pick.g, pick.top)
        if len(set(i.col for i in L)) > 1 or len(set(i.mask for i in L)) > 1:
            report.append((c, L, pick))
    # one colour scheme for the whole font: the colours of the commonest letter's usual form, from
    # darkest to brightest; other glyphs are mapped onto it by brightness rank (a palette swap)
    ref_c = max(inst, key=lambda c: len(inst[c]))
    ref = sorted({int(v) for v in np.unique(chosen[ref_c][0]) if v}, key=lambda v: lumtab[v])
    recoloured = []
    for c, (g, top) in list(chosen.items()):
        own = sorted({int(v) for v in np.unique(g) if v}, key=lambda v: lumtab[v])
        if set(own) <= set(ref):
            continue
        lut = np.arange(256, dtype=np.uint8)
        for k, v in enumerate(own):
            r = round(k * (len(ref) - 1) / max(1, len(own) - 1)) if len(own) > 1 else len(ref) - 1
            lut[v] = ref[r]
        chosen[c] = (lut[g], top); recoloured.append(c)
    asc = max(-t for g, t in chosen.values())
    desc = max(g.shape[0] + t for g, t in chosen.values())
    cw = max(g.shape[1] for g, t in chosen.values()) + 2
    ch = asc + desc + 2
    base_row = asc                    # baseline: the row just below the glyph bodies

    # the sheet
    sheet = np.zeros((ROWS * ch, COLS * cw), np.uint8)
    for c, (g, top) in chosen.items():
        code = ord(c) - 32
        if 0 <= code < COLS * ROWS:
            cx, cy = (code % COLS) * cw, (code // COLS) * ch
            y = cy + base_row + top
            sheet[y:y + g.shape[0], cx:cx + g.shape[1]] = g
    sim = Image.fromarray(sheet, 'P'); sim.putpalette(pal); sim.save(os.path.join(dst, 'font_sheet.png'), transparency=0)
    meta = {k: int(v) for k, v in {'cell_w': cw, 'cell_h': ch, 'baseline_row': base_row, 'ascent': asc, 'descent': desc,
            'letter_gap': int(gap), 'space_width': int(space), 'first_code': 32, 'columns': COLS, 'rows': ROWS}.items()}
    json.dump(meta, open(os.path.join(dst, 'font.json'), 'w'), indent=1)
    guide(dst, sheet, pal, meta, set(chosen))

    # variants
    vd = os.path.join(dst, 'variants'); os.makedirs(vd, exist_ok=True)
    lines_out = []
    printable = [chr(i) for i in range(33, 127)]
    have = sorted(chosen)
    missing = [c for c in printable if c not in chosen]
    lines_out.append(f"characters found ({len(have)}): {''.join(have)}")
    lines_out.append(f"missing printable ASCII ({len(missing)}): {''.join(missing)}")
    lines_out.append(f"letter gap {gap} px, space {space} px, ascent {asc}, descent {desc}")
    lines_out.append(f"colours: those of {ref_c!r} ({len(ref)} shades); recoloured to match by brightness: {''.join(sorted(recoloured))}")
    lines_out.append("")
    lines_out.append("Characters seen in more than one form.  'shape' = the letter itself differs; 'edge' = same")
    lines_out.append("letter, different dark edge pixels; 'colour' = same pixels, other colours (a palette swap).")
    lines_out.append("Pictures in variants/: one per different set of pixels, numbered as below.")
    nshape = 0
    for c, L, pick in report:
        bodies = list(dict.fromkeys(i.body for i in L))
        masks = list(dict.fromkeys(i.mask for i in L))
        kinds = []
        if len(bodies) > 1: kinds.append(f"{len(bodies)} shapes"); nshape += 1
        if len(masks) > len(bodies): kinds.append("edge variants")
        if len(set(i.col for i in L)) > len(masks): kinds.append("colour variants")
        lines_out.append(f"  {c!r} ({len(L)}x): {', '.join(kinds)}")
        for k, mk in enumerate(masks):
            M = [i for i in L if i.mask == mk]
            bi = bodies.index(M[0].body) + 1
            used = '  <- used' if mk == pick.mask else ''
            lines_out.append(f"      {k + 1}: shape {bi}, {len(M)}x, lines {sorted(set(i.line for i in M))}, "
                             f"{len(set(i.col for i in M))} colouring(s){used}")
        z = 8; pad = 4
        gs = [next(i.g for i in L if i.mask == mk) for mk in masks]
        W = sum(g.shape[1] * z + pad * 2 for g in gs); H = max(g.shape[0] for g in gs) * z + 20
        img = Image.new('RGB', (max(W, 60), H), (40, 40, 40)); d = ImageDraw.Draw(img); x = 0
        for k, g in enumerate(gs):
            gi = Image.fromarray(g, 'P'); gi.putpalette(pal)
            rgb = gi.convert('RGB').resize((g.shape[1] * z, g.shape[0] * z), Image.NEAREST)
            img.paste(rgb, (x + pad, 16)); d.text((x + pad, 2), str(k + 1), fill=(255, 255, 0)); x += g.shape[1] * z + pad * 2
        img.save(os.path.join(vd, f"{ord(c):03d}_{c if c.isalnum() else 'sym'}{'_upper' if c.isupper() else ''}.png"))
    lines_out.append(f"{nshape} characters have more than one letter shape.")
    open(os.path.join(dst, 'report.txt'), 'w', encoding='utf-8').write('\n'.join(lines_out) + '\n')
    print('\n'.join(lines_out))
    write_jft(dst, sheet, meta)


def guide(dst, sheet, pal, meta, have):
    z = 6; cw, ch = meta['cell_w'], meta['cell_h']
    si = Image.fromarray(sheet, 'P'); si.putpalette(pal)
    rgb = si.convert('RGB').resize((sheet.shape[1] * z, sheet.shape[0] * z), Image.NEAREST)
    d = ImageDraw.Draw(rgb)
    for r in range(ROWS):
        for c in range(COLS):
            x, y = c * cw * z, r * ch * z
            code = 32 + c + r * COLS
            d.rectangle([x, y, x + cw * z - 1, y + ch * z - 1], outline=(70, 70, 90))
            d.line([x, y + meta['baseline_row'] * z, x + cw * z - 1, y + meta['baseline_row'] * z], fill=(120, 40, 40))
            label = 'sp' if code == 32 else chr(code) if code < 127 else ''
            d.text((x + 2, y + 1), label, fill=(80, 200, 80) if chr(code) in have else (230, 80, 80))
    rgb.save(os.path.join(dst, 'font_guide.png'))


def glyphs_from_sheet(sheet, meta):
    cw, ch = meta['cell_w'], meta['cell_h']; out = {}
    for code in range(meta['first_code'], meta['first_code'] + meta['columns'] * meta['rows']):
        k = code - meta['first_code']
        cell = sheet[(k // meta['columns']) * ch:(k // meta['columns'] + 1) * ch, (k % meta['columns']) * cw:(k % meta['columns'] + 1) * cw]
        cols = np.where(cell.any(0))[0]
        if len(cols):
            out[code] = cell[:, :cols.max() + 1]
    return out


def write_jft(dst, sheet, meta):
    """FONT.JFT: codes 0..127; a glyph's pixels are the cell rows from the top (height = cell);
    space and empty codes are blank, space_width wide (the game adds 1 px after each glyph)"""
    g = glyphs_from_sheet(sheet, meta); ch = meta['cell_h']
    with open(os.path.join(dst, 'FONT.JFT'), 'wb') as f:
        for code in range(128):
            if code in g:
                a = g[code]; f.write(struct.pack('<HH', a.shape[1], ch) + a.astype(np.uint8).tobytes())
            else:
                w = max(1, meta["space_width"] - 2)   # (the glyph before and the space each add 1)
                f.write(struct.pack('<HH', w, ch) + bytes(w * ch))
    print('FONT.JFT:', len(g), 'glyphs')


def build(dst):
    meta = json.load(open(os.path.join(dst, 'font.json')))
    im = Image.open(os.path.join(dst, 'font_sheet.png'))
    if im.mode != 'P':
        sys.exit("font_sheet.png must stay an indexed (palette) PNG")
    sheet = np.array(im)
    write_jft(dst, sheet, meta)
    guide(dst, sheet, im.getpalette(), meta, {chr(c) for c in glyphs_from_sheet(sheet, meta)})


if __name__ == '__main__':
    if len(sys.argv) == 5 and sys.argv[1] == 'rip':
        rip(sys.argv[2], sys.argv[3], sys.argv[4])
    elif len(sys.argv) == 3 and sys.argv[1] == 'build':
        build(sys.argv[2])
    else:
        sys.exit(__doc__)
