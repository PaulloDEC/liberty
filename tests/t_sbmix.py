"""The Sound Blaster driver (unit 133D + MOD loader 13EE) against the port's sbmix.c: every song
is loaded (s13ee_04af), the driver started (s133d_0808) and played (s133d_0a53), then blocks are
mixed (s133d_02c5, the DMA interrupt's work) and compared byte for byte, with effects started on
channels 2/3 (s133d_0436), channels muted / unmuted (04a9 / 04bb) and the music volume DS:F610
changed at random blocks."""
import sys, os, struct, ctypes, random
sys.path.insert(0, os.path.dirname(__file__))
from actor_common import Runner
import h5test as T
R = Runner(5); D = R.D; uc = R.orig.pc.uc; R.orig.pc.sb_ready = True
P = R.port
c = ctypes
load_song = P.fn('sb_load_song', c.c_int, c.c_char_p, c.c_char_p, c.c_int)
load_sfx = P.fn('sb_load_sfx', c.c_int, c.c_int, c.c_char_p, c.c_char_p)
start = P.fn('sb_start', None, c.c_int); play = P.fn('sb_play', None, c.c_int)
mute = P.fn('sb_mute', None, c.c_int, c.c_int); sfx = P.fn('sb_sfx', None, c.c_int, c.c_int, c.c_int, c.c_int)
nextb = P.fn('sb_next_block', c.c_int, c.POINTER(c.c_uint8))
setvol = P.fn('sb_set_volume_ptr', None, c.c_void_p)
tail = P.fn('sb_debug_set_tail', None, c.c_int, c.c_char_p)
reset = P.fn('sb_reset', None)
fill = P.fn('sb_debug_fill_src', None, c.c_uint16, c.c_char_p)
vol = (c.c_uint8 * 1)(0xff); setvol(c.addressof(vol))
NB = int(sys.argv[1]) if len(sys.argv) > 1 else 300
SONGS = sorted(n[:-4].lower() for n in os.listdir(os.path.join(T.ROOT, 'work', 'ext', 'HARRY')) if n.upper().endswith('.4MD'))
EFFECTS = ['boom.4bt', 'coin.4bt', 'missile.4bt', 'punch.4bt']

def pstr(off, s):
    s = s.encode(); uc.mem_write(D + off, bytes([len(s)]) + s)
def w16(a): return struct.unpack('<H', bytes(uc.mem_read(a, 2)))[0]

stats = [0, 0]
for si, song in enumerate(SONGS):
    rnd = random.Random(si)
    halve = rnd.choice((0, 1)); dev = rnd.choice((2, 2, 3))
    R.orig.reset(R.snap.mem); reset()
    uc.mem_write(D + 0xf718, bytes([dev]))
    uc.mem_write(D + 0xf710, struct.pack('<4H', 0x226, 0x22a, 0x22c, 0x22e)); uc.mem_write(D + 0xf720, bytes([7]))
    # effects: s133d_05f8 from SFX.-0
    pstr(0xf9de, 'sfx.-0')
    segs = []
    for i, e in enumerate(EFFECTS):
        pstr(0x9100, e); ax, dx = R.orig.call(0x133d, 0x05f8, [R.ds, 0x9100]); segs.append(ax)
        load_sfx(i, b'sfx.-0', e.encode())

    pstr(0xf9de, 'harry.-0')
    pstr(0x9000, song + '.mod')
    R.orig.call(0x13ee, 0x04af, [R.ds, 0x9000, R.ds, 0x18e0, halve])
    load_song(b'harry.-0', (song + '.4md').encode(), halve)
    R.orig.call(0x133d, 0x0808)
    vol[0] = 0xff
    start(dev)
    blk = w16(D + 0xf638); base = w16(D + 0xf63a) * 16 + w16(D + 0xf63c)
    buf = (c.c_uint8 * 4096)()
    fails = []
    pre = bytes(uc.mem_read(base, blk * 2))
    for k in range(2):
        n = nextb(buf)
        if n != blk or bytes(buf[:n]) != pre[k * blk:(k + 1) * blk]: fails.append(('pre', k, n, blk))
    R.orig.call(0x133d, 0x0a53, [w16(D + 0x18e0)]); play(D and R.snap.mem[D + 0xf71b])
    R.orig.call(0x133d, 0x04ec); [mute(ch, 0) for ch in range(4)]       # as HARRY5 does next
    ev = []
    for b in range(NB):
        r = rnd.random()
        if r < 0.04:
            ch = rnd.choice((2, 3)); v = rnd.randrange(0x30, 0x41); p = rnd.randrange(-12, 13); e = rnd.randrange(len(segs))
            R.orig.call(0x133d, 0x0436, [ch, v, p & 0xffff, segs[e]]); sfx(ch, v, p, e); ev.append((b, 'sfx', ch, v, p, e))
            if os.environ.get('SBTRACE'): print('    after sfx', b, ch, [hex(w16(D + a + 2 * ch)) for a in (0xf692, 0xf682, 0xf68a)], uc.mem_read(D + 0xf65a, 4).hex(), hex(segs[e]))
        elif r < 0.06:
            ch = rnd.randrange(4); on = rnd.randrange(2)
            R.orig.call(0x133d, 0x04a9 if on else 0x04bb, [ch]); mute(ch, on); ev.append((b, 'mute', ch, on))
        elif r < 0.08:
            v = rnd.choice((0, 0x40, 0x80, 0xc0, 0xff)); uc.mem_write(D + 0xf610, bytes([v])); vol[0] = v; ev.append((b, 'vol', v))
        # the 16 bytes played past an effect's end are heap memory in the original (the next
        # allocation, the heap's free list); the port plays silence there, so the test copies them
        for k, sg in enumerate(segs):
            end = w16((sg - 1) * 16 + 0xe); tail(k, bytes(uc.mem_read(sg * 16 + end - 0x10, 16)))
        # a muted channel 1-3 inherits the offset / end of the channel before it but keeps its
        # own sample, so it can read past that sample into whatever memory follows: the test
        # gives the port the original's 64K around each channel's sample
        dbg = (c.c_uint16 * 40)(); P.fn('sb_debug', None, c.c_void_p)(dbg)
        bufl = w16(D + 0xf63a) * 16 + w16(D + 0xf63c); bufh = bufl + w16(D + 0xf640)
        if any(w16(D + 0xf64c + 4 * k) and not w16(D + 0xf612 + 2 * k)
               and w16(D + 0xf64c + 4 * k) * 16 <= bufh and bufl < w16(D + 0xf64c + 4 * k) * 16 + 0x10000
               and w16(D + 0xf64c + 4 * k) * 16 + w16(D + 0xf692 + 2 * k) > bufl for k in range(4)):
            print(f'    (stopped at block {b}: a channel can read the DMA buffer being mixed)'); break
        for k in range(4):
            sg = w16(D + 0xf64c + 4 * k)
            if dbg[k * 8 + 5] and sg: fill(dbg[k * 8 + 5], bytes(uc.mem_read(sg * 16, 0x10000)))
        wp = w16(D + 0xf63e)
        R.orig.call(0x133d, 0x02c5)
        o = bytes(uc.mem_read(w16(D + 0xf63a) * 16 + wp, blk))
        n = nextb(buf)
        if os.environ.get('SBTRACE') and song == os.environ.get('SBSONG'):
            dbg = (c.c_uint16 * 40)(); P.fn('sb_debug', None, c.c_void_p)(dbg)
            print('    blk', b, 'orig', [(hex(w16(D + 0xf64a + 4 * k)), hex(w16(D + 0xf692 + 2 * k))) for k in range(4)], 'port', [(hex(dbg[k * 8]), hex(dbg[k * 8 + 1])) for k in range(4)], 'wp', hex(wp))
        if bytes(buf[:n]) != o:
            i = next(j for j in range(blk) if j >= n or buf[j] != o[j])
            fails.append(('block', b, i, o[i], buf[i] if i < n else None))
            if os.environ.get('SBDBG'):
                dbg = (c.c_uint16 * 40)(); P.fn('sb_debug', None, c.c_void_p)(dbg)
                for ch in range(4):
                    oo = [w16(D + 0xf64a + 4 * ch), w16(D + 0xf692 + 2 * ch), w16(D + 0xf682 + 2 * ch), uc.mem_read(D + 0xf65a + ch, 1)[0],
                          w16(D + 0xf68a + 2 * ch), w16(D + 0xf64c + 4 * ch), w16(D + 0xf612 + 2 * ch), uc.mem_read(D + 0xf65e + ch, 1)[0]]
                    print('   ch', ch, 'orig', [hex(x) for x in oo], 'port', [hex(x) for x in dbg[ch * 8:ch * 8 + 8]])
                print('   row', hex(w16(D + 0xf704)), uc.mem_read(D + 0xf706, 3).hex(), 'port', [hex(x) for x in dbg[32:36]])
                print('   events', ev[-5:])
                gd = P.fn('sb_debug_data', c.POINTER(c.c_uint8), c.c_uint16)
                for k in range(4):
                    sg = w16(D + 0xf64c + 4 * k); src = dbg[k * 8 + 5]; pd = gd(src)
                    if not pd or not sg: continue
                    od = bytes(uc.mem_read(sg * 16, 0x10000)); qd = bytes(pd[:0x10000])
                    dd = [j for j in range(0x10000) if od[j] != qd[j]]
                    print('   data ch', k, 'src', src, 'diffs', len(dd), [hex(j) for j in dd[:5]])
            break
    stats[0 if not fails else 1] += 1
    print(f'  {song} (dev {dev}, halve {halve}, block {blk}): {"ok" if not fails else fails[:2]}', flush=True)
print(f'sbmix: {stats[0]} passed, {stats[1]} failed')
