#!/usr/bin/env python3
"""extract_art.py - export the art of Halloween Harry / Alien Carnage to PNG.

Usage:
    python extract_art.py <game folder> <output folder> [--raw] [--sprite-palettes]

Needs Python 3.8+ and Pillow (pip install pillow).  Reads the game's own files (the .-0 banks,
HARRY.HSB, ALIEN.ICO); writes nothing into the game folder.

Output (PNG files are 8-bit indexed with the game's palette, so palette indices are kept for
editing; index 0 is transparent where the game treats it as transparent):
    palettes/    each level's palette (.png swatch and JASC .pal)
    screens/     full-screen and other pictures (.PCX / .PCC / ADVERT.n), with their own palettes
    tiles/       the 16x16 tile set of each mission: a sheet and one file per tile
    maps/        every level drawn whole: back layer, front layer (transparent), both together,
                 and both together with the actors placed at their start positions
    sprites/     every frame of HARRY.HSB (transparent), numbered as the game numbers them
                 (decimal and hex), with a contact sheet; drawn with mission 1's palette, or with
                 each mission's palette given --sprite-palettes
    icons/       ALIEN.ICO and the .ICO / .BBK icon sets in the banks
    fonts/       the 8x8 HUD font and the big proportional font, as sheets
    animations/  the .ROB animations (mission ends, intro), frame by frame
    raw/         (--raw) every file unpacked from the banks, as is
Notes:
  * Levels whose back layer scrolls at a quarter speed (parallax) are drawn here unscrolled.
  * In the game the front layer skips tiles FDh-FFh; they are left out here too.
"""
import os, struct, sys

try:
    from PIL import Image
except ImportError:
    sys.exit("This script needs Pillow:  pip install pillow")


# ---------------------------------------------------------------- PKWARE DCL "explode"
class _Huff:
    def __init__(self, rep):
        length = []
        for b in rep:
            length += [b & 15] * ((b >> 4) + 1)
        self.count = [0] * 14
        for l in length:
            self.count[l] += 1
        offs = [0] * 14
        for l in range(1, 13):
            offs[l + 1] = offs[l] + self.count[l]
        self.symbol = [0] * len(length)
        for s, l in enumerate(length):
            if l:
                self.symbol[offs[l]] = s
                offs[l] += 1

_LIT = _Huff(bytes([11, 124, 8, 7, 28, 7, 188, 13, 76, 4, 10, 8, 12, 10, 12, 10, 8, 23, 8, 9, 7, 6, 7, 8, 7, 6, 55, 8,
                    23, 24, 12, 11, 7, 9, 11, 12, 6, 7, 22, 5, 7, 24, 6, 11, 9, 6, 7, 22, 7, 11, 38, 7, 9, 8, 25,
                    11, 8, 11, 9, 12, 8, 12, 5, 38, 5, 38, 5, 11, 7, 5, 6, 21, 6, 10, 53, 8, 7, 24, 10, 27, 44,
                    253, 253, 253, 252, 252, 252, 13, 12, 45, 12, 45, 12, 61, 12, 45, 44, 173]))
_LEN = _Huff(bytes([2, 35, 36, 53, 38, 23]))
_DIST = _Huff(bytes([2, 20, 53, 230, 247, 151, 248]))
_BASE = [3, 2, 4, 5, 6, 7, 8, 9, 10, 12, 16, 24, 40, 72, 136, 264]
_EXTRA = [0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8]

def explode(data, outlen):
    pos, buf, cnt = 0, 0, 0
    out = bytearray()
    def bits(n):
        nonlocal pos, buf, cnt
        while cnt < n:
            if pos >= len(data):
                raise ValueError("compressed data ends early")
            buf |= data[pos] << cnt; pos += 1; cnt += 8
        v = buf & ((1 << n) - 1); buf >>= n; cnt -= n
        return v
    def decode(h):
        code = first = index = 0
        for l in range(1, 14):
            code |= bits(1) ^ 1
            c = h.count[l]
            if code < first + c:
                return h.symbol[index + code - first]
            index += c; first = (first + c) << 1; code <<= 1
        raise ValueError("bad code")
    lit, dict_bits = bits(8), bits(8)
    while True:
        if bits(1):
            s = decode(_LEN)
            n = _BASE[s] + bits(_EXTRA[s])
            if n == 519:
                break
            sh = 2 if n == 2 else dict_bits
            dist = (decode(_DIST) << sh) + bits(sh) + 1
            for _ in range(n):
                out.append(out[-dist])
        else:
            out.append(decode(_LIT) if lit else bits(8))
    return bytes(out[:outlen])

def read_bank(path):
    """{NAME: bytes} for a .-0 data bank; None if the file is not a data bank (a program)."""
    d = open(path, 'rb').read()
    if d[:5] != b'\x04-ID-':
        return None
    files, p = {}, 0
    while p + 26 <= len(d) and d[p:p + 5] == b'\x04-ID-':
        name = d[p + 6:p + 6 + min(d[p + 5], 12)].decode('latin-1')
        size, usize = struct.unpack_from('<II', d, p + 18)
        files[name.upper()] = explode(d[p + 26:p + 26 + size], usize)
        p += 26 + size
    return files


# ---------------------------------------------------------------- formats
def pcx(data):
    w = struct.unpack_from('<H', data, 8)[0] - struct.unpack_from('<H', data, 4)[0] + 1
    h = struct.unpack_from('<H', data, 10)[0] - struct.unpack_from('<H', data, 6)[0] + 1
    bpl = struct.unpack_from('<H', data, 66)[0]
    out, p = bytearray(), 128
    while len(out) < bpl * h and p < len(data):
        c = data[p]; p += 1
        if c >= 0xC0:
            out += bytes([data[p]]) * (c & 0x3F); p += 1
        else:
            out.append(c)
    pix = b''.join(bytes(out[y * bpl:y * bpl + w]).ljust(w, b'\0') for y in range(h))
    pal = data[-768:] if len(data) > 769 and data[-769] == 0x0C else None
    return w, h, pix, pal

def wh_list(data):
    """(w, h, pixels) records one after another: .ICO, .BBK, .JFT"""
    out, p = [], 0
    while p + 4 <= len(data):
        w, h = struct.unpack_from('<HH', data, p); p += 4
        if w * h > len(data) - p:
            break
        out.append((w, h, data[p:p + w * h])); p += w * h
    return out

def hsb(data):
    out, p = [], 0
    while p + 8 <= len(data):
        w, h = struct.unpack_from('<HH', data, p + 4); p += 8
        out.append((w, h, data[p:p + w * h])); p += w * h
    return out

def gmf(data):
    g = {'flags': data[28], 'pal': data[29:29 + 768], 'tileflags': data[797:797 + 256]}
    n = struct.unpack_from('<H', data, 1063)[0]; p = 1065
    g['actors'] = [data[p + i * 128:p + (i + 1) * 128] for i in range(n)]; p += n * 128
    w, h = struct.unpack_from('<HH', data, p); p += 4
    g['w'], g['h'] = w, h
    g['bg'] = data[p:p + w * h]; p += w * h
    g['fg'] = data[p:p + w * h]
    return g

def pal6to8(pal):
    return bytes(min(255, (c & 63) * 255 // 63) for c in pal)


# ---------------------------------------------------------------- images
def indexed(w, h, pix, pal, transparent=False):
    im = Image.frombytes('P', (w, h), bytes(pix))
    im.putpalette(pal)
    if transparent:
        im.info['transparency'] = 0
    return im

def save(im, path, transparent=False):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if transparent:
        im.save(path, transparency=0)
    else:
        im.save(path)

def sheet(items, pal, width=1024, gap=2, transparent=True):
    """items: (w, h, pixels); a contact sheet"""
    x = y = rowh = 0; spots = []
    for w, h, pix in items:
        if x + w > width:
            x = 0; y += rowh + gap; rowh = 0
        spots.append((x, y)); x += w + gap; rowh = max(rowh, h)
    im = Image.new('P', (width, max(1, y + rowh))); im.putpalette(pal)
    for (w, h, pix), (sx, sy) in zip(items, spots):
        if w and h:
            im.paste(indexed(w, h, pix, pal), (sx, sy))
    return im

def rob_frames(data):
    """the frames of a ROB animation (320x200) and its palette"""
    n = data[0]; p = 1; table = []
    for _ in range(n):
        o, s = struct.unpack_from('<IH', data, p); p += 6; table.append((o, s))
    size = struct.unpack_from('<I', data, p)[0]; p += 4
    first = data[p:p + size]
    pal = bytes(first[-768:])
    screen = bytearray(64000); q = 0x80
    for y in range(200):
        x = 0
        while x < 320:
            b = first[q]; q += 1
            if b & 0xC0 != 0xC0:
                screen[y * 320 + x] = b; x += 1
            else:
                c = first[q]; q += 1; k = b & 0x3F
                screen[y * 320 + x:y * 320 + x + k] = bytes([c]) * k; x += k
    frames = [bytes(screen)]
    for o, s in table:
        d = data[o:o + s]; q = dst = 0
        while dst < 0xF9FF and q < len(d):
            dst += d[q]; q += 1
            if dst == 0xF9FF or q >= len(d):
                break
            c = d[q] + 1; q += 1
            screen[dst:dst + c] = d[q:q + c]; dst += c; q += c
        frames.append(bytes(screen[:64000]))
    return frames, pal


# ---------------------------------------------------------------- main
def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if len(args) != 2:
        sys.exit(__doc__)
    src, dst = args
    raw, all_pals = '--raw' in sys.argv, '--sprite-palettes' in sys.argv
    os.makedirs(dst, exist_ok=True)

    def find(name):
        for f in os.listdir(src):
            if f.upper() == name.upper():
                return os.path.join(src, f)
        return None

    banks = {}
    for f in sorted(os.listdir(src)):
        if f.upper().endswith('.-0'):
            b = read_bank(os.path.join(src, f))
            if b is not None:
                banks[f.upper()[:-3]] = b
                print(f"{f}: {len(b)} files")
    if 'HARRY' not in banks or 'MAPS' not in banks:
        sys.exit("HARRY.-0 and MAPS.-0 not found: give the game folder")
    if raw:
        for bn, files in banks.items():
            for n, d in files.items():
                p = os.path.join(dst, 'raw', bn, n); os.makedirs(os.path.dirname(p), exist_ok=True)
                open(p, 'wb').write(d)

    maps = {n[:-4]: gmf(d) for n, d in sorted(banks['MAPS'].items()) if n.endswith('.GMF')}
    pals = {k: pal6to8(g['pal']) for k, g in maps.items()}
    pal1 = pals.get('M1Z1') or next(iter(pals.values()))

    # palettes
    for k, pal in pals.items():
        im = Image.new('P', (16, 16)); im.putdata(list(range(256))); im.putpalette(pal)
        save(im.resize((256, 256), Image.NEAREST), os.path.join(dst, 'palettes', k + '.png'))
        with open(os.path.join(dst, 'palettes', k + '.pal'), 'w') as f:
            f.write('JASC-PAL\n0100\n256\n' + ''.join(f'{pal[i*3]} {pal[i*3+1]} {pal[i*3+2]}\n' for i in range(256)))

    # pictures
    n_pics = 0
    for bn, files in banks.items():
        for n, d in sorted(files.items()):
            if (n.endswith(('.PCX', '.PCC')) or n.startswith('ADVERT.')) and d[:1] == b'\x0a':
                try:
                    w, h, pix, pal = pcx(d)
                    save(indexed(w, h, pix, pal or pal1), os.path.join(dst, 'screens', f'{bn}_{n}.png'))
                    n_pics += 1
                except Exception as e:
                    print('  (skipped', n, e, ')')
    print('screens:', n_pics)

    # tiles and maps
    hsb_path = find('HARRY.HSB')
    frames = hsb(open(hsb_path, 'rb').read()) if hsb_path else []
    for m in range(1, 5):
        chrd = banks['HARRY'].get(f'MISSION{m}.CHR')
        if not chrd:
            continue
        tiles = [chrd[i * 256:(i + 1) * 256] for i in range(len(chrd) // 256)]
        pal = pals.get(f'M{m}Z1', pal1)
        save(sheet([(16, 16, t) for t in tiles], pal, width=16 * 17, gap=1, transparent=False),
             os.path.join(dst, 'tiles', f'MISSION{m}_sheet.png'))
        for i, t in enumerate(tiles):
            save(indexed(16, 16, t, pal), os.path.join(dst, 'tiles', f'MISSION{m}', f'tile_{i:03d}_{i:02x}.png'))
        for z in range(1, 6):
            key = f'M{m}Z{z}'
            g = maps.get(key)
            if not g:
                continue
            pal = pals[key]; W, H = g['w'] * 16, g['h'] * 16
            timg = [indexed(16, 16, t, pal) for t in tiles]
            tmask = [Image.frombytes('L', (16, 16), bytes(255 if p else 0 for p in t)) for t in tiles]
            bg = Image.new('P', (W, H)); bg.putpalette(pal)
            fg = Image.new('P', (W, H)); fg.putpalette(pal)
            mask = Image.new('L', (W, H))
            for y in range(g['h']):
                for x in range(g['w']):
                    tb = g['bg'][y * g['w'] + x]
                    if tb < len(tiles):
                        bg.paste(timg[tb], (x * 16, y * 16))
                    tf = g['fg'][y * g['w'] + x]
                    if tf < 0xFD and tf < len(tiles):
                        fg.paste(timg[tf], (x * 16, y * 16))
                        mask.paste(tmask[tf], (x * 16, y * 16))
            save(bg, os.path.join(dst, 'maps', key + '_back.png'))
            fgt = fg.copy(); fgt.paste(0, mask=Image.eval(mask, lambda v: 255 - v))
            save(fgt, os.path.join(dst, 'maps', key + '_front.png'), transparent=True)
            both = bg.copy(); both.paste(fg, (0, 0), mask)
            save(both, os.path.join(dst, 'maps', key + '_both.png'))
            act = both.convert('RGB')
            for r in g['actors']:
                x, y = struct.unpack_from('<hh', r, 1); f = struct.unpack_from('<H', r, 0x0b)[0]
                if r[0] and f < len(frames) and frames[f][0] and frames[f][1]:
                    w, h, pix = frames[f]
                    spr = indexed(w, h, pix, pal).convert('RGB')
                    act.paste(spr, (x, y), Image.frombytes('L', (w, h), bytes(255 if p else 0 for p in pix)))
            act.save(os.path.join(dst, 'maps', key + '_with_actors.png'))
            print(' ', key, f'{g["w"]}x{g["h"]} tiles')

    # sprites
    if frames:
        sets = [(f'M{m}', pals[f'M{m}Z1']) for m in range(1, 5) if f'M{m}Z1' in pals] if all_pals else [('M1', pal1)]
        for tag, pal in sets:
            for i, (w, h, pix) in enumerate(frames):
                if w and h:
                    save(indexed(w, h, pix, pal), os.path.join(dst, 'sprites', tag, f'frame_{i:03d}_{i:03x}.png'), True)
            save(sheet(frames, pal), os.path.join(dst, 'sprites', f'{tag}_sheet.png'), True)
        print('sprites:', len(frames))

    # icons
    icon_sets = []
    a = find('ALIEN.ICO')
    if a:
        icon_sets.append(('ALIEN.ICO', open(a, 'rb').read()))
    for bn, files in banks.items():
        for n, d in sorted(files.items()):
            if n.endswith(('.ICO', '.BBK')):
                icon_sets.append((f'{bn}_{n}', d))
    for name, d in icon_sets:
        items = wh_list(d)
        for i, (w, h, pix) in enumerate(items):
            if w and h:
                save(indexed(w, h, pix, pal1), os.path.join(dst, 'icons', name, f'{i:02d}.png'), True)
        save(sheet(items, pal1, width=640), os.path.join(dst, 'icons', name + '_sheet.png'), True)
    print('icon sets:', len(icon_sets))

    # fonts
    for bn, files in banks.items():
        for n, d in sorted(files.items()):
            if n.endswith('.FNT'):
                glyphs = [(8, 8, d[i * 64:(i + 1) * 64]) for i in range(len(d) // 64)]   # from ' ' up
                im = sheet(glyphs, pal1, width=16 * 9, gap=1)
                save(im.resize((im.width * 4, im.height * 4), Image.NEAREST), os.path.join(dst, 'fonts', f'{bn}_{n}.png'), True)
            elif n.endswith('.JFT'):
                save(sheet(wh_list(d), pal1, width=640), os.path.join(dst, 'fonts', f'{bn}_{n}.png'), True)

    # animations
    for bn, files in banks.items():
        for n, d in sorted(files.items()):
            if n.endswith('.ROB'):
                try:
                    fr, pal = rob_frames(d)
                except Exception as e:
                    print('  (skipped', n, e, ')'); continue
                for i, f in enumerate(fr):
                    save(indexed(320, 200, f, pal), os.path.join(dst, 'animations', f'{bn}_{n}', f'frame_{i:03d}.png'))
                print(' ', n, len(fr), 'frames')
    print('done:', dst)


if __name__ == '__main__':
    main()
