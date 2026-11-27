"""Shared driver for actor-handler tests: perturb a snapshot around actor slot i and compare."""
import sys, os, random, ctypes, struct
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import h5test as T
def setup(seed):
    snap = T.Snapshot.load(os.path.join(T.ROOT, 'work', 'snap_f60.pkl'))
    orig, port = T.Orig(snap), T.Port()
    ctypes.memmove(ctypes.addressof(ctypes.c_char.in_dll(port.lib, 'g_datadir')), (T.RUN + '\0').encode(), len(T.RUN) + 1)
    return snap, orig, port, random.Random(seed)
class Runner:
    def __init__(self, seed):
        self.snap, self.orig, self.port, self.rnd = setup(seed)
        self.ds = self.snap.ds; self.D = self.ds * 16
        self.RANGES = T.conv_ranges(self.snap) + [(0xA0000, 0x10000)]
        # private state of the bank unit (14DC) that the port's in-memory model does not keep:
        # implode work pointers, the TP file records of the bank / temp file, the last entry header
        # ... and Turbo Pascal FileRec variables (DOS handles), which the port does not use
        for a, n in ((0x0ff8, 8), (0xf93a, 0x80), (0xf9bb, 0x1f), (0xfb74, 0x10a),
                     (0xf1ca, 0x80), (0xf24a, 0x80), (0xf7b2, 0x80), (0xbd16, 0x80), (0x185e, 0x80)):
            self.exclude(self.D + a, n)
        self.stats = {}
    def exclude(self, a, n):
        out = []
        for s0, l in self.RANGES:
            e0 = s0 + l
            if e0 <= a or s0 >= a + n: out.append((s0, l)); continue
            if s0 < a: out.append((s0, a - s0))
            if e0 > a + n: out.append((a + n, e0 - (a + n)))
        self.RANGES = out
    def run(self, name, seg, off, args, cfn, cargs, m, excl=None):
        o = self.orig; o.reset(m); o.call(seg, off, args); self.port.load(m, self.ds); cfn(*cargs)
        om = o.mem()
        # free memory above HeapPtr holds scratch garbage (e.g. the bank unit's freed implode
        # work area in the original): not compared
        hp_o, hp_s, he_o, he_s = struct.unpack_from('<HHHH', om, self.D + 0x1824)
        save = self.RANGES
        self.exclude(hp_s * 16 + hp_o, max(0, he_s * 16 + he_o - (hp_s * 16 + hp_o)))
        for a, n in (excl(om) if excl else []): self.exclude(a, n)
        d = T.diff(om, self.port.mem(), self.RANGES)
        self.RANGES = save
        s = self.stats.setdefault(name, [0, 0]); s[0 if not d else 1] += 1
        if d and s[1] <= 3: print(f'FAIL {name} {args} {T.fmt_diff(d, self.ds)}')
        return not d
    def actor_state(self, m, i, typ, fields=None):
        """Place actor i of type typ near the player with randomised common fields."""
        rnd, D = self.rnd, self.D
        a = D + 0x3bce + i * 128
        px, py = struct.unpack_from('<hh', m, D + 0x734f)
        m[a] = typ
        struct.pack_into('<hh', m, a + 1, px + rnd.randrange(-60, 60), py + rnd.randrange(-50, 30))
        struct.pack_into('<h', m, a + 7, rnd.choice([-2, -1, 1, 2]))
        struct.pack_into('<H', m, a + 0xb, rnd.randrange(1, 300))
        m[a + 0xd] = rnd.choice([0, 1, 1, 1, 0xa])
        m[a + 0x10] = rnd.randrange(2); m[a + 0x11] = rnd.choice([0, 0xff])
        m[a + 0x12] = rnd.choice([0, 1, 2, 5, 20])
        struct.pack_into('<H', m, a + 0x13, rnd.randrange(40))
        m[a + 0x23] = rnd.randrange(2)
        struct.pack_into('<H', m, a + 0x24, rnd.choice([0, 0x63, 5]))
        struct.pack_into('<H', m, a + 0x28, rnd.choice([0, 1]))
        struct.pack_into('<h', m, a + 0x2a, rnd.choice([0, 2, 3]))
        struct.pack_into('<H', m, a + 0x2c, rnd.randrange(500))
        m[a + 0x2e] = rnd.choice([0, 5, 10])
        for k, v in (fields or {}).items(): m[a + k] = v
        struct.pack_into('<H', m, D + 0x8156, i)
        # environment
        m[D + 0x55c] = rnd.choice([0xff, 0, 1])
        struct.pack_into('<H', m, D + 0x9898, rnd.choice([0, 0, 4]))
        struct.pack_into('<h', m, D + 0x989c, rnd.choice([100, 30, 0]))
        struct.pack_into('<I', m, D + 0x1848, rnd.getrandbits(32))
        m[D + 0xf718] = rnd.choice([0, 4])
        # a few shots near the actor
        for s in rnd.sample(range(1, 26), 4):
            sa = D + 0x734e + s * 128
            m[sa] = rnd.choice([0, 0x25, 8]); m[sa + 0x2e] = rnd.choice([0, 1, 3])
            ax_, ay_ = struct.unpack_from('<hh', m, a + 1)
            struct.pack_into('<hh', m, sa + 1, ax_ + rnd.randrange(-30, 30), ay_ + rnd.randrange(-30, 30))
            struct.pack_into('<H', m, sa + 0xb, rnd.randrange(1, 300))
        return a
    def report(self):
        for n, (p, f) in self.stats.items(): print(f'{n}: {p} passed, {f} failed')

def para_slack(om, D, segvars):
    """Unused slack bytes of blocks from s14c8_0080 (paragraph-aligned allocations)."""
    out = []
    for v in segvars:
        sg = struct.unpack_from('<H', om, D + v)[0]
        if not sg: continue
        tot = struct.unpack_from('<H', om, (sg - 1) * 16 + 0xe)[0]
        po, ps = struct.unpack_from('<HH', om, (sg - 1) * 16 + 0xa)
        p = ps * 16 + po; size = tot - 0x10
        tot8 = (tot + 7) & ~7       # TP heap blocks are 8-byte granular
        out += [(p, (sg - 1) * 16 + 0xa - p), (sg * 16 + size, p + tot8 - (sg * 16 + size))]
    return out
