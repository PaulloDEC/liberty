/* PKWARE Data Compression Library "implode" decompressor (explode).
 * Written for the Halloween Harry / Alien Carnage port; algorithm as
 * documented by Mark Adler's blast.c. */
#include "dcl.h"
#include <string.h>

#define MAXBITS 13

typedef struct { const uint8_t *in; size_t inlen, inpos; uint32_t bitbuf; int bitcnt;
                 uint8_t *out; size_t outlen, outpos; int err; } St;
typedef struct { short count[MAXBITS + 1]; short symbol[256]; } Huff;

static int bits(St *s, int need) {
    uint32_t val = s->bitbuf;
    while (s->bitcnt < need) {
        if (s->inpos >= s->inlen) { s->err = 1; return 0; }
        val |= (uint32_t)s->in[s->inpos++] << s->bitcnt;
        s->bitcnt += 8;
    }
    s->bitbuf = val >> need; s->bitcnt -= need;
    return (int)(val & ((1u << need) - 1));
}

static int decode(St *s, const Huff *h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= MAXBITS; len++) {
        code |= bits(s, 1) ^ 1;
        int count = h->count[len];
        if (code < first + count) return h->symbol[index + (code - first)];
        index += count; first += count; first <<= 1; code <<= 1;
    }
    s->err = 2; return 0;
}

static void construct(Huff *h, const uint8_t *rep, int n) {
    short length[256]; int symbol = 0;
    do { int len = *rep++; int left = (len >> 4) + 1; len &= 15;
         do length[symbol++] = (short)len; while (--left); } while (--n);
    n = symbol;
    memset(h->count, 0, sizeof h->count);
    for (symbol = 0; symbol < n; symbol++) h->count[length[symbol]]++;
    short offs[MAXBITS + 1]; offs[1] = 0;
    for (int len = 1; len < MAXBITS; len++) offs[len + 1] = offs[len] + h->count[len];
    for (symbol = 0; symbol < n; symbol++)
        if (length[symbol]) h->symbol[offs[length[symbol]]++] = (short)symbol;
}

static const uint8_t litlen[] = {
    11, 124, 8, 7, 28, 7, 188, 13, 76, 4, 10, 8, 12, 10, 12, 10, 8, 23, 8,
    9, 7, 6, 7, 8, 7, 6, 55, 8, 23, 24, 12, 11, 7, 9, 11, 12, 6, 7, 22, 5,
    7, 24, 6, 11, 9, 6, 7, 22, 7, 11, 38, 7, 9, 8, 25, 11, 8, 11, 9, 12,
    8, 12, 5, 38, 5, 38, 5, 11, 7, 5, 6, 21, 6, 10, 53, 8, 7, 24, 10, 27,
    44, 253, 253, 253, 252, 252, 252, 13, 12, 45, 12, 45, 12, 61, 12, 45,
    44, 173};
static const uint8_t lenlen[] = {2, 35, 36, 53, 38, 23};
static const uint8_t distlen[] = {2, 20, 53, 230, 247, 151, 248};
static const short base[16] = {3, 2, 4, 5, 6, 7, 8, 9, 10, 12, 16, 24, 40, 72, 136, 264};
static const char extra[16] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8};

static Huff litcode, lencode, distcode; static int built;

int dcl_explode(const uint8_t *in, size_t inlen, uint8_t *out, size_t outlen, size_t *produced) {
    if (!built) {
        construct(&litcode, litlen, sizeof litlen);
        construct(&lencode, lenlen, sizeof lenlen);
        construct(&distcode, distlen, sizeof distlen);
        built = 1;
    }
    St s = { in, inlen, 0, 0, 0, out, outlen, 0, 0 };
    int lit = bits(&s, 8); if (lit > 1) return -1;
    int dict = bits(&s, 8); if (dict < 4 || dict > 6) return -2;
    for (;;) {
        if (s.err) return -3;
        if (bits(&s, 1)) {
            int sym = decode(&s, &lencode);
            int len = base[sym] + bits(&s, extra[sym]);
            if (len == 519) break;
            int sh = len == 2 ? 2 : dict;
            size_t dist = ((size_t)decode(&s, &distcode) << sh) + bits(&s, sh) + 1;
            if (s.err) return -3;
            if (dist > s.outpos) return -4;
            while (len--) { if (s.outpos >= outlen) return -5; out[s.outpos] = out[s.outpos - dist]; s.outpos++; }
        } else {
            int c = lit ? decode(&s, &litcode) : bits(&s, 8);
            if (s.err) return -3;
            if (s.outpos >= outlen) return -5;
            out[s.outpos++] = (uint8_t)c;
        }
    }
    if (produced) *produced = s.outpos;
    return 0;
}
