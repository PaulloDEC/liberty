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
#include "embedded.h"

int mn_enabled;
int mn_wide_active;                     /* a picture with a wide version is on screen */
int mn_wide_w;
uint8_t *mn_wide_px;                    /* mn_wide_w x 200: the main menu's or pic_px */
int mn_pic_frame = -1;
int mn_widescreen;                      /* the platform: widescreen is on */                  /* in play: the frame a full-screen picture came up on */
static uint8_t *menu_wide_px, *pic_px;  /* the main menu's wide picture; the last other one */
static int pic_w, pic_live;
/* put back the wordless picture over x0..x1-1, y0..y1-1 */
static void pic_restore(int x0, int x1, int y0, int y1)
{
    if (!pic_px) return;
    int ox = (pic_w - 320) / 2;
    for (int y = y0; y < y1; y++) memcpy(MEM + 0xa0000 + y * 320 + x0, pic_px + y * pic_w + ox + x0, (size_t)(x1 - x0));
}
/* the Save screen's note under the slots: the DOS words, or with a controller while a name is
 * being written, how to write it */
void mn_save_note(int entering)
{
    extern int m_pad_active;
    static const uint8_t olive[] = { 29, 31 };
    if (!mn_enabled || pic_live != 2) return;
    pic_restore(8, 312, 134, 163);
    const char *a = "Your saved game will only take effect", *b = "at the beginning of each level.";
    if (entering && m_pad_active) { a = "Up/Down: letter    Left/Right: move"; b = "A: save    B: delete    Back: cancel"; }
    mn_text(160 - mn_text_width(a) / 2, 136, a, olive, 2);     /* (centred: the game's font is wider) */
    mn_text(160 - mn_text_width(b) / 2, 148, b, olive, 2);
}
static int menu_wide_w;
int mn_capture, mn_captured = -1;
uint8_t *mn_text_buf;
int mn_text_max, mn_text_set, mn_text_dirty;
int mn_brand, mn_pad_menu, mn_scale_cur, mn_scale_max = 1, mn_music_kept;
void (*mn_apply_hook)(void);

static struct { int w, h; uint8_t *px; } glyph[256];
/* menufont.jft is the game's HARRY1.JFT (Paul's arrows): its capitals start 4 rows down; text
   positions here are the cell top 2 rows above the capitals, so glyph rows are drawn 2 higher */
#define FONT_TOP 2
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

const struct lib_file *mn_embedded;      /* the built-in copies (the platform sets it) */

static uint8_t *read_all(const char *name, long *n)
{
    FILE *f = lib_open(name);
    if (!f) {                            /* not in a liberty/ folder: the built-in copy */
        for (const struct lib_file *e = mn_embedded; e && e->name; e++) {
            const char *a = e->name, *b = name;
            while (*a && (*a == (*b >= 'A' && *b <= 'Z' ? *b + 32 : *b))) { a++; b++; }
            if (*a || *b) continue;
            uint8_t *d = malloc(e->size ? e->size : 1);
            if (d) { memcpy(d, e->data, e->size); *n = (long)e->size; }
            return d;
        }
        return NULL;
    }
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
        for (int c = 0; c < 256 && p + 4 <= n; c++) {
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
    menu_wide_px = load_pcx("mainmenw.pcx", &w, &h);
    if (menu_wide_px && (h != 200 || w < 320 || w > 640)) { free(menu_wide_px); menu_wide_px = NULL; }
    if (menu_wide_px) menu_wide_w = w;
    mn_enabled = enhanced && font_ok && menu_px;
    if (!mn_enabled && (font_ok || menu_px || menu_wide_px))
        fprintf(stderr, "liberty/: menu art incomplete (needs menufont.jft and mainmenu.pcx)\n");
}

int mn_text_width(const char *s)
{
    int w = 0;
    for (; *s; s++) { unsigned c = (unsigned char)*s & 0xff; w += glyph[c].w + 1; }
    return w ? w - 1 : 0;
}

/* text at (x, y) = the top of the font's cells, into the 320x200 screen; shade levels 1, 2, ...
 * take colours col[0], col[1], ... (the last one for any further level) */
void mn_text(int x, int y, const char *s, const uint8_t *col, int ncol)
{
    for (; *s; s++) {
        unsigned c = (unsigned char)*s & 0xff;
        for (int r = 0; r < glyph[c].h; r++)
            for (int k = 0; k < glyph[c].w; k++) {
                uint8_t v = glyph[c].px[r * glyph[c].w + k];
                int px = x + k, py = y + r - FONT_TOP;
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
    mn_wide_px = menu_wide_px; mn_wide_w = menu_wide_w;
    mn_wide_active = menu_wide_px != NULL;
}

/* text into a 32-bit picture (the platform's on-screen notes); 0 if there is no font */
int mn_text_rgb(uint32_t *buf, int bw, int bh, int x, int y, const char *s, uint32_t body, uint32_t edge)
{
    if (!font_ok) return 0;
    for (; *s; s++) {
        unsigned c = (unsigned char)*s & 0xff;
        for (int r = 0; r < glyph[c].h; r++)
            for (int k = 0; k < glyph[c].w; k++) {
                uint8_t v = glyph[c].px[r * glyph[c].w + k];
                int px = x + k, py = y + r - FONT_TOP;
                if (!v || px < 0 || py < 0 || px >= bw || py >= bh) continue;
                buf[py * bw + px] = v == 1 ? body : edge;
            }
        x += glyph[c].w + 1;
    }
    return 1;
}

const char *mn_title(void) { return mn_brand ? "Halloween Harry" : "Alien Carnage"; }

static int same(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        int x = *a >= 'a' && *a <= 'z' ? *a - 32 : *a, y = *b >= 'a' && *b <= 'z' ? *b - 32 : *b;
        if (x != y) return 0;
    }
    return *a == *b;
}

/* Branding: the pictures that name the game come from liberty/halloween/ when that branding is
 * chosen (the game's own are Alien Carnage's); with the new menus, the difficulty and set-up
 * screens are the brand's wordless pictures, the words being written by mn_difficulty /
 * mn_options.  Anything missing: the game's own picture. */
uint8_t *mn_file_override(const char *name, uint32_t *size)
{
    const char *f = NULL;
    if (same(name, "CONFIG2.PCX")) f = mn_enabled ? "config_blank.pcx" : mn_brand ? "config2.pcx" : NULL;
    else if (same(name, "DL.PCX")) f = mn_enabled ? "dl_blank.pcx" : mn_brand ? "dl.pcx" : NULL;
    else if (same(name, "ALIEN-6.PCX")) f = mn_brand ? "alien-6.pcx" : NULL;
    else if (same(name, "ALIEN-8.PCX")) f = mn_brand ? "alien-8.pcx" : NULL;
    if (!f) return NULL;
    char p[64]; snprintf(p, sizeof p, "%s/%s", mn_brand ? "halloween" : "carnage", f);
    long n; uint8_t *d = read_all(p, &n);
    if (d && (n < 128 || d[0] != 10)) { free(d); d = NULL; }
    if (d) *size = (uint32_t)n;
    return d;
}

void mn_blit_pic(const char *name, int y0, int y1)
{
    int w, h; char p[64];
    snprintf(p, sizeof p, "%s/%s", mn_brand ? "halloween" : "carnage", name);
    uint8_t *px = load_pcx(p, &w, &h);
    if (px && w == 320 && h == 200)
        for (int y = y0 < 0 ? 0 : y0; y < y1 && y < 200; y++) memcpy(MEM + 0xa0000 + y * 320, px + y * 320, 320);
    free(px);
}

/* colours of the set-up and difficulty screens (CONFIG2.PCX and DL.PCX share their palette) */
static const uint8_t c_text[] = { 68, 75 }, c_first[] = { 117, 122 }, c_sel[] = { 96, 102 },
                     c_sel_first[] = { 112, 119 }, c_dim[] = { 72, 77 };

void mn_label(int x, int y, const char *s, int sel, int dim)
{
    char first[2] = { s[0], 0 };
    if (!s[0]) return;
    mn_text(x, y, first, dim ? c_dim : sel ? c_sel_first : c_first, 2);
    mn_text(x + glyph[(unsigned char)s[0] & 0xff].w + 1, y, s + 1, dim ? c_dim : sel ? c_sel : c_text, 2);
}

/* the difficulty screen's words, over the wordless DL picture (at the original's places: the
 * selection box is drawn by HARRY11 at y = 95 + 12 * choice) */
void mn_difficulty(void)
{
    static const uint8_t foot[] = { 67, 72 };
    if (!mn_enabled) return;
    mn_text(130, 96, "Easy", c_text, 2);
    mn_text(130, 108, "Medium", c_text, 2);
    mn_text(130, 120, "Hard", c_text, 2);
    mn_text(85, 183, "Move", foot, 2);
    mn_text(168, 183, "Select", foot, 2);
    mn_text(243, 183, "Exit", foot, 2);
}

void mn_difficulty_note(int sel)
{
    static const char *note[3] = { "Easier monsters, Cheaper weapons.", "", "Harder monsters, Expensive weapons." };
    for (int y = 138; y < 160; y++) memset(MEM + 0xa0000 + y * 320, 0, 320);
    if (sel < 0 || sel > 2 || !note[sel][0]) return;
    mn_text(160 - mn_text_width(note[sel]) / 2, 140, note[sel], c_text, 2);
}

/* ---- widescreen pictures ----
 * Every full-screen picture the game loads (g_load_pcx) may have a wide version made from
 * Paul's art: liberty/wide/<name>.pcx, or <brand>/<name>_wide.pcx for the branded ones, the
 * original in the middle with the same colour numbers; present draws it round the 320-wide
 * screen.  In play (the save screen, F1 help) the picture also stops the widened play view until
 * the next frame of play. */
static void pic_name(const uint8_t *pname, char *out, int n)
{
    int len = pname[0] < n - 1 ? pname[0] : n - 1;
    for (int i = 0; i < len; i++) { char c = (char)pname[1 + i]; out[i] = c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
    out[len] = 0;
}

void mn_pcx_loaded(const uint8_t *pname)
{
    extern int m_in_session;
    char nm[32], path[64], stem[32];
    pic_name(pname, nm, sizeof nm);
    mn_pic_frame = m_in_session ? W(0x054a) : -1;
    mn_wide_active = 0;
    if (!mn_enabled) return;
    snprintf(stem, sizeof stem, "%s", nm);
    char *dot = strrchr(stem, '.');
    if (dot && !strcmp(dot, ".pcx")) *dot = 0;
    int live = !strcmp(stem, "save1") ? 2 : !strcmp(stem, "resume1") ? 1 : 0;   /* words written here */
    if (!strcmp(stem, "alien-6") || !strcmp(stem, "alien-8"))
        snprintf(path, sizeof path, "%s/%s_wide.pcx", mn_brand ? "halloween" : "carnage", stem);
    else snprintf(path, sizeof path, "wide/%s%s.pcx", stem, live ? "_blank" : "");
    int w, h;
    uint8_t *px = load_pcx(path, &w, &h);
    if (getenv("HH_PICDBG")) fprintf(stderr, "picture %s: %s %s\n", nm, path, px ? "wide" : "-");
    if (!px) return;
    if (h != 200 || w < 320 || w > 640) { free(px); return; }
    free(pic_px); pic_px = px; pic_w = w; pic_live = live;
    mn_wide_px = pic_px; mn_wide_w = w; mn_wide_active = mn_widescreen;
    if (live) {                         /* Save / Resume: the wordless picture's words areas, the words */
        if (!mn_widescreen) {
            pic_restore(8, 312, 134, 163); pic_restore(80, 300, 178, 194);
        }
        else for (int y = 0; y < 200; y++) memcpy(MEM + 0xa0000 + y * 320, px + y * w + (w - 320) / 2, 320);
        static const uint8_t foot[] = { 95, 105 };
        int x0 = live == 2 ? 88 : 90;
        mn_text(x0, 180, "Move", foot, 2);
        mn_text(x0 + 83, 180, "Select", foot, 2);
        mn_text(x0 + 158, 180, "Exit", foot, 2);
        if (live == 2) mn_save_note(0);
        return;
    }
    /* the wide picture's middle replaces the game's own (Paul's touch-ups there, and the old
       picture's edge lines, which the wide one moves out to its sides) */
    if (mn_widescreen)
        for (int y = 0; y < 200; y++) memcpy(MEM + 0xa0000 + y * 320, px + y * w + (w - 320) / 2, 320);
}

/* a picture placed on the screen (the instruction pages' pictures): liberty/over/<name>.pcx has
 * see-through parts (colour number in header byte 64) */
int mn_pcx_at(const uint8_t *pname, uint16_t x, uint16_t y)
{
    char nm[32], path[64];
    if (!mn_enabled) return 0;
    pic_name(pname, nm, sizeof nm);
    char *dot = strrchr(nm, '.'); if (dot) *dot = 0;
    snprintf(path, sizeof path, "over/%s.pcx", nm);
    long n; uint8_t *d = read_all(path, &n);
    if (!d) return 0;
    int key = n > 64 ? d[64] : 0;
    free(d);
    int w, h;
    uint8_t *px = load_pcx(path, &w, &h);
    if (!px) return 0;
    for (int r = 0; r < h; r++)
        for (int k = 0; k < w; k++) {
            uint8_t v = px[r * w + k];
            int sx = x + k, sy = y + r;
            if (v != key && sx < 320 && sy < 200) MEM[0xa0000 + sy * 320 + sx] = v;
        }
    free(px);
    return 1;
}
