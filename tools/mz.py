"""MZ executable loader: header, relocations, load image (relocated to a base segment)."""
import struct
class MZ:
    def __init__(self, path):
        d = open(path, 'rb').read(); self.path = path; self.raw = d
        (self.lastp, self.npages, self.nreloc, self.hdrpara, self.minalloc, self.maxalloc,
         self.ss, self.sp, self.csum, self.ip, self.cs, self.reloff, self.ovl) = struct.unpack_from('<13H', d, 2)
        size = self.npages * 512 - ((512 - self.lastp) if self.lastp else 0)
        self.image = bytearray(d[self.hdrpara*16:size])
        self.relocs = [struct.unpack_from('<HH', d, self.reloff + 4*i) for i in range(self.nreloc)]
        self.reloc_addrs = sorted(s*16 + o for o, s in self.relocs)
    def segvals(self):
        return sorted({struct.unpack_from('<H', self.image, a)[0] for a in self.reloc_addrs})
    def loaded(self, base):
        img = bytearray(self.image)
        for a in self.reloc_addrs:
            v = struct.unpack_from('<H', img, a)[0]; struct.pack_into('<H', img, a, (v + base) & 0xFFFF)
        return img
