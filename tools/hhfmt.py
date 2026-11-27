"""Standalone decoders for Halloween Harry / Alien Carnage asset formats."""
import struct

def pcx(data):
    """Returns (w, h, pixels bytes, palette 768 bytes 8-bit or None)."""
    assert data[0] == 0x0A
    bpp, x0, y0, x1, y1 = data[3], *struct.unpack_from('<4H', data, 4)
    planes, bpl = data[65], struct.unpack_from('<H', data, 66)[0]
    w, h = x1 - x0 + 1, y1 - y0 + 1
    assert bpp == 8 and planes == 1, (bpp, planes)
    out = bytearray(); p = 128; need = bpl * h
    while len(out) < need:
        c = data[p]; p += 1
        if c >= 0xC0: out += bytes([data[p]]) * (c & 0x3F); p += 1
        else: out.append(c)
    pix = bytearray()
    for y in range(h): pix += out[y*bpl:y*bpl+w]
    pal = data[p+1:p+769] if p < len(data) and data[p] == 0x0C else None
    return w, h, bytes(pix), pal, p

def ico(data):
    """Sequence of (w, h, pixels)."""
    p = 0; out = []
    while p + 4 <= len(data):
        w, h = struct.unpack_from('<HH', data, p); p += 4
        out.append((w, h, data[p:p+w*h])); p += w*h
    return out, p

def chr_tiles(data):
    return [data[i*256:(i+1)*256] for i in range(len(data)//256)]

def hsb(data):
    p = 0; out = []
    while p + 8 <= len(data):
        a, b, c, w, h = struct.unpack_from('<BBHHH', data, p); p += 8
        out.append(((a, b, c), w, h, data[p:p+w*h])); p += w*h
    return out, p

def gmf(data):
    assert data[1:18] == b'SubZero Game File', data[:18]
    g = {}
    g['unk0'], g['startx'], g['starty'], g['unk1'] = struct.unpack_from('<IHHH', data, 18)
    g['flags'] = data[28]
    g['pal'] = data[29:29+768]
    g['tileflags'] = data[797:797+256]
    g['unk10'] = data[1053:1063]
    n = struct.unpack_from('<H', data, 1063)[0]; p = 1065
    g['sprites'] = [data[p+i*128:p+(i+1)*128] for i in range(n)]; p += n*128
    w, h = struct.unpack_from('<HH', data, p); p += 4
    g['w'], g['h'] = w, h
    g['bg'] = data[p:p+w*h]; p += w*h
    g['fg'] = data[p:p+w*h]; p += w*h
    g['tail'] = data[p:]
    return g

def pal6to8(pal):
    return bytes(min(255, (c & 63) * 255 // 63) for c in pal)
