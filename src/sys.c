/* Turbo Pascal 7 System unit routines the game logic depends on (exact semantics). */
#include "mem.h"
#include "sys.h"
#include <string.h>
#include <ctype.h>

/* System unit variables: their DS addresses depend on the module (HARRY5 values by default) */
sys_layout g_sys = { 0x1820, 0x1848, 0xff28 };
#define RandSeed DW(g_sys.rand)    /* LongInt */

/* System NextRand: RandSeed := RandSeed * $08088405 + 1 */
static void next_rand(void) { RandSeed = RandSeed * 0x08088405u + 1u; }

/* System.Random(range: Word): Word = high word of (RandSeed * range) after stepping. */
uint16_t tp_random(uint16_t range)
{
    next_rand();
    return (uint16_t)(((uint64_t)RandSeed * range) >> 32);
}

/* ---------------------------------------------------------------- TP7 heap manager (exact)
 * HeapOrg DS:1820, HeapPtr DS:1824, HeapEnd DS:1828, FreeList DS:182C (head pseudo-record).
 * Free record: +0 next (far ptr), +4 size bytes (0..15), +6 size paragraphs.  Pointers normalised
 * (offset < 16), sizes rounded to 8.  The list is address-ordered and ends at HeapPtr. */
#define HeapPtrO W(g_sys.heap + 4)
#define HeapPtrS W(g_sys.heap + 6)
#define HeapEndO W(g_sys.heap + 8)
#define HeapEndS W(g_sys.heap + 10)
#define FREELIST (uint16_t)(g_sys.heap + 12)

static inline uint16_t *fw(uint16_t s, uint16_t o, int k) { return (uint16_t *)LP(s, (uint16_t)(o + k)); }

/* normalised add of (paras:bytes) to a pointer seg:off; returns seg in *s, off in *o */
static inline void nadd(uint16_t *s, uint16_t *o, uint16_t paras, uint16_t bytes)
{
    uint16_t ax = (uint16_t)(*o + bytes), dx = (uint16_t)(*s + paras);
    uint8_t al = (uint8_t)ax;
    if (al >= 0x10) dx++;           /* add al,0F0h ; adc dx,0 ; and al,0Fh */
    *o = (uint16_t)((ax & 0xff00) | (al & 0x0f));
    *s = dx;
}
static inline void norm_size(uint16_t size, uint16_t *paras, uint16_t *bytes)
{
    uint32_t t = (uint32_t)size + 7;          /* add ax,7 ; rcr keeps the carry */
    *paras = (uint16_t)(t >> 4);
    *bytes = (uint16_t)(t & 8);
}

uint32_t tp_getmem(uint16_t size)
{
    if (size == 0) return 0;
    W(g_sys.tmp) = size;                                      /* System temp: requested size */
    for (;;) {
        uint16_t paras, bytes; norm_size(size, &paras, &bytes);
        uint16_t ps = DSEG, po = FREELIST;                 /* prev record */
        for (;;) {
            uint16_t no = *fw(ps, po, 0), ns = *fw(ps, po, 2);
            if (ns == HeapPtrS) {                           /* allocate from the top */
                uint16_t es = ns, eo = no;
                nadd(&es, &eo, paras, bytes);
                if (es < HeapEndS || (es == HeapEndS && eo <= HeapEndO)) {
                    HeapPtrO = eo; HeapPtrS = es;
                    *fw(ps, po, 0) = eo; *fw(ps, po, 2) = es;
                    return ((uint32_t)ns << 16) | no;      /* HeapError(0) notification: default no-op */
                }
                tp_runerror(203);
            }
            uint16_t bp_ = *fw(ns, no, 6), bb = *fw(ns, no, 4);
            if (paras < bp_ || (paras == bp_ && bytes <= bb)) {
                uint16_t nxo = *fw(ns, no, 0), nxs = *fw(ns, no, 2);
                if (paras == bp_ && bytes == bb) {
                    *fw(ps, po, 0) = nxo; *fw(ps, po, 2) = nxs;
                } else {
                    uint16_t rb = (uint16_t)(bb - bytes), rp = (uint16_t)(bp_ - paras - (bb < bytes));
                    rb &= 0xf;
                    uint16_t rs = ns, ro = no; nadd(&rs, &ro, paras, bytes);
                    *fw(rs, ro, 0) = nxo; *fw(rs, ro, 2) = nxs; *fw(rs, ro, 4) = rb; *fw(rs, ro, 6) = rp;
                    *fw(ps, po, 0) = ro; *fw(ps, po, 2) = rs;
                }
                return ((uint32_t)ns << 16) | no;
            }
            ps = ns; po = no;
        }
    }
}

/* System 047d helper: link/merge record cur (bs:bc) with following block nxt (ds_:ax_) */
static void heap_link(uint16_t bs, uint16_t bc, uint16_t nxs, uint16_t nxo)
{
    uint16_t es = bs, eo = bc;
    nadd(&es, &eo, *fw(bs, bc, 6), *fw(bs, bc, 4));
    if (es == nxs && eo == nxo) {
        if (nxs == HeapPtrS && nxo == HeapPtrO) { HeapPtrO = bc; HeapPtrS = bs; return; }
        uint16_t n0 = *fw(nxs, nxo, 0), n2 = *fw(nxs, nxo, 2), sb = *fw(nxs, nxo, 4), sp = *fw(nxs, nxo, 6);
        *fw(bs, bc, 0) = n0; *fw(bs, bc, 2) = n2;
        uint16_t ts = sp, to = sb;           /* (sizes add like pointers) */
        nadd(&ts, &to, *fw(bs, bc, 6), *fw(bs, bc, 4));
        *fw(bs, bc, 4) = to; *fw(bs, bc, 6) = ts;
        return;
    }
    *fw(bs, bc, 0) = nxo; *fw(bs, bc, 2) = nxs;
}

void tp_freemem(uint32_t p, uint16_t size)
{
    uint16_t cs_ = (uint16_t)(p >> 16), co = (uint16_t)p;
    if (size == 0) return;
    if (co & 0xfff7) goto bad;
    if (cs_ < W(g_sys.heap + 2) || (cs_ == W(g_sys.heap + 2) && co < W(g_sys.heap))) goto bad;
    if (cs_ > HeapPtrS || (cs_ == HeapPtrS && co >= HeapPtrO)) goto bad;
    uint16_t paras, bytes; norm_size(size, &paras, &bytes);
    *fw(cs_, co, 4) = bytes; *fw(cs_, co, 6) = paras;
    uint16_t ps = DSEG, po = FREELIST, ns, no;
    for (;;) {
        no = *fw(ps, po, 0); ns = *fw(ps, po, 2);
        if (cs_ > ns || (cs_ == ns && co > no)) { ps = ns; po = no; continue; }
        if (cs_ == ns && co == no) goto bad;
        break;
    }
    heap_link(cs_, co, ns, no);
    heap_link(ps, po, cs_, co);
    return;
bad:
    tp_runerror(204);
}

/* Mark / Release (TP7): Release also empties the free list (FreeList := HeapPtr) */
void tp_mark(uint16_t var) { W(var) = HeapPtrO; W(var + 2) = HeapPtrS; }
void tp_release(uint16_t var)
{
    HeapPtrO = W(var); HeapPtrS = W(var + 2);
    W(FREELIST) = HeapPtrO; W(FREELIST + 2) = HeapPtrS;
}

uint32_t tp_maxavail(void)
{
    uint16_t ax = (uint16_t)(HeapEndO - HeapPtrO);
    uint16_t dx = (uint16_t)(HeapEndS - HeapPtrS - (HeapEndO < HeapPtrO));
    ax &= 0xf;
    uint16_t di = HeapPtrS, so = W(FREELIST), ss = W(FREELIST + 2);
    while (ss != di) {
        uint16_t bp_ = *fw(ss, so, 6), bb = *fw(ss, so, 4);
        if (!(dx > bp_ || (dx == bp_ && ax >= bb))) { ax = bb; dx = bp_; }
        uint16_t n0 = *fw(ss, so, 0), n2 = *fw(ss, so, 2); so = n0; ss = n2;
    }
    return ((uint32_t)dx << 4) + ax;
}

#include <stdio.h>
#include <stdlib.h>
void (*tp_runerror_hook)(int code);
void tp_runerror(int code)
{
    if (tp_runerror_hook) tp_runerror_hook(code);
    fprintf(stderr, "Runtime error %d\n", code);
    exit(code);
}

/* store a C string as a Pascal string (length byte + chars), truncated to max */
void tp_strstore(uint16_t dst, const char *s, uint8_t max)
{
    size_t n = strlen(s); if (n > max) n = max;
    B(dst) = (uint8_t)n; memcpy(DSP(dst + 1), s, n);
}

#include <stdio.h>
/* Str(v:0, s) for a LongInt into a Pascal string at far ptr (max 255) */
void tp_str_long(int32_t v, uint32_t dst, uint8_t max)
{
    char buf[16]; int n = snprintf(buf, sizeof buf, "%ld", (long)v);
    if (n > max) n = max;
    uint8_t *d = FP(dst); d[0] = (uint8_t)n; memcpy(d + 1, buf, (size_t)n);
}
/* Pascal string helpers on far pointers */
void tp_pstr_store(uint32_t dst, const uint8_t *src, uint8_t max)
{
    uint8_t n = src[0] > max ? max : src[0];
    uint8_t tmp[256]; tmp[0] = n; memcpy(tmp + 1, src + 1, n);
    memcpy(FP(dst), tmp, (size_t)n + 1);
}

/* SYS_Halt: the platform layer installs a hook that unwinds to the module chainer */
void (*tp_halt_hook)(int code);
void tp_halt(int code)
{
    if (tp_halt_hook) tp_halt_hook(code);
    exit(code);
}

/* ---- platform services used by blocking UI code (busy-wait loops in the original) ---- */
void (*tp_idle_hook)(void);           /* pump events, run due timer ticks, present */
int  (*tp_readkey_hook)(void);        /* Crt.ReadKey */
int  (*tp_keypressed_hook)(void);     /* Crt.KeyPressed */
void (*tp_delay_hook)(uint16_t ms);   /* Crt.Delay */
void tp_idle(void) { if (tp_idle_hook) tp_idle_hook(); }
uint8_t tp_readkey(void) { return tp_readkey_hook ? (uint8_t)tp_readkey_hook() : 0x1b; }
uint8_t tp_keypressed(void) { return tp_keypressed_hook ? (uint8_t)tp_keypressed_hook() : 0; }
void tp_delay(uint16_t ms) { if (tp_delay_hook) tp_delay_hook(ms); }

/* command line (ParamCount / ParamStr), set by the platform */
int tp_argc; char **tp_argv;
/* s0463_0000: is `word` (upper case) one of the command-line parameters (case-insensitive)? */
int tp_has_param(const char *word)
{
    for (int i = 1; i < tp_argc; i++) {
        const char *a = tp_argv[i]; size_t n = strlen(a);
        if (n > 255) n = 255;
        if (n != strlen(word)) continue;
        size_t k = 0; while (k < n && toupper((unsigned char)a[k]) == word[k]) k++;
        if (k == n) return 1;
    }
    return 0;
}

/* MemAvail (s16d2_02e7 -> helper 02FCh): free bytes above HeapPtr plus every free-list block */
uint32_t tp_memavail(void)
{
    uint32_t paras = (uint16_t)(HeapEndS - HeapPtrS - (HeapEndO < HeapPtrO));
    uint32_t bytes = (uint16_t)(HeapEndO - HeapPtrO) & 0xf;
    uint16_t di = HeapPtrS, so = W(FREELIST), ss = W(FREELIST + 2);
    while (ss != di) {
        paras += *fw(ss, so, 6); bytes += *fw(ss, so, 4);
        uint16_t n0 = *fw(ss, so, 0), n2 = *fw(ss, so, 2); so = n0; ss = n2;
    }
    return paras * 16 + bytes;
}
