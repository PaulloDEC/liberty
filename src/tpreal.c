/* Turbo Pascal 6-byte Real arithmetic, transcribed from the TP7 RTL (HARRY5 seg 16d2) so that
 * results round exactly like the original.  A Real is held as in the RTL: AX (AL = exponent,
 * AH = lowest mantissa byte), BX, DX (bit 15 = sign). */
#include <stdint.h>
#include "tpreal.h"

#define C16(x) ((uint16_t)(x))

static tpreal zero(void) { tpreal r = { 0, 0, 0 }; return r; }

/* common tail (.118d): round at bit 7 of AX, renormalise, pack exponent/sign */
static tpreal finish(uint16_t ax, uint16_t bx, uint16_t dx, uint16_t cx)
{
    uint32_t t = (uint32_t)ax + 0x80; ax = C16(t);
    t = (uint32_t)bx + (t >> 16); bx = C16(t);
    t = (uint32_t)dx + (t >> 16); dx = C16(t);
    if (t >> 16) { dx = C16((dx >> 1) | 0x8000); cx++; }
    if ((cx >> 8) & 0x40) return zero();
    cx++;
    tpreal r;
    r.ax = C16((ax & 0xff00) | (cx & 0xff));
    r.bx = bx;
    r.dx = C16(dx ^ (cx & 0xff00));
    return r;
}

tpreal tp_real_mul(tpreal a, tpreal b)          /* s16d2_10ac */
{
    if ((a.ax & 0xff) == 0 || (b.ax & 0xff) == 0) return zero();
    uint16_t ax = a.ax, bx = a.bx, bp = a.dx, cx = b.ax, si = b.bx, di = b.dx;
    uint16_t dx = C16((a.dx ^ b.dx) & 0x8000);
    uint16_t s = C16((dx & 0xff) | 0) ; (void)s;
    /* xchg al,dl ; add dl,cl ; adc dh,al */
    uint8_t al = (uint8_t)dx, dl = (uint8_t)ax, dh = (uint8_t)(dx >> 8);
    uint16_t sum = (uint16_t)dl + (uint8_t)cx; dl = (uint8_t)sum; dh = (uint8_t)(dh + al + (sum >> 8));
    ax = C16((ax & 0xff00) | al);
    dx = C16((dh << 8) | dl);
    cx = C16((cx & 0xff00) | al);
    bp |= 0x8000; di |= 0x8000;
    uint16_t expw = dx;
    uint16_t rax, rbx, rdx;
    int shortpath = 0;
    if ((ax >> 8) == 0 && bx == 0) shortpath = 1;
    else if ((cx >> 8) == 0 && si == 0) {
        uint16_t t; t = cx; cx = ax; ax = t; t = si; si = bx; bx = t; t = di; di = bp; bp = t;
        shortpath = 1;
    }
    if (shortpath) {
        uint32_t p = (uint32_t)cx * bp; uint16_t b2 = C16(p >> 16);
        p = (uint32_t)si * bp; uint32_t q = (uint32_t)b2 + C16(p); b2 = C16(q);
        uint16_t d2 = C16((p >> 16) + (q >> 16));
        uint16_t c2 = d2;
        p = (uint32_t)di * bp; q = (uint32_t)C16(p) + c2;
        uint16_t a2 = C16(q); d2 = C16((p >> 16) + (q >> 16));
        rax = b2; rbx = a2; rdx = d2;           /* xchg bx,ax */
    } else {
        uint16_t m[6] = { ax, bx, bp, cx, si, di };   /* [bp+0..0xa] */
        uint16_t SI, DI, BX, AX, DX; uint32_t p, t;
#define ADD3(lo, mid, hi, v, w) do { t = (uint32_t)lo + (v); lo = C16(t); t = (uint32_t)mid + (w) + (t >> 16); mid = C16(t); hi = C16(hi + (t >> 16)); } while (0)
        SI = C16((uint16_t)(m[0] >> 8) * (uint16_t)(m[3] >> 8)); DI = 0; BX = 0;
        p = (uint32_t)m[0] * m[4]; ADD3(SI, DI, BX, C16(p), C16(p >> 16));
        p = (uint32_t)m[1] * m[3]; ADD3(SI, DI, BX, C16(p), C16(p >> 16));
        SI = 0;
        p = (uint32_t)m[0] * m[5]; ADD3(DI, BX, SI, C16(p), C16(p >> 16));
        p = (uint32_t)m[1] * m[4]; ADD3(DI, BX, SI, C16(p), C16(p >> 16));
        p = (uint32_t)m[2] * m[3]; ADD3(DI, BX, SI, C16(p), C16(p >> 16));
        DI = 0;
        p = (uint32_t)m[1] * m[5]; ADD3(BX, SI, DI, C16(p), C16(p >> 16));
        p = (uint32_t)m[2] * m[4]; ADD3(BX, SI, DI, C16(p), C16(p >> 16));
        p = (uint32_t)m[2] * m[5]; t = (uint32_t)C16(p) + SI; AX = C16(t); DX = C16((p >> 16) + DI + (t >> 16));
#undef ADD3
        rax = BX; rbx = AX; rdx = DX;           /* xchg bx,ax */
    }
    cx = expw;
    if (!(rdx & 0x8000)) {
        rdx = C16((rdx << 1) | (rbx >> 15)); rbx = C16((rbx << 1) | (rax >> 15)); rax = C16(rax << 1); cx--;
    }
    cx = C16(cx - 0x8081);
    return finish(rax, rbx, rdx, cx);
}

tpreal tp_real_div(tpreal a, tpreal b)          /* s16d2_11af (b != 0) */
{
    if ((a.ax & 0xff) == 0) return zero();
    uint16_t bp = a.dx | 0x8000, bx = a.bx, di = b.dx | 0x8000, si = b.bx;
    uint8_t ah = (uint8_t)(a.ax >> 8), ch = (uint8_t)(b.ax >> 8);
    uint16_t dx = C16((a.dx ^ b.dx) & 0x8000);
    uint8_t dl = (uint8_t)a.ax, dh = (uint8_t)(dx >> 8);
    int16_t diff = (int16_t)dl - (uint8_t)b.ax; dl = (uint8_t)diff; dh = (uint8_t)(dh - (diff < 0));
    uint16_t expw = C16((dh << 8) | dl);
    uint16_t words[3]; int nw = 0;
    int al = 2; uint16_t q = 1; int cf;
    /* A = bp:bx:ah, B = di:si:ch */
    for (;;) {
        /* .11d0 compare */
        int lt;
        if (bp != di) lt = bp < di; else if (bx != si) lt = bx < si; else lt = ah < ch;
        if (!lt) {
            int32_t t = (int32_t)ah - ch; ah = (uint8_t)t; int br = t < 0;
            t = (int32_t)bx - si - br; bx = C16(t); br = t < 0;
            bp = C16(bp - di - br);
        }
        cf = lt;
    rcl:
        {   int out = q >> 15; q = C16((q << 1) | cf);
            if (out) {
                /* .11f7 */
                al--;
                if (al < 0) break;
                words[nw++] = q;
                q = 1;
                if (al == 0) q = 0x40;
            }
        }
        /* .11e6 shift A left */
        {   int c1 = ah >> 7; ah = (uint8_t)(ah << 1);
            int c2 = bx >> 15; bx = C16((bx << 1) | c1);
            int c3 = bp >> 15; bp = C16((bp << 1) | c2);
            if (c3) {
                int32_t t = (int32_t)ah - ch; ah = (uint8_t)t; int br = t < 0;
                t = (int32_t)bx - si - br; bx = C16(t); br = t < 0;
                bp = C16(bp - di - br);
                cf = 0; goto rcl;
            }
        }
    }
    uint16_t rax = C16(q << 6), rbx = words[1], rdx = words[0], cx = expw;
    rax = C16(~rax); rbx = C16(~rbx); rdx = C16(rdx ^ 0xffff);
    if (!(rdx & 0x8000)) {
        rdx = C16((rdx << 1) | (rbx >> 15)); rbx = C16((rbx << 1) | (rax >> 15)); rax = C16(rax << 1); cx--;
    }
    cx = C16(cx + 0x8080);
    return finish(rax, rbx, rdx, cx);
}

tpreal tp_real_from_long(int32_t v)             /* s16d2_1250 */
{
    uint16_t ax = C16(v), dx = C16((uint32_t)v >> 16);
    if ((ax | dx) == 0) return zero();
    uint8_t ch = (uint8_t)(dx >> 8);
    if (dx & 0x8000) { uint32_t n = (uint32_t)(-(int64_t)v); ax = C16(n); dx = C16(n >> 16); }
    uint16_t bx = ax; ax = 0xa0;
    if (dx == 0) {
        dx = bx; bx = 0; ax = (ax & 0xff00) | 0x90;
        if ((dx >> 8) == 0) { dx = C16(dx << 8); ax = (ax & 0xff00) | 0x88; }
    }
    while (!(dx & 0x8000)) { ax = C16((ax & 0xff00) | (uint8_t)(ax - 1)); uint32_t t = ((uint32_t)dx << 16 | bx) << 1; bx = C16(t); dx = C16(t >> 16); }
    if (!(ch & 0x80)) dx &= 0x7fff;
    tpreal r = { ax, bx, dx }; return r;
}

/* s16d2_128c with CH = 1 (Round) or 0 (Trunc); *err set on overflow */
int32_t tp_real_to_long(tpreal r, int round, int *err)
{
    uint16_t ax = r.bx, bx = r.ax, dx = r.dx;  /* xchg bx,ax */
    if (err) *err = 0;
    int cl = 0xa0 - (bx & 0xff);
    if (cl < 0) { if (err) *err = 1; return 0; }
    uint8_t bl = (uint8_t)(dx >> 8), bh = (uint8_t)(bx >> 8);
    dx |= 0x8000;
    if (cl >= 0x20) {
        if (cl != 0x20) return 0;
        bh = (uint8_t)(dx >> 8); ax = 0; dx = 0;
    } else {
        if (cl >= 0x10) { bh = (uint8_t)(ax >> 8); ax = dx; dx = 0; cl -= 0x10; }
        if (cl >= 8) { bh = (uint8_t)ax; ax = C16((ax >> 8) | (dx << 8)); dx = C16(dx >> 8); cl -= 8; }
        while (cl--) { bh = (uint8_t)((bh >> 1) | ((ax & 1) << 7)); ax = C16((ax >> 1) | (dx << 15)); dx >>= 1; }
    }
    if (round) {
        int c = bh >> 7;
        uint32_t t = (uint32_t)ax + c; ax = C16(t); t = (uint32_t)dx + (t >> 16); dx = C16(t);
        if (t >> 16) { if (err) *err = 1; return 0; }
    }
    if ((ax | dx) == 0) return 0;
    uint32_t v = ((uint32_t)dx << 16) | ax;
    if (bl & 0x80) v = (uint32_t)(-(int64_t)v);
    if (err && (((bl ^ (uint8_t)(v >> 24)) & 0x80))) *err = 1;
    return (int32_t)v;
}

tpreal tp_real_const(uint16_t cx, uint16_t si, uint16_t di) { tpreal r = { cx, si, di }; return r; }

/* test entry: op 0 mul, 1 div, 2 from_long (in[0..1] = lo, hi), 3 round, 4 trunc */
void tpr_test(int op, const uint16_t *in, uint16_t *out)
{
    tpreal a = { in[0], in[1], in[2] }, b = { in[3], in[4], in[5] }, r = { 0, 0, 0 };
    int err = 0; int32_t v;
    switch (op) {
    case 0: r = tp_real_mul(a, b); break;
    case 1: r = tp_real_div(a, b); break;
    case 2: r = tp_real_from_long((int32_t)((uint32_t)in[1] << 16 | in[0])); break;
    case 3: case 4: v = tp_real_to_long(a, op == 3, &err); r.ax = (uint16_t)v; r.dx = (uint16_t)((uint32_t)v >> 16); r.bx = (uint16_t)err; break;
    }
    out[0] = r.ax; out[1] = r.bx; out[2] = r.dx;
}
