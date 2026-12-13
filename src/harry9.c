/* HARRY9.-0: the main menu.  Seven items on INFOCOM.PCX with an animated selection box; help
 * pages (ORDER.-0 "helpN.ins" scripts), the high-score table, the ordering adverts and the
 * restore-game list are shown from here; the other items leave with their exit code for CARNAGE
 * (0 new game, 1 restored game, 2 setup, 6 quit, 64h attract mode after a while idle). */
#include <stdio.h>
#include <string.h>
#include "mem.h"
#include "sys.h"
#include "files.h"
#include "gfx.h"
#include "vf.h"
#include "game.h"
#include "fe.h"
#include "snd.h"
#include "menus.h"

static const fe_module M = {
    .file = "HARRY9.-0", .dgroup = 0x0872,
    .sys = { .heap = 0x0e60, .rand = 0x0e88, .tmp = 0xebce },
    .u = { .cfg = 0xe854, .keys = 0xa698, .keysnap = 0x9984, .inputs = 0x997c, .joyin = 0xe84c, .swap = 0x01e6,
           .demo = 0x0e4a, .keys_held = 0xa79a, .last_scan = 0xa799,
           .vf_eof = 0xe52c, .vf_size = 0xe54c, .vf_open = 0xe65e, .vf_disk = 0xe65f, .vf_bank = 0xe550,
           .pal_file = 0xe09c, .pal_work = 0xab2a, .pal_cur = 0xae2a, .pcx_now = 0x0501, .vga_bank = 0x04f8,
           .text_x = 0, .bigfont = 0xa8a6, .font = 0xaaa6 },
    .isr_count = 0x01da, .isr_busy = 0x01de, .isr_ticks = 0x01dc, .tick_count = 0x0504, .no_poll = 0x0006,
    .joy_on = 0x262c, .cyc_on = 0xe06a, .cyc_table = 0xe05e, .radar_count = 0x85ba,
    .music_fade = 0x04fa, .slowpal = 0xe885, .bank_fn = 0xe06c, .page_fn = 0xe070,
    .snd_rate = 0xe3d8, .music_vol = 0xe3a4, .music_end = 0xe3a2, .music_handle = 0x23c8,
};
const fe_module *harry9_module(void) { return &M; }

/* ---------------------------------------------------------------- variables (DS) */
#define KS(k)      B(0x9984 + (k))          /* key snapshot by scan code */
#define IN(i)      B(0x997c + (i))          /* inputs: 0 left 1 right 2 up 3 down 4 fire 5 thrust */
#define SEL        B(0x0ea8)                /* menu selection 0..6 */
#define IDLE       W(0x0ea6)                /* box cycles without a key */
#define BOXC       W(0x0ea0)                /* box colour 60h..6Fh, also a loop counter */
#define ATTRACT    DW(0x23c2)               /* frames the item colours stay lit */
#define BLINKCNT   W(0x23c6)
#define BLINK      B(0x23ca)
#define LINE       0x17b2                   /* current help line, string[255] */
#define TX         W(0x18b8)                /* help text x, y, colour offset */
#define TY         W(0x18ba)
#define TCOL       W(0x18c4)
#define PAGE       W(0x18b6)
#define PREVPAGE   W(0x18b2)
#define NLINES     W(0x18b4)
#define LINES(i)   (0x187f + (i) * 0x51)    /* help page lines 1..30, string[80] */
#define BBK(i)     DW(0x2494 + (i) * 4)     /* TOP5.BBK glyphs (far pointers) */
#define SLOT(i)    (0x2206 + (i) * 0x4a)    /* restore list: name string[20], CFG at +15h, mission +28h, zone +29h */
#define TOP(i)     (0xe876 + (i) * 0x14)    /* high scores 1..5: name, score +0Bh, level +0Fh, checksum +10h */

static uint32_t ds(uint16_t off) { return ((uint32_t)DSEG << 16) | off; }
static void wait_retrace(void) { if (g_vsync_hook) g_vsync_hook(); }
static void spin(void) { tp_idle(); }      /* busy loops that only watch the key state */

/* Pascal strings in DS ------------------------------------------------------------------ */
static void ps_set(uint16_t dst, const char *s, uint8_t max)
{
    size_t n = strlen(s); if (n > max) n = max;
    B(dst) = (uint8_t)n; memcpy(LP(DSEG, (uint16_t)(dst + 1)), s, n);
}
static void ps_store(uint16_t dst, uint16_t src, uint8_t max)    /* s0719_0d01 */
{
    uint8_t n = B(src); if (n > max) n = max;
    memmove(LP(DSEG, (uint16_t)(dst + 1)), LP(DSEG, (uint16_t)(src + 1)), n); B(dst) = n;
}
static void ps_delete(uint16_t s, int idx, int cnt)               /* s0719_0e8f */
{
    int len = B(s);
    if (idx < 1 || idx > len || cnt <= 0) return;
    if (cnt > len - idx + 1) cnt = len - idx + 1;
    memmove(LP(DSEG, (uint16_t)(s + idx)), LP(DSEG, (uint16_t)(s + idx + cnt)), (size_t)(len - idx - cnt + 1));
    B(s) = (uint8_t)(len - cnt);
}
static void ps_copy(uint16_t s, int idx, int cnt, char *out)       /* s0719_0d25 */
{
    int len = B(s), n = 0;
    if (idx < 1) idx = 1;
    if (idx <= len) { n = cnt; if (n > len - idx + 1) n = len - idx + 1; if (n < 0) n = 0; }
    memcpy(out, LP(DSEG, (uint16_t)(s + idx)), (size_t)n); out[n] = 0;
}
static int ps_eq(uint16_t s, const char *t) { return B(s) == strlen(t) && !memcmp(LP(DSEG, (uint16_t)(s + 1)), t, B(s)); }

/* ---------------------------------------------------------------- drawing */
static void pix(uint16_t o) { *LP(0xa000, o) = 0xff; }
/* s0000_04c4 / s0000_0559: the small left / right page arrows */
static void arrow_left(void)
{
    static const uint16_t p[] = { 0xf12c, 0xf12d, 0xf12e, 0xf12f, 0xf130, 0xefed, 0xf26d, 0xeeae, 0xefee, 0xf12e, 0xf26e, 0xf3ae };
    for (size_t i = 0; i < sizeof p / sizeof p[0]; i++) pix(p[i]);
}
static void arrow_right(void)
{
    static const uint16_t p[] = { 0xf136, 0xf137, 0xf138, 0xf139, 0xf13a, 0xeff9, 0xf279, 0xeeb8, 0xeff8, 0xf138, 0xf278, 0xf3b8 };
    for (size_t i = 0; i < sizeof p / sizeof p[0]; i++) pix(p[i]);
}

/* s0000_1129: menu text blink colours 70h..72h */
static void blink_colours(int on)
{
    static const uint8_t lit[9] = { 0x2f, 0x14, 0, 0x28, 8, 0, 0x12, 8, 0 }, off[9] = { 0 };
    g_dac_write(0x70, 9, on ? lit : off);
}
/* s0000_11aa: item colours 73h..75h (lit for a moment after a key) */
static void item_colours(int on)
{
    static const uint8_t lit[9] = { 0x34, 0x34, 0x3f, 0x24, 0x2c, 0x20, 0x18, 0x20, 0x18 }, off[9] = { 0 };
    g_dac_write(0x73, 9, on ? lit : off);
}


static uint32_t pstr(const char *s)
{
    uint8_t *d = FP(SCRATCH(0x200)); size_t n = strlen(s); if (n > 255) n = 255;
    d[0] = (uint8_t)n; memcpy(d + 1, s, n); return SCRATCH(0x200);
}
static void load_pcx(const char *name) { g_load_pcx(pstr(name)); }
static void set_bank(const char *name) { ps_set(U.vf_bank, name, 0xff); }
static void screen(int on) { g_screen(on); }

/* ---------------------------------------------------------------- help pages */
/* s0000_0195: string in the proportional font at (x, y) with the colour offset; DS:E074 gets the
 * x after it */
static void big_text(uint32_t str, uint16_t x, uint16_t y)
{
    uint8_t n = *FP(str);
    for (uint16_t i = 1; i <= n; i++) {
        uint16_t seg = W(U.bigfont + FP(str)[i] * 2);
        fe_blit((uint32_t)seg << 16, (int16_t)x, (int16_t)y, (uint8_t)TCOL);
        x = (uint16_t)(x + *(uint16_t *)LP(seg, 0) + 1);
    }
    W(0xe074) = x;
}

/* s0000_0271: '-' text line; bytes C8h..CEh pick the colour */
static void cmd_text(void)
{
    ps_delete(LINE, 1, 1);
    if (B(LINE) == 0) { TY += 6; return; }
    TX = 3;
    for (uint16_t i = 1; i <= B(LINE); i++) {
        uint8_t c = B(LINE + i);
        switch (c) {
        case 0xc8: TCOL = 0; break;
        case 0xc9: TCOL = 0x0a; break;
        case 0xca: TCOL = 0x55; break;
        case 0xcb: TCOL = 0x69; break;
        case 0xcc: TCOL = 0x6e; break;
        case 0xcd: TCOL = 0xe1; break;
        case 0xce: TCOL = 0xf5; break;
        default: {
            uint8_t *t = FP(SCRATCH(0x300)); t[0] = 1; t[1] = c;
            big_text(SCRATCH(0x300), TX, TY);
            TX = (uint16_t)(TX + *(uint16_t *)LP(W(U.bigfont + c * 2), 0) + 1);
        } }
    }
    TY += 12;
}

/* s0000_0491: one help script line: '-' text, '*' font, '^' picture, '!' end, '#' colour */
static void help_line(void)
{
    char a[16], b[16], c[16];
    switch (B(LINE + 1)) {
    case '-': cmd_text(); break;
    case '*':
        ps_delete(LINE, 1, 1);
        tp_release(0x18c0);
        g_load_bigfont(ds(LINE));
        break;
    case '^': {
        ps_delete(LINE, 1, 1);
        ps_copy(LINE, 1, 3, a); ps_copy(LINE, 5, 3, b); ps_copy(LINE, 9, 12, c);
        int32_t x = fe_val(a), y = fe_val(b);
        g_draw_pcx_at(pstr(c), (uint16_t)x, (uint16_t)y);
        break; }
    case '!': ps_delete(LINE, 1, 1); break;
    case '#':
        ps_delete(LINE, 1, 1);
        ps_copy(LINE, 1, 255, a);
        TCOL = (uint16_t)fe_val(a);
        break;
    }
}

/* any of the page-turning / leaving inputs */
static int help_keys(void)
{
    return IN(4) | IN(5) | KS(1) | IN(0) | IN(1) | IN(2) | IN(3) | KS(0x48) | KS(0x50) | KS(0x49) | KS(0x51);
}

/* s0000_0626: the help pages (ORDER.-0, CHAR12.JFT on HELP.PCX), 13 of them */
static void help(void)
{
    char ln[300], nm[32];
    set_bank("order.-0");
    g_load_bigfont(pstr("char12.jft"));
    load_pcx("help.pcx");
    PAGE = 1; PREVPAGE = 0;
    for (;;) {
        if (PREVPAGE != PAGE) {
            TY = 0x1e; TCOL = 0;
            fe_fill_box(1, 0x14, 0x140, 0xc6, 0);
            snprintf(nm, sizeof nm, "help%u.ins", PAGE);
            vf_open(pstr(nm));
            B(LINE) = 0;
            NLINES = 1;
            while (!B(U.vf_eof)) {
                size_t n = vf_readln(ln);
                B(LINE) = (uint8_t)n; memcpy(LP(DSEG, LINE + 1), ln, n);
                ps_delete(LINE, B(LINE), 1);
                if (NLINES < 1 || NLINES > 30) tp_runerror(201);
                ps_store((uint16_t)LINES(NLINES), LINE, 0x50);
                NLINES++;
            }
            vf_close();
            uint16_t last = (uint16_t)(NLINES - 1);
            for (BOXC = 1; BOXC <= last; BOXC++) {
                ps_store(LINE, (uint16_t)LINES(BOXC), 0xff);
                help_line();
                if (BOXC == last) break;
            }
        }
        if (PAGE > 1) arrow_left();
        if (PAGE < 13) arrow_right();
        PREVPAGE = PAGE;
        FE_WAIT_WHILE(help_keys());
        FE_WAIT_WHILE(!help_keys());
        if (PAGE > 1 && (IN(0) | KS(0x48) | IN(2) | KS(0x49))) PAGE--;
        if (PAGE < 13 && (IN(1) | KS(0x50) | IN(3) | KS(0x51))) PAGE++;
        if (IN(4) | IN(5) | KS(1)) break;
    }
    set_bank("harry.-0");
    tp_release(0x18c0);
}

/* ---------------------------------------------------------------- ordering adverts */
/* s0000_0897: ADVERT.1..5 pages.  The "page on screen" local starts uninitialised; in the
 * reference runs that stack byte holds 1, so page 1 is never drawn on entry: the menu stays up
 * (box erased) until a key moves to page 2 or leaves.  The port does the same. */
static void adverts(void)
{
    char nm[16];
    set_bank("harry.-0");
    /* (the DOS game never drew the first page until it was paged away from and back: Enhanced
       draws it at once) */
    uint8_t page = 1, shown = mn_enabled ? 0 : 1;
    for (;;) {
        if (shown != page) {
            screen(0);
            snprintf(nm, sizeof nm, "advert.%u", page);
            load_pcx(nm);
            shown = page;
            if (page > 1) arrow_left();
            if (page < 5) arrow_right();
            screen(1);
        }
        FE_WAIT_WHILE(help_keys());
        FE_WAIT_WHILE(!help_keys());
        if (page > 1 && (IN(0) | KS(0x48) | IN(2) | KS(0x49))) page--;
        if (page < 5 && (IN(1) | KS(0x50) | IN(3) | KS(0x51))) page++;
        if (IN(4) | IN(5) | KS(1)) break;
    }
}

/* ---------------------------------------------------------------- high scores */
/* s0000_0c8e: name checksum (sum of the characters) */
static uint32_t checksum(uint16_t s) { uint32_t t = 0; for (int i = 1; i <= B(s); i++) t += B(s + i); return t; }

/* s0000_0a11: text in the TOP5.BBK letters: A-Z, 0-9 (one pixel wider), '.', space */
static void bbk_text(const char *s, uint16_t x, uint16_t y)
{
    for (size_t i = 0; s[i] && i < 255; i++) {
        uint8_t c = (uint8_t)s[i];
        if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32);
        if (c >= 'A' && c <= 'Z') {
            uint32_t g = BBK(c - 'A');
            fe_blit(g, (int16_t)x, (int16_t)y, 0);
            x = (uint16_t)(x + *(uint16_t *)FP(g));
        }
        if (c == ' ') x = (uint16_t)(x + 10);
        if (c >= '0' && c <= '9') {
            uint32_t g = BBK(c - '0' + 26);
            fe_blit(g, (int16_t)x, (int16_t)y, 0);
            x = (uint16_t)(x + *(uint16_t *)FP(g) + 1);
        }
        if (c == '.') { fe_blit(BBK(38), (int16_t)x, (int16_t)(y + 12), 0); x = (uint16_t)(x + 4); }
    }
}

/* s0000_0d5e: number with leading zeros to `width` digits */
static void zpad(int32_t v, int width, char *out)
{
    char t[300]; snprintf(t, sizeof t, "%ld", (long)v);
    while ((int)strlen(t) < width) { memmove(t + 1, t, strlen(t) + 1); t[0] = '0'; }
    strcpy(out, t);
}

static void score_row(int i, uint16_t y)
{
    char s[300], a[32], b[32];
    uint16_t e = (uint16_t)TOP(i);
    char name[32]; memcpy(name, LP(DSEG, (uint16_t)(e + 1)), B(e)); name[B(e)] = 0;
    bbk_text(name, 0x28, y);
    zpad((int32_t)DW(e + 0x0b), 7, s); bbk_text(s, 0xa0, y);
    zpad(B(e + 0x0f) >> 4, 1, a); zpad(B(e + 0x0f) & 15, 1, b);
    snprintf(s, sizeof s, "%s.%s", a, b); bbk_text(s, 0x104, y);
}

/* s0000_0d07: wait up to n ms for fire / thrust / space / enter / Esc */
static int wait_key_ms(uint16_t n)
{
    for (uint16_t i = 1; i <= n; i++) {
        if (IN(4) | IN(5) | KS(0x39) | KS(0x1c) | KS(1)) return 1;
        fe_delay(1);
        if (i == n) break;
    }
    return 0;
}

/* s0000_0e01: the top five (entries with a wrong name checksum are left out) */
static void high_scores(void)
{
    fe_load_bbk("top5.bbk", 0x2494, 100);
    screen(0);
    load_pcx("gover.pcx");
    load_pcx("terminal.pcx");
    if (checksum((uint16_t)TOP(1)) == DW(TOP(1) + 0x10)) score_row(1, 0x46);
    for (int i = 2; i <= 5; i++)
        if (checksum((uint16_t)TOP(i)) == DW(TOP(i) + 0x10)) score_row(i, (uint16_t)(i * 0x11 + 0x3c));
    screen(1);
    FE_WAIT_WHILE(IN(4) | IN(5) | KS(0x39) | KS(0x1c) | KS(0x1d));
    wait_key_ms(0xffff);
}

/* ---------------------------------------------------------------- restore a game */
/* s0000_12da: SLOT.1..5 (4Ah bytes each, XOR 29h): pick one to continue it (exit code 1) */
static void restore(void)
{
    char s[300], a[16], b[16];
    for (int i = 1; i <= 5; i++) {
        snprintf(s, sizeof s, "slot.%d", i);
        FILE *f = fs_open(s, "rb");
        if (f) {                            /* BlockRead {$I-}: a short file leaves the rest as it was */
            size_t n = fread(LP(DSEG, (uint16_t)SLOT(i)), 1, 0x4a, f); (void)n; fclose(f);
            for (int k = 0; k < 0x4a; k++) B(SLOT(i) + k) ^= 0x29;
        } else ps_set((uint16_t)SLOT(i), "<blank>", 0x14);
    }
    screen(0);
    load_pcx("gover.pcx");
    load_pcx("resume1.pcx");
    g_text_gap = mn_enabled;                /* Enhanced: a pixel between the letters */
    for (int i = 1; i <= 5; i++) {
        uint16_t y = (uint16_t)(i * 10 + 0x37);
        if (!ps_eq((uint16_t)SLOT(i), "<blank>")) {
            g_text(0x32, y, ds((uint16_t)SLOT(i)), 0);
            snprintf(a, sizeof a, "%u", B(SLOT(i) + 0x28)); snprintf(b, sizeof b, "%u", B(SLOT(i) + 0x29));
            snprintf(s, sizeof s, "%s.%s", a, b);
            g_text(0xfa, y, pstr(s), 0);
        } else g_text(0x32, y, pstr("  <blank>"), 0);
    }
    g_text_gap = 0;
    screen(1);
    uint8_t sel = 1;
    for (;;) {
        fe_rect(0x2f, (uint16_t)(sel * 10 + 0x35), 0x113, (uint16_t)(sel * 10 + 0x3f), 0xff);
        FE_WAIT_WHILE(KS(0x48) | KS(0x50) | IN(2) | IN(3) | IN(4) | IN(5) | KS(0x1c) | KS(1));
        FE_WAIT_WHILE(!(KS(0x48) | KS(0x50) | IN(2) | IN(3) | IN(4) | IN(5) | KS(0x1c) | KS(1)));
        fe_rect(0x2f, (uint16_t)(sel * 10 + 0x35), 0x113, (uint16_t)(sel * 10 + 0x3f), 0);
        if (sel > 1 && (KS(0x48) | IN(2))) sel--;
        if (sel < 5 && (KS(0x50) | IN(3))) sel++;
        int pick = (IN(4) | IN(5) | KS(0x1c)) != 0;
        if (ps_eq((uint16_t)SLOT(sel), "<blank>") && pick) continue;
        if (!pick && !KS(1)) continue;
        if (pick) {
            fe_music_stop();
            fe_fade_out();
            memmove(LP(DSEG, U.cfg), LP(DSEG, (uint16_t)(SLOT(sel) + 0x15)), 0x35);
            m_save_cfg();
            tp_halt(1);
        }
        return;
    }
}

/* ---------------------------------------------------------------- the menu */
static int menu_keys(void) { return KS(0x48) | KS(0x50) | IN(2) | IN(3) | IN(4) | KS(0x1c) | KS(0x1d) | KS(0x39); }
static int choose(void) { return IN(4) | KS(0x1c) | KS(0x1d) | KS(0x39); }

static void box(uint8_t c) { fe_frame_box(0x73, (uint16_t)(SEL * 15 + 0x29), 0xeb, (uint16_t)(SEL * 15 + 0x36), c); }

static void attract_tick(void) { if (ATTRACT == 0) item_colours(0); else ATTRACT--; }

/* one animation frame of the box (s0000_16b9 loop body); returns 1 when a key ends the cycle */
static int box_frame(void)
{
    BLINKCNT++;
    if (BLINKCNT % 30 == 0) { BLINK = !BLINK; blink_colours(BLINK); }
    wait_retrace();
    if (menu_keys()) return 1;
    if (KS(1)) { box(0); SEL = 6; return 1; }
    box((uint8_t)BOXC);
    attract_tick();
    return 0;
}

static void back_to_menu(void)
{
    screen(0);
    load_pcx("infocom.pcx");
    mn_main_menu();                        /* Enhanced: the items as text */
    screen(1);
}

/* s0000_16b9 */
void harry9_main(void)
{
    fe_units_init();
    tp_mark(0xa7a0);                       /* (the graphics unit's own buffers were above this) */
    tp_release(0xa7a0);
    fe_init_screen();
    set_bank("HARRY.-0");
    /* Enhanced: back from Game Options with the menu's song still playing: keep it */
    int kept = mn_music_kept && snd_running();
    mn_music_kept = 0;
    if (!kept) fe_music_load("ins.mod", 1);
    g_load_font(pstr("font-d.fnt"));
    /* s0000_1069 */
    screen(0); load_pcx("infocom.pcx"); mn_main_menu(); fe_fade_out(); screen(1); fe_fade_in();
    if (!kept || !fe_music_adopt()) { if (kept) fe_music_load("ins.mod", 1); fe_snd_start(); fe_music_play(); }
    B(M.music_vol) = 0xff;
    tp_mark(0x18c0);
    SEL = 0;
    B(0x15b0) = 0;
    for (;;) {
        IDLE = 0;
        attract_tick();
        for (;;) {
            FE_WAIT_WHILE(menu_keys() || KS(1));
            IDLE++;
            /* box colour up 60h..6Fh then down; a key (or Esc: "Quit" selected) cuts it short
             * after one more frame of the down half */
            for (BOXC = 0x60; ; BOXC++) { if (box_frame() || BOXC == 0x6f) break; }
            for (BOXC = 0x6f; ; BOXC--) { if (box_frame() || BOXC == 0x60) break; }
            if (IDLE > 100) { fe_music_stop(); fe_fade_out(); tp_halt(0x64); }
            if (menu_keys()) break;
        }
        box(0);
        if (KS(0x48) | IN(2)) SEL = SEL > 0 ? (uint8_t)(SEL - 1) : 6;
        if (KS(0x50) | IN(3)) SEL = SEL < 6 ? (uint8_t)(SEL + 1) : 0;
        if (choose() && (SEL == 1 || SEL == 3 || SEL == 4 || SEL == 5)) mn_wide_active = 0;   /* (another screen) */
        if (choose() && SEL == 4) { tp_release(0x18c0); help(); back_to_menu(); }
        if (choose() && SEL == 3) { tp_release(0x18c0); tp_mark(0x18bc); high_scores(); tp_release(0x18bc); back_to_menu(); }
        if (choose() && SEL == 5) { tp_release(0x18c0); adverts(); back_to_menu(); }
        if (choose() && SEL == 1) { restore(); back_to_menu(); }
        item_colours(1);
        ATTRACT = 15;
        if (SEL == 3) continue;
        if ((SEL == 0 || SEL == 2 || SEL == 6) && choose()) {
            if (SEL == 2 && mn_enabled && W(M.snd_rate)) {
                /* Enhanced: the song plays on through Game Options (the volume byte is this
                   program's, so the mixer gets its own while HARRY0 runs) */
                snd_volume_detach();
                mn_music_kept = 1;
            } else fe_music_stop();
            fe_fade_out();
            tp_halt(SEL);
        }
    }
}
