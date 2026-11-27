/* bnkx: extract a Halloween Harry/Alien Carnage .BNK (-0) archive. */
#include "../src/dcl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: bnkx archive outdir\n"); return 1; }
    FILE *f = fopen(argv[1], "rb"); if (!f) return 1;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n); fread(d, 1, n, f); fclose(f);
    long p = 0; int bad = 0, cnt = 0;
    while (p < n) {
        if (memcmp(d + p, "\x04-ID-", 5)) { fprintf(stderr, "bad sig at %ld\n", p); return 2; }
        char name[13] = {0}; memcpy(name, d + p + 6, d[p + 5] > 12 ? 12 : d[p + 5]);
        uint32_t sz = d[p+18] | d[p+19]<<8 | d[p+20]<<16 | (uint32_t)d[p+21]<<24;
        uint32_t us = d[p+22] | d[p+23]<<8 | d[p+24]<<16 | (uint32_t)d[p+25]<<24;
        uint8_t *o = malloc(us + 1); size_t got = 0;
        int r = dcl_explode(d + p + 26, sz, o, us, &got);
        char path[512]; snprintf(path, sizeof path, "%s/%s", argv[2], name);
        FILE *g = fopen(path, "wb"); fwrite(o, 1, got, g); fclose(g);
        if (r || got != us) { printf("%-12s ERR %d got %zu of %u\n", name, r, got, us); bad++; }
        free(o); p += 26 + sz; cnt++;
    }
    printf("%s: %d files, %d errors\n", argv[1], cnt, bad);
    return bad != 0;
}
