/* Start-up of the HARRY5 module for the port: the original's load image (from the user's own
 * HARRY5.-0) is placed in MEM exactly as DOS would load it, so DGROUP's initialised data (typed
 * constants, tables) is the original's; then the Turbo Pascal heap is set up as System's
 * initialisation does.  Load segment 0114h, i.e. the layout of the reference emulator runs. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mem.h"
#include "files.h"
#include "h5boot.h"
#include "units.h"
#include "sys.h"

#define H5_BASE   0x0114
#define H5_DGROUP 0x1835
#define H5_HEAPORG 0x2d3c                /* SS + 16K stack */

int h5_boot(void)
{
    FILE *f = fs_open("HARRY5.-0", "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc((size_t)n);
    if (fread(d, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(d); return 0; }
    fclose(f);
    uint16_t lastp = d[2] | d[3] << 8, npages = d[4] | d[5] << 8, nrel = d[6] | d[7] << 8, hdr = d[8] | d[9] << 8;
    uint16_t reloff = d[0x18] | d[0x19] << 8;
    long size = (long)npages * 512 - (lastp ? 512 - lastp : 0);
    memset(MEM, 0, MEM_SIZE);
    memcpy(MEM + H5_BASE * 16, d + hdr * 16, (size_t)(size - hdr * 16));
    for (int i = 0; i < nrel; i++) {
        uint16_t o = d[reloff + 4 * i] | d[reloff + 4 * i + 1] << 8, s = d[reloff + 4 * i + 2] | d[reloff + 4 * i + 3] << 8;
        uint8_t *p = MEM + (H5_BASE + s) * 16 + o;
        uint16_t v = (uint16_t)((p[0] | p[1] << 8) + H5_BASE); p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    }
    free(d);
    DSEG = H5_BASE + H5_DGROUP;
    U = U_H5; g_sys.heap = 0x1820; g_sys.rand = 0x1848; g_sys.tmp = 0xff28;
    W(0x1820) = 0; W(0x1822) = H5_HEAPORG;          /* HeapOrg */
    W(0x1824) = 0; W(0x1826) = H5_HEAPORG;          /* HeapPtr */
    W(0x1828) = 0; W(0x182a) = 0xa000;              /* HeapEnd */
    W(0x182c) = 0; W(0x182e) = H5_HEAPORG;          /* FreeList = HeapPtr: empty */
    return 1;
}
