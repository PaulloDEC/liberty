/* The Sound Blaster driver of HARRY5 (unit 133D, MOD loader 13EE) and of the front-end programs
 * (the same unit at other DS offsets), transcribed: a 4-channel replayer and 8-bit mixer.
 *
 *   s13ee_0000  .4MD loader: a ProTracker MOD whose samples are 4-bit (two per byte, high nibble
 *               first, expanded to n & F0h / n << 4; optionally halved).  Periods are turned into
 *               note numbers -12..23 by a binary search of the period table (no exact match: no
 *               note); a cell becomes note, instrument, effect (low nibble), parameter.
 *   s133d_050b  tables: k = 2^21 / rate; per-note 8.8 step = Round(2^(n/12) * k); the slide
 *               constant C = Round(428 * k) (step = C / period).
 *   s133d_0808  start: rate 1e6 / (1e6 / 16384) = 16393 Hz (CFG 2) or 8196 Hz (CFG 3); one
 *               block = Round(rate / 50) samples; channels reset, paused, two blocks mixed.
 *   s133d_02c5  one block (the DMA interrupt): a replayer tick, then the four channels mixed.
 *   s133d_0030  a row: only effects 1, 2, 3, 5 (porta part), A, B, C, D and F (speed only).
 *   s133d_01c7  the other ticks: slides and volume slides.
 *   s133d_0250 / 028f  mix one channel: 8.8 stepping whose fraction restarts at 0 every block,
 *               sample * (volume * music volume >> 8) >> 8, channel 0 stores, 1-3 add (8-bit,
 *               wrapping).  A muted channel 0 writes silence and drops its sample; muted channels
 *               1-3 are skipped and keep their place.
 *   s133d_0436  an effect on a channel (the music keeps playing over it on the next row).
 *   s133d_05f8  .4BT effect loader: 4-bit unsigned (XOR 80h), the last byte left un-XORed, and
 *               played 16 bytes past its end (the allocator's header size).
 * Enhanced mode keeps the replayer but mixes at the output rate with interpolation (sb_hq). */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "sbmix.h"
#include "tpreal.h"
#include "vf.h"

/* ---- song (the 1A0h-byte header segment of 13EE, sample "segments" as indices) ---- */
static uint8_t hdr[0x400];                         /* header + zero slack (bad instrument numbers) */
static uint8_t *pat;                               /* converted patterns (one 64K segment) */
static int8_t *smp[32];                            /* 64K each: offsets wrap like the 16-bit BX */
static int loaded;                                 /* DS:0FE6 */
#define HW(o)  (*(uint16_t *)(hdr + (o)))

/* ---- effects (s133d_05f8 handles) ---- */
static int8_t *sfx[SB_MAX_SFX]; static uint16_t sfx_end[SB_MAX_SFX];

/* ---- driver state (DS:F6xx in HARRY5) ---- */
static struct {
    uint16_t pos, src;           /* F64A: offset, and the "segment": 1..31 song sample, 100+n effect n */
    uint8_t vol;                 /* F65A */
    int8_t vslide;               /* F65E */
    uint16_t pspeed;             /* F662 (signed for slides) */
    uint16_t loopst, looplen;    /* F66A, F672 */
    uint16_t frac0;              /* F67A (low byte starts each block) */
    uint16_t step;               /* F682 8.8 */
    uint16_t period;             /* F68A */
    uint16_t end;                /* F692 */
    uint8_t slide, porta;        /* F69A, F6A2 */
    uint16_t target;             /* F6AA */
    uint16_t muted;              /* F612 */
    uint32_t trig;               /* (port) counts sample starts, for the Enhanced mixer */
} c[4];
static uint16_t note_step[36];                     /* F6B6 (index note + 12) */
static uint32_t cconst;                            /* F6FE / F700 */
static uint16_t rate_word, blk;                    /* F644, F638 */
static double rate_hz;
static uint8_t paused = 1, speed, counter, ordpos, brk, looped;   /* F60F F708 F707 F706 F70A F60E */
static uint16_t rowptr;                            /* F704 */
static int running;                                /* blocks are being played */
static const volatile uint8_t *mvol; static uint8_t mvol_default = 0xff;   /* F610 */
static int hq;
static int out_rate = 44100;

static const uint16_t periods[36] = {              /* DS:0F9E (ascending), DS:0FE4 - 2 * (n + 12) */
    113, 120, 127, 135, 143, 151, 160, 170, 180, 190, 202, 214, 226, 240, 254, 269, 285, 302,
    320, 339, 360, 381, 404, 428, 453, 480, 508, 538, 570, 604, 640, 678, 720, 762, 808, 856 };
static uint16_t period_of(int n12) { return periods[35 - n12]; }   /* n12 = note + 12 */
static const uint16_t ratio[36][3] = {             /* DS:0EC6: 2^(n/12), n = -12..23, Real48 */
    {0x0080,0x0000,0x0000}, {0x3b80,0x4fdf,0x078d}, {0x0e80,0xb22d,0x0f9d}, {0x7980,0x26e9,0x1831},
    {0x7b80,0xae14,0x2147}, {0x1480,0x47ae,0x2ae1}, {0x4680,0xf3b6,0x34fd}, {0xb480,0x76c8,0x3fbe},
    {0x6080,0xd0e5,0x4b22}, {0xf080,0xc6a7,0x574b}, {0xbc80,0x9374,0x6418}, {0x6d80,0xfbe7,0x71a9},
    {0x0081,0x0000,0x0000}, {0x3b81,0x4fdf,0x078d}, {0x0e81,0xb22d,0x0f9d}, {0x7981,0x26e9,0x1831},
    {0x7b81,0xae14,0x2147}, {0x1481,0x47ae,0x2ae1}, {0x4681,0xf3b6,0x34fd}, {0xb481,0x76c8,0x3fbe},
    {0x6081,0xd0e5,0x4b22}, {0xf081,0xc6a7,0x574b}, {0xbc81,0x9374,0x6418}, {0x6d81,0xfbe7,0x71a9},
    {0x0082,0x0000,0x0000}, {0x3b82,0x4fdf,0x078d}, {0x0e82,0xb22d,0x0f9d}, {0x7982,0x26e9,0x1831},
    {0x7b82,0xae14,0x2147}, {0x1482,0x47ae,0x2ae1}, {0x4682,0xf3b6,0x34fd}, {0xb482,0x76c8,0x3fbe},
    {0x6082,0xd0e5,0x4b22}, {0xf082,0xc6a7,0x574b}, {0xbc82,0x9374,0x6418}, {0x6d82,0xfbe7,0x71a9} };

static const int8_t *data_of(uint16_t src)
{
    if (src >= 1 && src <= 31) return smp[src];
    if (src >= 100 && src < 100 + SB_MAX_SFX) return sfx[src - 100];
    return NULL;
}

void sb_set_volume_ptr(const volatile uint8_t *p) { mvol = p ? p : &mvol_default; }
void sb_set_hq(int on) { hq = on; }
double sb_rate(void) { return rate_hz; }
int sb_running(void) { return running; }
int sb_song_looped(void) { return looped; }
void sb_clear_looped(void) { looped = 0; }

/* ---- loaders ---- */
void sb_free_song(void)                                          /* s133d_0aab + s13ee_0941 */
{
    if (!loaded) return;
    paused = 1;
    for (int i = 0; i < 32; i++) { free(smp[i]); smp[i] = NULL; }
    free(pat); pat = NULL; loaded = 0;
}

int sb_load_song(const char *bank, const char *name, int halve)  /* s13ee_0000 */
{
    uint32_t n; uint8_t *f = vf_load(bank, name, &n);
    if (!f) return 0;
    for (int i = 0; i < 32; i++) { free(smp[i]); smp[i] = NULL; }
    free(pat); pat = NULL;
    memset(hdr, 0, sizeof hdr);
    uint32_t fp = 0;
#define RD(dst, cnt) do { for (uint32_t _k = 0; _k < (cnt); _k++) (dst)[_k] = fp + _k < n ? f[fp + _k] : 0; fp += (cnt); } while (0)
    int ninst = 15;
    if (n >= 0x43c && (!memcmp(f + 0x438, "M.K.", 4) || !memcmp(f + 0x438, "FLT4", 4) || !memcmp(f + 0x438, "FLT8", 4))) ninst = 31;
    fp = 0x14;
    for (int i = 0; i < ninst; i++) {
        uint8_t h[8]; fp += 0x16; RD(h, 8);
        HW(0x40 + 2 * i) = (uint16_t)((h[0] << 8 | h[1]) << 1);
        hdr[0xfa + i] = h[3];
        HW(0x7e + 2 * i) = (uint16_t)((h[4] << 8 | h[5]) << 1);
        uint16_t ll = (uint16_t)((h[6] << 8 | h[7]) << 1);
        HW(0xbc + 2 * i) = ll < 0x14 ? 0 : ll;
    }
    RD(hdr + 0x119, 1); fp++; RD(hdr + 0x11a, 0x80);
    uint8_t npat = 0, last = (uint8_t)(hdr[0x119] - 1);
    for (uint16_t i = 0; ; i++) { if (hdr[0x11a + i] > npat) npat = hdr[0x11a + i]; if (i == last) break; }
    npat++;
    if (ninst == 31) fp += 4;
    pat = calloc(1, 0x10000);
    uint16_t bytes = (uint16_t)(npat << 10);
    RD(pat, bytes);
    for (uint16_t k = 0, cells = (uint16_t)(npat << 8); ; ) {   /* (cx counts down from npat * 256) */
        uint8_t *p = pat + (uint16_t)(k * 4);
        uint16_t per = (uint16_t)((p[0] << 8 | p[1]) & 0xfff);
        uint8_t note = 0x7f;
        if (per) {
            int lo = 0, hi = 0x23;
            while (hi >= lo) {
                int mid = (lo + hi) >> 1;
                if (per > periods[mid]) lo = mid + 1;
                else if (per < periods[mid]) hi = mid - 1;
                else { note = (uint8_t)(0x17 - mid); break; }
            }
        }
        uint8_t b0 = p[0], b2 = p[2];
        p[1] = (uint8_t)((b0 & 0xf0) | (b2 >> 4));
        p[2] = b2 & 0x0f;
        p[0] = note;
        k++; if (--cells == 0) break;
    }
    for (int i = 0; i <= 0x1e; i++) {
        uint16_t len = HW(0x40 + 2 * i);
        if (!len) continue;
        int8_t *s = calloc(1, 0x10000);
        uint16_t half = len >> 1;
        RD((uint8_t *)s, half);
        for (int j = half - 1; j >= 0; j--) {
            uint8_t b = (uint8_t)s[j];
            s[(uint16_t)(2 * j + 1)] = (int8_t)(uint8_t)(b << 4);
            s[(uint16_t)(2 * j)] = (int8_t)(b & 0xf0);
        }
        if (halve) for (uint16_t j = 0; j < len; j++) s[j] = (int8_t)(s[j] / 2);
        smp[i + 1] = s;
        HW(2 + 2 * i) = (uint16_t)(i + 1);
    }
#undef RD
    free(f);
    loaded = 1;
    return 1;
}

int sb_load_sfx(int id, const char *bank, const char *name)     /* s133d_05f8 */
{
    if (id < 0 || id >= SB_MAX_SFX) return 0;
    uint32_t n; uint8_t *f = vf_load(bank, name, &n);
    if (!f) return 0;
    free(sfx[id]);
    int8_t *s = calloc(1, 0x10000);
    uint16_t size = (uint16_t)n;
    for (uint16_t i = 0; i < size; i++) {
        s[(uint16_t)(2 * i)] = (int8_t)(f[i] & 0xf0);
        s[(uint16_t)(2 * i + 1)] = (int8_t)(uint8_t)(f[i] << 4);
    }
    uint16_t last = (uint16_t)((size - 1) * 2);                  /* bytes 0 .. 2n-2 are XORed */
    for (uint16_t j = 0; ; j++) { s[j] = (int8_t)(s[j] ^ 0x80); if (j == last) break; }
    sfx[id] = s; sfx_end[id] = (uint16_t)(size * 2 + 0x10);
    free(f);
    return 1;
}

/* ---- driver ---- */
static void reset_channels(void)                                 /* s133d_0769 */
{
    for (int i = 0; i < 4; i++) {
        c[i].step = 0x2000; c[i].pspeed = 0; c[i].end = 0; c[i].loopst = 0; c[i].looplen = 0;
        c[i].target = 0; c[i].porta = 0; c[i].slide = 0;
    }
}

static void tables(uint16_t rate)                                /* s133d_050b */
{
    tpreal k = tp_real_div(tp_real_mul(tp_real_const(0x8e, 0, 0), tp_real_const(0x89, 0, 0)), tp_real_from_long(rate));
    for (int n = 0; n < 36; n++)
        note_step[n] = (uint16_t)tp_real_to_long(tp_real_mul(tp_real_const(ratio[n][0], ratio[n][1], ratio[n][2]), k), 1, NULL);
    cconst = (uint32_t)tp_real_to_long(tp_real_mul(k, tp_real_const(0x89, 0, 0x5600)), 1, NULL);
}

static void mix_block(uint8_t *out);
static void voices_clear(void);

static uint8_t pre[2][2048]; static int npre;

void sb_start(int device)                                        /* s133d_0808 */
{
    voices_clear();
    if (device != 2 && device != 3) return;
    uint32_t k = device == 2 ? 0x10 : 8;
    if (!mvol) mvol = &mvol_default;
    mvol_default = 0xff;
    rate_word = (uint16_t)(1000000u / (1000000u / (k << 10)));
    rate_hz = 1000000.0 / (1000000u / (k << 10));
    tables(rate_word);
    blk = (uint16_t)tp_real_to_long(tp_real_div(tp_real_from_long(rate_word), tp_real_const(0x86, 0, 0x4800)), 1, NULL);
    speed = 0xff;
    reset_channels();
    paused = 1;
    npre = 0;
    mix_block(pre[0]); mix_block(pre[1]); npre = 2;
    running = 1;
}

void sb_stop(void)                                               /* s133d_09e5 */
{
    voices_clear();
    if (!running) return;
    for (int i = 0; i < 4; i++) c[i].muted = 1;
    paused = 1;
    running = 0;
}

void sb_mute(int ch, int on) { if (ch >= 0 && ch < 4) c[ch].muted = (uint16_t)(on != 0); }   /* 04a9 / 04bb */

void sb_play(int music_off)                                      /* s133d_0a53 */
{
    if (!loaded) return;
    for (int i = 0; i < 4; i++) c[i].muted = 1;
    speed = 6; counter = 1; ordpos = 0;
    rowptr = (uint16_t)(hdr[0x11a] << 10);
    paused = 0;
    if (!music_off) for (int i = 0; i < 4; i++) c[i].muted = 0;
}

/* Enhanced audio: effects get voices of their own instead of taking over song channel 2 or 3,
 * so a new effect (or the song's next note there) no longer cuts one off, and the song keeps
 * its notes.  At most VOICES at once (the oldest gives way) and two of the same effect (rapid
 * fire would otherwise pile up).  A voice is heard only while the channel it was asked for is
 * (the front-ends mute them all for "music off"). */
#define VOICES 8
static struct { int id, ch; double pos, inc; uint16_t end; uint8_t vol; uint32_t age; } v[VOICES];
static uint32_t v_age;
static void voice_start(int ch, int vol, uint8_t n12, int id)
{
    int pick = -1, same = 0, oldest_same = -1;
    for (int i = 0; i < VOICES; i++)
        if (v[i].id >= 0 && v[i].id == id) { same++; if (oldest_same < 0 || v[i].age < v[oldest_same].age) oldest_same = i; }
    if (same >= 2) pick = oldest_same;
    for (int i = 0; i < VOICES && pick < 0; i++) if (v[i].id < 0) pick = i;
    if (pick < 0) { pick = 0; for (int i = 1; i < VOICES; i++) if (v[i].age < v[pick].age) pick = i; }
    v[pick].id = id; v[pick].ch = ch; v[pick].pos = 0; v[pick].end = sfx_end[id];
    v[pick].vol = (uint8_t)vol; v[pick].age = ++v_age;
    v[pick].inc = (n12 < 36 ? note_step[n12] : 0) / 256.0 * rate_hz / out_rate;
}
static void voices_clear(void) { for (int i = 0; i < VOICES; i++) v[i].id = -1; }

void sb_sfx(int ch, int vol, int pitch, int id)                  /* s133d_0436 */
{
    if (ch < 0 || ch > 3 || id < 0 || id >= SB_MAX_SFX || !sfx[id]) return;
    uint8_t n12 = (uint8_t)(pitch + 12);
    if (hq) { voice_start(ch, vol, n12, id); return; }
    c[ch].frac0 = 0; c[ch].pos = 0; c[ch].src = (uint16_t)(100 + id); c[ch].trig++;
    c[ch].end = sfx_end[id]; c[ch].loopst = 0; c[ch].looplen = 0;
    c[ch].vslide = 0; c[ch].vol = (uint8_t)vol;
    c[ch].step = n12 < 36 ? note_step[n12] : 0;
    c[ch].period = n12 < 36 ? period_of(n12) : 0;
}

/* s133d_0011: volume slide parameter */
static void vslide_set(int ch, uint8_t p) { c[ch].vslide = (p >> 4) ? (int8_t)(p >> 4) : (int8_t)-(p & 0x0f); }

static void row_tick(void)                                       /* s133d_0030 */
{
    uint16_t si = rowptr;
    c[0].vslide = c[1].vslide = c[2].vslide = c[3].vslide = 0;
    brk = 0;
    for (int ch = 0; ch < 4; ch++) {
        c[ch].porta = 0; c[ch].slide = 0;
        uint8_t note = pat[si++];
        if (note != 0x7f) {
            uint8_t n12 = (uint8_t)(note - 0xf4);
            if (pat[(uint16_t)(si + 1)] == 3) c[ch].target = n12 < 36 ? period_of(n12) : 0;
            else {
                c[ch].step = n12 < 36 ? note_step[n12] : 0;
                c[ch].period = n12 < 36 ? period_of(n12) : 0;
            }
        }
        uint8_t ins = pat[si++];
        if (ins) {
            uint16_t b = (uint16_t)(2 * (uint8_t)(ins - 1));
            c[ch].pos = 0; c[ch].src = HW(b + 2); c[ch].trig++;
            c[ch].end = HW(b + 0x40); c[ch].loopst = HW(b + 0x7e); c[ch].looplen = HW(b + 0xbc);
            c[ch].vol = hdr[(uint16_t)((uint8_t)(ins - 1) + 0xfa)];
        }
        uint8_t fx = pat[si++] & 0x0f, p = pat[si++];
        switch (fx) {
        case 1: c[ch].pspeed = (uint16_t)-p; c[ch].slide = 1; break;
        case 2: c[ch].pspeed = p; c[ch].slide = 1; break;
        case 3: c[ch].porta = 1; if (p) c[ch].pspeed = p; break;
        case 5: c[ch].porta = 1; vslide_set(ch, p); break;
        case 0xa: vslide_set(ch, p); break;
        case 0xb: brk = 1; ordpos = (uint8_t)(p - 1); break;
        case 0xc: c[ch].vol = p; break;
        case 0xd: brk = 1; break;
        case 0xf: speed = p; break;
        default: break;
        }
    }
    if (brk) si &= 0xfc00;
    if (!(si & 0x3ff)) {
        uint8_t o = (uint8_t)(ordpos + 1);
        if (o >= hdr[0x119]) { o = 0; looped = 1; }
        ordpos = o;
        si = (uint16_t)(hdr[0x11a + o] << 10);
    }
    rowptr = si;
}

static void effect_tick(void)                                    /* s133d_01c7 */
{
    for (int ch = 0; ch < 4; ch++) {
        int upd = 0;
        if (c[ch].porta) {
            uint16_t cx = c[ch].target, bx = c[ch].period;
            if (bx >= cx) { bx = (uint16_t)(bx - c[ch].pspeed); if ((int16_t)bx < (int16_t)cx) bx = cx; }
            else { bx = (uint16_t)(bx + c[ch].pspeed); if ((int16_t)bx > (int16_t)cx) bx = cx; }
            c[ch].period = bx; upd = 1;
        } else if (c[ch].slide) {
            c[ch].period = (uint16_t)(c[ch].period + c[ch].pspeed); upd = 1;
        }
        if (upd && c[ch].period) {                     /* (the original's DIV faults on 0 / overflow) */
            uint32_t q = cconst / c[ch].period;
            if (q <= 0xffff) c[ch].step = (uint16_t)q;
        }
        int8_t al = c[ch].vslide; uint8_t ah = c[ch].vol;
        if (al) {
            ah = (uint8_t)(ah + al);
            if (al < 0) { if (ah > 0x40) ah = 0; }
            else if (ah > 0x40) ah = 0x40;
            c[ch].vol = ah;
        }
    }
}

static void tick(void)                                           /* s133d_02c5, first part */
{
    if (paused || !loaded) return;
    if (--counter == 0) { row_tick(); counter = speed; }
    else effect_tick();
}

/* s133d_0250 / 028f */
static uint16_t reg_bx, reg_ax;                   /* BX / AX as the previous channel left them */
static void mix_chan(int ch, uint8_t *out, int store)
{
    uint8_t dh = (uint8_t)((c[ch].vol * *mvol) >> 8);
    const int8_t *d = data_of(c[ch].src);
    uint16_t pos = c[ch].pos, end = c[ch].end, n = blk;
    uint8_t frac = (uint8_t)c[ch].frac0, cl = (uint8_t)c[ch].step, chs = (uint8_t)(c[ch].step >> 8);
    int i = 0, guard = 0;
    while (1) {
        if (pos >= end) {
            pos = c[ch].loopst; end = c[ch].looplen;
            if (!end || ++guard > 64) { if (store) memset(out + i, 0x80, (size_t)(n - i)); break; }
            end = (uint16_t)(end + pos);
            continue;
        }
        int8_t s = d ? d[pos] : 0;
        int8_t v = (int8_t)((int16_t)(s * (int8_t)dh) >> 8);
        if (store) out[i] = (uint8_t)(v + 0x80); else out[i] = (uint8_t)(out[i] + v);
        i++;
        unsigned f = frac + cl; frac = (uint8_t)f;
        pos = (uint16_t)(pos + chs + (f >> 8));
        if (i == n) break;
    }
    c[ch].pos = pos; c[ch].end = end; reg_bx = pos; reg_ax = end;
}

static void mix_block(uint8_t *out)
{
    tick();
    if (c[0].muted) {
        memset(out, 0x80, blk);
        c[0].pos = 0; c[0].end = 0; reg_bx = 0; reg_ax = 0;   /* (the loop end of zero length) */
    } else mix_chan(0, out, 1);
    /* a muted channel 1-3 is skipped, but its offset and end are still stored from BX / AX,
       i.e. copied from the channel mixed before it */
    for (int ch = 1; ch < 4; ch++)
        if (!c[ch].muted) mix_chan(ch, out, 0);
        else { c[ch].pos = reg_bx; c[ch].end = reg_ax; }
}

int sb_block_size(void) { return blk; }

/* the next block of the 8-bit stream (blk bytes); 0 if the driver is not running */
int sb_next_block(uint8_t *out)
{
    if (!running) return 0;
    if (npre) { memcpy(out, pre[2 - npre], blk); npre--; return blk; }
    mix_block(out);
    return blk;
}

/* ---- output: Original = the 8-bit stream, linearly resampled; Enhanced = the same replayer
   mixed at the output rate (16-bit, interpolated samples, no per-block fraction reset) ---- */
static uint8_t cur[2048]; static int cur_n, cur_i; static double phase;
static int prev_s;

static void hq_mix(int16_t *outp, int frames)
{
    /* hpos follows each channel's position at the output rate.  A sample (re)start, by the
     * song (in tick) or by a sound effect (sb_sfx, called by the game between our calls),
     * bumps c[].trig: then the position starts over.  (Comparing positions around tick() alone
     * missed the effects: they set pos = 0 outside it, so every effect after the first one on a
     * channel was taken as already finished.) */
    static double hpos[4]; static uint32_t htrig[4];
    static double tick_left;
    for (int f = 0; f < frames; f++) {
        if (tick_left <= 0) {
            tick();
            tick_left += out_rate / 50.0;
            if (c[0].muted) { c[0].pos = 0; c[0].end = 0; hpos[0] = 0; }
        }
        for (int ch = 0; ch < 4; ch++)
            if (c[ch].trig != htrig[ch]) { htrig[ch] = c[ch].trig; hpos[ch] = c[ch].pos; }
        tick_left -= 1;
        int acc = 0;
        for (int ch = 0; ch < 4; ch++) {
            if (c[ch].muted) continue;
            const int8_t *d = data_of(c[ch].src);
            if (hpos[ch] >= c[ch].end) {
                if (!c[ch].looplen) { c[ch].pos = c[ch].end; continue; }
                c[ch].end = (uint16_t)(c[ch].loopst + c[ch].looplen);
                while (hpos[ch] >= c[ch].end) hpos[ch] -= c[ch].looplen;
            }
            uint16_t p = (uint16_t)hpos[ch]; double fr = hpos[ch] - p;
            double s = d ? d[p] * (1 - fr) + d[(uint16_t)(p + 1)] * fr : 0;
            acc += (int)(s * c[ch].vol * *mvol / 64.0 / 255.0 * 64.0);
            hpos[ch] += (c[ch].step / 256.0) * rate_hz / out_rate;
            c[ch].pos = (uint16_t)hpos[ch];
        }
        for (int i = 0; i < VOICES; i++) {
            if (v[i].id < 0) continue;
            const int8_t *d = sfx[v[i].id];
            uint16_t end = v[i].end < sfx_end[v[i].id] ? v[i].end : sfx_end[v[i].id];   /* (reloaded) */
            if (!d || v[i].pos >= end) { v[i].id = -1; continue; }
            uint16_t p = (uint16_t)v[i].pos; double fr = v[i].pos - p;
            double s = d[p] * (1 - fr) + d[(uint16_t)(p + 1 < end ? p + 1 : p)] * fr;
            if (!c[v[i].ch].muted) acc += (int)(s * v[i].vol * *mvol / 255.0);
            v[i].pos += v[i].inc;
        }
        /* more voices can add up past the 8-bit stream's range: round the top off softly */
        int lv = acc, a = lv < 0 ? -lv : lv;
        if (a > 24000) { a = 24000 + (int)(8767.0 * (a - 24000) / (a - 24000 + 8767.0)); lv = lv < 0 ? -a : a; }
        outp[2 * f] = outp[2 * f + 1] = (int16_t)lv;
    }
}

void sb_output_rate(int r) { out_rate = r; }

/* PC speaker (Crt Sound: PIT channel 2 divisor 1234DDh / Hz, a square wave) */
static volatile uint16_t spk_div;                  /* 0 = off */
static double spk_phase;
void sb_speaker(uint16_t hz)
{
    if (!hz) { spk_div = 0; return; }
    uint32_t q = 0x1234ddu / hz;
    spk_div = q > 0xffff || q == 0 ? 0 : (uint16_t)q;  /* (the original's DIV faults below 19 Hz) */
}
static void speaker_add(int16_t *outp, int frames)
{
    uint16_t d = spk_div;
    if (!d) { spk_phase = 0; return; }
    double inc = 1193181.0 / d / out_rate;
    for (int f = 0; f < frames; f++) {
        int v = spk_phase < 0.5 ? 5000 : -5000;
        for (int k = 0; k < 2; k++) {
            int o = outp[2 * f + k] + v;
            outp[2 * f + k] = (int16_t)(o > 32767 ? 32767 : o < -32768 ? -32768 : o);
        }
        spk_phase += inc; spk_phase -= (int)spk_phase;
    }
}

static void sb_render_sb(int16_t *outp, int frames);
void sb_render(int16_t *outp, int frames)
{
    sb_render_sb(outp, frames);
    speaker_add(outp, frames);
}

static void sb_render_sb(int16_t *outp, int frames)
{
    if (!running) { memset(outp, 0, (size_t)frames * 4); return; }
    if (hq) { hq_mix(outp, frames); return; }
    double inc = rate_hz / out_rate;
    for (int f = 0; f < frames; f++) {
        while (phase >= 1.0 || cur_n == 0) {
            if (cur_i >= cur_n) { cur_n = sb_next_block(cur); cur_i = 0; if (!cur_n) { memset(outp + 2 * f, 0, (size_t)(frames - f) * 4); return; } }
            prev_s = ((int)cur[cur_i] - 0x80) << 8; cur_i++;
            if (phase >= 1.0) phase -= 1.0;
        }
        int next = cur_i < cur_n ? ((int)cur[cur_i] - 0x80) << 8 : prev_s;
        int v = (int)(prev_s + (next - prev_s) * phase);
        outp[2 * f] = outp[2 * f + 1] = (int16_t)v;
        phase += inc;
    }
}

/* test support: the channel variables in the original's layout */
void sb_debug(uint16_t *o)
{
    for (int i = 0; i < 4; i++) {
        o[i * 8 + 0] = c[i].pos; o[i * 8 + 1] = c[i].end; o[i * 8 + 2] = c[i].step; o[i * 8 + 3] = c[i].vol;
        o[i * 8 + 4] = c[i].period; o[i * 8 + 5] = c[i].src; o[i * 8 + 6] = c[i].muted; o[i * 8 + 7] = (uint16_t)(c[i].vslide & 0xff);
    }
    o[32] = rowptr; o[33] = ordpos; o[34] = counter; o[35] = speed;
}
const uint8_t *sb_debug_pat(void) { return pat; }
const uint8_t *sb_debug_hdr(void) { return hdr; }
const int8_t *sb_debug_sfx(int id, uint16_t *end) { *end = sfx_end[id]; return sfx[id]; }
void sb_debug_set_tail(int id, const uint8_t *b) { if (sfx[id]) memcpy(sfx[id] + (uint16_t)(sfx_end[id] - 0x10), b, 16); }
/* a freshly loaded driver (tests) */
void sb_reset(void)
{
    voices_clear();
    sb_free_song(); memset(c, 0, sizeof c); paused = 1; speed = counter = ordpos = brk = looped = 0;
    rowptr = 0; running = 0; npre = 0; reg_bx = reg_ax = 0;
}
/* tests: what lies around a sample in the original's memory (out-of-range reads) */
void sb_debug_fill_src(uint16_t src, const uint8_t *seg64k)
{
    int8_t *d = (int8_t *)data_of(src);
    if (d) memcpy(d, seg64k, 0x10000);
}
const int8_t *sb_debug_data(uint16_t src) { return data_of(src); }
