/* Unit 14DC ("bank" files): every game file lives PKWARE-imploded in a BNK archive (HARRY.-0,
 * MAPS.-0, SFX.-0, ...).  The original decompresses the requested entry to a temp file PARRY.$$$
 * and then reads it with BlockRead; the port decompresses into memory.  The unit's observable DS
 * state is kept: DS:F9BA eof flag, DS:F9DA size, DS:FAEC open, DS:FAED "file mode". */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "mem.h"
#include "files.h"
#include "dcl.h"
#include "vf.h"
#include "units.h"
#include "sys.h"

static uint8_t *vbuf; static uint32_t vlen, vpos;
void (*vf_fatal_hook)(const char *msg);
uint8_t *(*vf_override_hook)(const char *name, uint32_t *size);

static void fatal(const char *msg)
{
    if (vf_fatal_hook) vf_fatal_hook(msg);
    fprintf(stderr, "%s\n", msg); exit(1);
}

/* the bank name is the Pascal string at DS:F9DE */
static void bank_name(char *out)
{
    uint8_t n = B(U.vf_bank); memcpy(out, LP(DSEG, (uint16_t)(U.vf_bank + 1)), n); out[n] = 0;
}

/* load entry `name` of a bank into a malloc'ed buffer; returns NULL if absent */
uint8_t *vf_load(const char *bank, const char *name, uint32_t *size)
{
    if (vf_override_hook) { uint8_t *d = vf_override_hook(name, size); if (d) return d; }
    FILE *f = fs_open(bank, "rb");
    if (!f) return NULL;
    uint8_t h[26];
    while (fread(h, 1, 26, f) == 26) {
        uint32_t packed = h[18] | h[19] << 8 | h[20] << 16 | (uint32_t)h[21] << 24;
        uint32_t unpacked = h[22] | h[23] << 8 | h[24] << 16 | (uint32_t)h[25] << 24;
        uint8_t n = h[5] > 12 ? 12 : h[5];
        int match = strlen(name) == n;
        for (int i = 0; match && i < n; i++) if (toupper((unsigned char)name[i]) != h[6 + i]) match = 0;
        if (match) {
            uint8_t *in = malloc(packed ? packed : 1), *out = malloc(unpacked ? unpacked : 1);
            size_t got = fread(in, 1, packed, f), prod = 0;
            fclose(f);
            if (got != packed || dcl_explode(in, packed, out, unpacked, &prod) != 0) { free(in); free(out); return NULL; }
            free(in);
            *size = unpacked;
            return out;
        }
        fseek(f, (long)packed, SEEK_CUR);
    }
    fclose(f);
    return NULL;
}

/* s14dc_01d3: open `name` (Pascal string far ptr) in the current bank */
void vf_open(uint32_t pname)
{
    char name[256], bank[256];
    uint8_t n = *FP(pname); memcpy(name, FP(pname) + 1, n); name[n] = 0;
    for (char *p = name; *p; p++) *p = (char)toupper((unsigned char)*p);
    bank_name(bank);
    free(vbuf); vbuf = NULL;
    vbuf = vf_load(bank, name, &vlen);
    if (!vbuf) {
        FILE *f = fs_open(bank, "rb");
        char msg[300];
        if (!f) snprintf(msg, sizeof msg, "%s bank does not exist. (2)", bank);
        else { fclose(f); snprintf(msg, sizeof msg, "File not found in bank: %s", name); }
        fatal(msg);
    }
    vpos = 0;
    W(g_sys.tmp) = 0x89b8;          /* the original's GetMem for the implode work area */
    B(U.vf_disk) = 1; B(U.vf_eof) = 0; DW(U.vf_size) = vlen; B(U.vf_open) = 1;
}

/* s14dc_044d: read up to n bytes; returns the count; sets DS:F9BA at end of file */
uint16_t vf_read(uint32_t dst, uint16_t n)
{
    B(U.vf_eof) = 0;
    uint32_t avail = vpos < vlen ? vlen - vpos : 0;
    uint16_t k = (uint16_t)(n < avail ? n : avail);
    if (k) memcpy(FP(dst), vbuf + vpos, k);       /* callers never cross a segment end */
    vpos += k;
    if (vpos >= vlen) B(U.vf_eof) = 1;
    return k;
}
/* ReadLn from the open bank entry (front-end bank unit): characters up to LF, CR dropped, at most
 * 255 kept; `out` gets a C string */
size_t vf_readln(char *out)
{
    size_t n = 0; uint8_t c = 0;
    while (!B(U.vf_eof) && c != 0x0a) {
        vf_read(SCRATCH(0x7f0), 1); c = *FP(SCRATCH(0x7f0));
        if (c != 0x0d) { if (n < 255) out[n++] = (char)c; }
        else { vf_read(SCRATCH(0x7f0), 1); c = *FP(SCRATCH(0x7f0)); }
    }
    out[n] = 0;
    return n;
}
void vf_seek(uint32_t pos) { vpos = pos; }               /* s14dc_03cc */
void vf_skip(int16_t d) { vpos = (uint32_t)((int32_t)vpos + d); }   /* s14dc_0400 */
void vf_close(void) { B(U.vf_open) = 0; }                  /* s14dc_04f7 */
uint32_t vf_pos(void) { return vpos; }
