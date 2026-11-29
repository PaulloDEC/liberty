#!/usr/bin/env python3
"""extract_screens.py - find and export every 256-colour picture in a game folder, the lenient way.

    python extract_screens.py <game folder> <output folder>

Unlike extract_art.py this expects no particular files: it is for other releases of the game
(e.g. the shareware "Halloween Harry") whose files differ.  Every file in the folder (and its
subfolders) is searched three ways:
  1. as a data bank (the "\\x04-ID-" banks of Alien Carnage): each file in it is unpacked;
  2. for PCX pictures stored as they are (anywhere in any file: banks, programs, FAT-style banks);
  3. for PKWARE-DCL compressed pieces that unpack to a PCX picture (banks without a directory).
Each picture found is written as <output>/<file>_<where>.png (8-bit, its own palette; pictures
without a palette get a grey ramp and "_nopal" in the name).  Identical pictures are written
once.  A list of what was found goes to <output>/found.txt.  Nothing is ever written to the game
folder.  Needs Python 3 and Pillow.
"""
import hashlib, os, struct, sys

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

class _Stop(Exception):
    pass

def explode(data, start=0, limit=1 << 22, check=None):
    """unpack a DCL stream at data[start:]; check(out) is called once 128 bytes are out and may
    raise _Stop to give up early"""
    pos, buf, cnt = start, 0, 0
    out = bytearray(); checked = check is None
    def bits(n):
        nonlocal pos, buf, cnt
        while cnt < n:
            if pos >= len(data):
                raise ValueError("ends early")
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
    if lit > 1 or dict_bits not in (4, 5, 6):
        raise ValueError("not DCL")
    while len(out) < limit:
        if not checked and len(out) >= 128:
            check(out); checked = True
        if bits(1):
            s = decode(_LEN)
            n = _BASE[s] + bits(_EXTRA[s])
            if n == 519:
                break
            sh = 2 if n == 2 else dict_bits
            dist = (decode(_DIST) << sh) + bits(sh) + 1
            if dist > len(out):
                raise ValueError("bad distance")
            for _ in range(n):
                out.append(out[-dist])
        else:
            out.append(decode(_LIT) if lit else bits(8))
    return bytes(out)


# ---------------------------------------------------------------- PCX
def pcx_header_ok(d, p=0):
    if p + 128 > len(d) or d[p] != 0x0A or d[p + 1] not in (0, 2, 3, 4, 5) or d[p + 2] != 1 or d[p + 3] != 8:
        return None
    x0, y0, x1, y1 = struct.unpack_from('<HHHH', d, p + 4)
    planes, bpl = d[p + 65], struct.unpack_from('<H', d, p + 66)[0]
    w, h = x1 - x0 + 1, y1 - y0 + 1
    if planes != 1 or not (1 <= w <= 1280 and 1 <= h <= 1024) or bpl < w or bpl > w + 8:
        return None
    return w, h, bpl

def pcx_decode(d, p=0):
    """(w, h, pixels, palette or None, end) or None"""
    hd = pcx_header_ok(d, p)
    if not hd:
        return None
    w, h, bpl = hd
    need = bpl * h; out = bytearray(); q = p + 128
    while len(out) < need:
        if q >= len(d):
            return None
        c = d[q]; q += 1
        if c >= 0xC0:
            if q >= len(d):
                return None
            out += bytes([d[q]]) * (c & 0x3F); q += 1
        else:
            out.append(c)
    pix = b''.join(bytes(out[y * bpl:y * bpl + w]) for y in range(h))
    pal = None
    for k in (q, q + 1):                       # the palette marker, allowing a stray pad byte
        if k + 769 <= len(d) and d[k] == 0x0C:
            pal = d[k + 1:k + 769]; q = k + 769; break
    return w, h, pix, pal, q


# ---------------------------------------------------------------- search
def bank_files(d):
    if d[:5] != b'\x04-ID-':
        return None
    files, p = [], 0
    while p + 26 <= len(d) and d[p:p + 5] == b'\x04-ID-':
        name = d[p + 6:p + 6 + min(d[p + 5], 12)].decode('latin-1', 'replace')
        size, usize = struct.unpack_from('<II', d, p + 18)
        try:
            files.append((name, explode(d, p + 26, usize)[:usize]))
        except Exception as e:
            print(f"   {name}: could not unpack ({e})")
        p += 26 + size
    return files

def raw_pcx(d):
    p = d.find(b'\x0a')
    while p >= 0:
        r = pcx_decode(d, p)
        if r:
            yield p, r
            p = d.find(b'\x0a', max(p + 1, r[4]))
        else:
            p = d.find(b'\x0a', p + 1)

def dcl_pcx(d):
    def check(out):
        if not pcx_header_ok(out):
            raise _Stop
    for p in range(len(d) - 2):
        if d[p] > 1 or d[p + 1] not in (4, 5, 6):
            continue
        try:
            out = explode(d, p, limit=1 << 21, check=check)
        except Exception:
            continue
        r = pcx_decode(out)
        if r:
            yield p, r


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, dst = sys.argv[1:]
    os.makedirs(dst, exist_ok=True)
    seen, log = set(), []

    def save(name, r):
        w, h, pix, pal, _ = r
        key = hashlib.md5(pix + (pal or b'')).hexdigest()
        if key in seen:
            return
        seen.add(key)
        im = Image.frombytes('P', (w, h), pix)
        if pal and max(pal) <= 63:
            pal = bytes(min(255, c * 255 // 63) for c in pal)   # (6-bit VGA values)
        im.putpalette(pal if pal else bytes(i // 3 for i in range(768)))
        fn = ''.join(c if c.isalnum() or c in '._-' else '_' for c in name) + ('' if pal else '_nopal') + '.png'
        im.save(os.path.join(dst, fn))
        log.append(f"{fn}  {w}x{h}"); print('  ', fn, f'{w}x{h}')

    for root, _, files in os.walk(src):
        for f in sorted(files):
            path = os.path.join(root, f)
            try:
                d = open(path, 'rb').read()
            except OSError:
                continue
            rel = os.path.relpath(path, src)
            print(rel, len(d), 'bytes')
            try:
                bank = bank_files(d)
                if bank:
                    for n, data in bank:
                        r = pcx_decode(data)
                        if r:
                            save(f'{rel}_{n}', r)
                        else:
                            for p, r in raw_pcx(data):
                                save(f'{rel}_{n}_{p:x}', r)
                    continue
                for p, r in raw_pcx(d):
                    save(f'{rel}_{p:x}', r)
                if len(d) < (8 << 20):
                    for p, r in dcl_pcx(d):
                        save(f'{rel}_dcl{p:x}', r)
            except Exception as e:
                print('   (skipped:', e, ')')
    open(os.path.join(dst, 'found.txt'), 'w').write('\n'.join(log) + '\n')
    print(len(log), 'pictures written to', dst)


if __name__ == '__main__':
    main()
