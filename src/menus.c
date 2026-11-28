/* Enhanced: menus drawn with real text (first: the main menu).
 *
 * The DOS game's menu screens are flat pictures with the words painted in.  Liberty's own art
 * lives in <game folder>/liberty/ (made by tools/liberty_assets.py, kept out of the source):
 *   menufont.jft  the menu font, cut from the painted text (pixels are shade levels 1, 2, ...
 *                 from the brightest; the caller picks the palette colours)
 *   mainmenu.pcx  the main menu without its words (320x200, same palette as INFOCOM.PCX)
 *   mainmenw.pcx  the same widened for widescreen (the 320 picture in the middle)
 * With them, HARRY9 loads INFOCOM.PCX as always (palette and all), then covers it with the
 * wordless picture and writes the items with the font.  The selection box and the colour
 * effects of the original are untouched (same places, same palette entries).
 * Without the files (or in Original mode) the menu is the original picture. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mem.h"
#include "files.h"
#include "menus.h"

int mn_enabled;
int mn_wide_active;                     /* the main menu is on screen: present may widen it */
int mn_wide_w;
uint8_t *mn_wide_px;                    /* mn_wide_w x 200 */

static struct { int w, h; uint8_t *px; } glyph[128];
static int font_ok;     /* (loaded whenever the files are there, also in Original mode, for notes) */
static uint8_t *menu_px;                /* 320x200 */

static FILE *lib_open(const char *name)
{
    char p[1200];
    snprintf(p, sizeof p, "%s/liberty/%s", g_datadir, name);
    FILE *f = fopen(p, "rb");
    if (!f) { snprintf(p, sizeof p, "%s/LIBERTY/%s", g_datadir, name); f = fopen(p, "rb"); }
    return f;
}

static uint8_t *read_all(const char *name, long *n)
{
    FILE *f = lib_open(name);
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(*n > 0 ? (size_t)*n : 1);
    if (d && fread(d, 1, (size_t)*n, f) != (size_t)*n) { free(d); d = NULL; }
    fclose(f);
    return d;
}

/* an 8-bit PCX (RLE) -> w x h pixels */
static uint8_t *load_pcx(const char *name, int *w, int *h)
{
    long n; uint8_t *d = read_all(name, &n);
    if (!d || n < 128 || d[0] != 10 || d[3] != 8) { free(d); return NULL; }
    *w = (d[8] | d[9] << 8) - (d[4] | d[5] << 8) + 1; *h = (d[10] | d[11] << 8) - (d[6] | d[7] << 8) + 1;
    int bpl = d[66] | d[67] << 8;
    if (*w < 1 || *h < 1 || *w > 1024 || *h > 1024 || bpl < *w) { free(d); return NULL; }
    uint8_t *px = calloc((size_t)*w * *h, 1), *row = malloc((size_t)bpl);
    long p = 128;
    for (int y = 0; y < *h && px && row; y++) {
        int x = 0;
        while (x < bpl && p < n) {
            uint8_t c = d[p++];
            if ((c & 0xc0) == 0xc0 && p < n) { int k = c & 0x3f; uint8_t v = d[p++]; while (k-- && x < bpl) row[x++] = v; }
            else row[x++] = c;
        }
        memcpy(px + (size_t)y * *w, row, (size_t)*w);
    }
    free(row); free(d);
    return px;
}

void mn_init(int enhanced)
{
    mn_enabled = 0;
    long n; uint8_t *d = read_all("menufont.jft", &n);
    if (d) {
        long p = 0;
        for (int c = 0; c < 128 && p + 4 <= n; c++) {
            int w = d[p] | d[p + 1] << 8, h = d[p + 2] | d[p + 3] << 8; p += 4;
            if ((long)w * h > n - p) break;
            glyph[c].w = w; glyph[c].h = h; glyph[c].px = malloc((size_t)w * h + 1);
            if (glyph[c].px) memcpy(glyph[c].px, d + p, (size_t)w * h);
            p += (long)w * h;
            if (c == 127) font_ok = 1;
        }
        free(d);
    }
    int w, h;
    menu_px = load_pcx("mainmenu.pcx", &w, &h);
    if (menu_px && (w != 320 || h != 200)) { free(menu_px); menu_px = NULL; }
    mn_wide_px = load_pcx("mainmenw.pcx", &w, &h);
    if (mn_wide_px && (h != 200 || w < 320 || w > 640)) { free(mn_wide_px); mn_wide_px = NULL; }
    if (mn_wide_px) mn_wide_w = w;
    mn_enabled = enhanced && font_ok && menu_px;
    if (!mn_enabled && (font_ok || menu_px || mn_wide_px))
        fprintf(stderr, "liberty/: menu art incomplete (needs menufont.jft and mainmenu.pcx)\n");
}

int mn_text_width(const char *s)
{
    int w = 0;
    for (; *s; s++) { unsigned c = (unsigned char)*s & 0x7f; w += glyph[c].w + 1; }
    return w ? w - 1 : 0;
}

/* text at (x, y) = the top of the font's cells, into the 320x200 screen; shade levels 1, 2, ...
 * take colours col[0], col[1], ... (the last one for any further level) */
void mn_text(int x, int y, const char *s, const uint8_t *col, int ncol)
{
    for (; *s; s++) {
        unsigned c = (unsigned char)*s & 0x7f;
        for (int r = 0; r < glyph[c].h; r++)
            for (int k = 0; k < glyph[c].w; k++) {
                uint8_t v = glyph[c].px[r * glyph[c].w + k];
                int px = x + k, py = y + r;
                if (!v || px < 0 || py < 0 || px >= 320 || py >= 200) continue;
                MEM[0xa0000 + py * 320 + px] = col[v - 1 < ncol ? v - 1 : ncol - 1];
            }
        x += glyph[c].w + 1;
    }
}

/* the main menu (HARRY9), over INFOCOM.PCX just loaded */
void mn_main_menu(void)
{
    static const char *items[7] = { "Play Game", "Resume Game", "Game Options", "High Scores",
                                    "Instructions", "Ordering Info", "Exit Game" };
    static const uint8_t white[] = { 0xfe, 0xfd }, yellow[] = { 0x14, 0x09 };   /* as INFOCOM.PCX */
    if (!mn_enabled) return;
    memcpy(MEM + 0xa0000, menu_px, 320 * 200);
    for (int i = 0; i < 7; i++)
        mn_text(120, 43 + 15 * i, items[i], i == 5 ? yellow : white, 2);
    mn_wide_active = mn_wide_px != NULL;
}

/* text into a 32-bit picture (the platform's on-screen notes); 0 if there is no font */
int mn_text_rgb(uint32_t *buf, int bw, int bh, int x, int y, const char *s, uint32_t body, uint32_t edge)
{
    if (!font_ok) return 0;
    for (; *s; s++) {
        unsigned c = (unsigned char)*s & 0x7f;
        for (int r = 0; r < glyph[c].h; r++)
            for (int k = 0; k < glyph[c].w; k++) {
                uint8_t v = glyph[c].px[r * glyph[c].w + k];
                int px = x + k, py = y + r;
                if (!v || px < 0 || py < 0 || px >= bw || py >= bh) continue;
                buf[py * bw + px] = v == 1 ? body : edge;
            }
        x += glyph[c].w + 1;
    }
    return 1;
}
