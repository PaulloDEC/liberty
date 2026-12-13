/* HARRY8.-0: game over (GOVER.PCX, HISCORE.MOD).  A score above the fifth best gets the name
 * entry on STARS.PCX: two TOP5.BBK pictures zoom in, then up to six characters are typed (BIOS
 * keys; A-Z, space, '_' and '*'; Backspace; Enter), with "HARRY" after 40 idle seconds.  The
 * entry goes into the table (name lower-cased, level byte from mission / zone) and HARRY.CFG /
 * HARRY.TOP are saved.  Then the table is shown for five seconds (exit code 0; a key: 0Ah).
 * "CHEAT n" sets the score. */
#include <stdio.h>
#include <string.h>
#include "mem.h"
#include "sys.h"
#include "gfx.h"
#include "vf.h"
#include "game.h"
#include "fe.h"
#include "menus.h"

extern void (*m_kb_bios_hook)(int on);

static const fe_module M = {
    .file = "HARRY8.-0", .dgroup = 0x077f,
    .sys = { .heap = 0x0e60, .rand = 0x0e88, .tmp = 0xd7c4 },
    .u = { .cfg = 0xd44a, .keys = 0x928e, .keysnap = 0x857a, .inputs = 0x8572, .joyin = 0xd442, .swap = 0x01e6,
           .demo = 0x0e4a, .keys_held = 0x9390, .last_scan = 0x938f,
           .vf_eof = 0xd122, .vf_size = 0xd142, .vf_open = 0xd254, .vf_disk = 0xd255, .vf_bank = 0xd146,
           .pal_file = 0xcc92, .pal_work = 0x9720, .pal_cur = 0x9a20, .pcx_now = 0x0501, .vga_bank = 0x04f8,
           .text_x = 0xcc6a, .bigfont = 0x949c },
    .isr_count = 0x01da, .isr_busy = 0x01de, .isr_ticks = 0x01dc, .tick_count = 0x0504,
    .joy_on = 0x1222, .cyc_on = 0xcc60, .cyc_table = 0xcc54, .radar_count = 0x71b0,
    .music_fade = 0x04fa, .slowpal = 0xd47b, .bank_fn = 0xcc62, .page_fn = 0xcc66,
    .snd_rate = 0xcfce, .music_vol = 0xcf9a, .music_end = 0xcf98, .music_handle = 0x0ea4,
};
const fe_module *harry8_module(void) { return &M; }

#define KS(k)    B(0x857a + (k))
#define IN(i)    B(0x8572 + (i))
#define CFG(o)   B(0xd44a + (o))
#define SCORE    DW(0xd44a + 0x19)
#define ENTRY(p) (0xd46c + (p) * 0x14)     /* table entries 1..5: name, score +0Bh, level +0Fh, sum +10h */
#define BBK(i)   DW(0x108a + (i) * 4)      /* TOP5.BBK */
#define NAME     0x0eba                    /* string[255] */
#define BUF1     DW(0x0eb2)
#define BUF2     DW(0x0eb6)
#define T        W(0x0eaa)
#define SECS     DW(0x0fbc)
#define CH       B(0x0fba)

static uint32_t pstr(const char *s)
{
    uint8_t *d = FP(SCRATCH(0x200)); size_t n = strlen(s); if (n > 255) n = 255;
    d[0] = (uint8_t)n; memcpy(d + 1, s, n); return SCRATCH(0x200);
}
static uint16_t glyph_w(uint32_t g) { return *(uint16_t *)FP(g); }

/* s0000_0360: name checksum */
static uint32_t checksum(uint16_t s) { uint32_t t = 0; for (int i = 1; i <= B(s); i++) t += B(s + i); return t; }

/* s0000_0109: text in TOP5.BBK letters (A-Z, digits one pixel wider, '.' low, space 10) */
static void bbk_text(const uint8_t *s, uint16_t x, uint16_t y)
{
    for (uint16_t i = 1; i <= s[0]; i++) {
        uint8_t c = s[i]; if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32);
        if (c >= 'A' && c <= 'Z') { fe_blit(BBK(c - 'A'), (int16_t)x, (int16_t)y, 0); x = (uint16_t)(x + glyph_w(BBK(c - 'A'))); }
        if (c == ' ') x = (uint16_t)(x + 10);
        if (c >= '0' && c <= '9') { fe_blit(BBK(c - '0' + 26), (int16_t)x, (int16_t)y, 0); x = (uint16_t)(x + glyph_w(BBK(c - '0' + 26)) + 1); }
        if (c == '.') { fe_blit(BBK(38), (int16_t)x, (int16_t)(y + 12), 0); x = (uint16_t)(x + 4); }
    }
}
static void bbk_cstr(const char *s, uint16_t x, uint16_t y)
{
    uint8_t t[256]; size_t n = strlen(s); t[0] = (uint8_t)n; memcpy(t + 1, s, n); bbk_text(t, x, y);
}

/* s0000_02b0: width of the entered name: its letters, then (for the last character only, as in
 * the original) space 10, '_' and '*' as glyphs 26 and 27 */
static uint16_t name_width(void)
{
    uint16_t w = 0, n = B(NAME), i;
    for (i = 1; i <= n; i++) { uint8_t c = B(NAME + i); if (c >= 'A' && c <= 'Z') w = (uint16_t)(w + glyph_w(BBK(c - 'A'))); if (i == n) break; }
    if (n < 1) i = 1;
    uint8_t c = B(NAME + i);
    if (c == ' ') w = (uint16_t)(w + 10);
    if (c == '_') w = (uint16_t)(w + glyph_w(BBK(26)));
    if (c == '*') w = (uint16_t)(w + glyph_w(BBK(27)));
    return w;
}

/* s0000_0033: scaled masked copy at scale/100 (16.16 steps).  The destination row is not
 * rewound, so each row starts the drawn width further on, as in the original. */
static void zoom(uint32_t img, uint32_t dst, uint16_t x, uint16_t y, uint16_t stride, uint16_t scale)
{
    if (!scale) return;
    uint32_t step = (100u << 16) / scale;
    uint16_t w = *(uint16_t *)FP(img), h = *(uint16_t *)FP(img + 2);
    uint16_t sseg = (uint16_t)(img >> 16), si = (uint16_t)((uint16_t)img + 4);
    int16_t dw = (int16_t)((int16_t)(uint16_t)(scale * w) / 100), dh = (int16_t)((int16_t)(uint16_t)(scale * h) / 100);
    if (!dw || !dh) return;
    uint16_t di = (uint16_t)((uint16_t)dst + (uint16_t)(y * stride + x)), dseg = (uint16_t)(dst >> 16);
    uint16_t ist = (uint16_t)(step >> 16), fst = (uint16_t)step, rowstep = (uint16_t)(w * ist), fy = 0;
    uint16_t rows = (uint16_t)dh;
    do {
        uint16_t cx = (uint16_t)dw, fx = 0, s = si, d = di;
        do {
            uint8_t p = *LP(sseg, s);
            if (p) *LP(dseg, d) = p;
            d++;
            uint32_t a = (uint32_t)fx + fst; fx = (uint16_t)a; s = (uint16_t)(s + ist + (a >> 16));
        } while (--cx);
        uint32_t a = (uint32_t)fy + fst; fy = (uint16_t)a; if (a >> 16) si = (uint16_t)(si + w);
        si = (uint16_t)(si + rowstep);
        di = (uint16_t)(di + stride);
    } while (--rows);
}

static void get_image(uint32_t buf, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    uint16_t w = (uint16_t)(x2 - x1 + 1), h = (uint16_t)(y2 - y1 + 1), si = (uint16_t)(y1 * 320 + x1), di = (uint16_t)buf, seg = (uint16_t)(buf >> 16);
    do { for (uint16_t k = 0; k < w; k++) *LP(seg, di++) = *LP(0xa000, (uint16_t)(si + k)); si = (uint16_t)(si + 320); } while (--h);
}
static void put_image(uint32_t buf, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    uint16_t w = (uint16_t)(x2 - x1 + 1), h = (uint16_t)(y2 - y1 + 1), di = (uint16_t)(y1 * 320 + x1), si = (uint16_t)buf, seg = (uint16_t)(buf >> 16);
    do { for (uint16_t k = 0; k < w; k++) *LP(0xa000, di++) = *LP(seg, (uint16_t)(si + k)); si = (uint16_t)(si + 320); } while (--h);
}

/* s0000_03e6: put the score into the table */
static void insert(void)
{
    uint8_t p;
    for (p = 1; ; p++) {
        int32_t e = (int32_t)DW(ENTRY(p) + 0x0b), s = (int32_t)SCORE;
        if ((e >> 16) < (s >> 16) || ((e >> 16) == (s >> 16) && (uint16_t)e <= (uint16_t)s)) break;
        if (p == 5) break;
    }
    if ((int32_t)SCORE < (int32_t)DW(ENTRY(5) + 0x0b)) return;
    if (p <= 5) for (uint8_t i = 5; ; i--) { memmove(LP(DSEG, (uint16_t)ENTRY(i)), LP(DSEG, (uint16_t)ENTRY(i - 1)), 0x14); if (i == p) break; }
    for (uint16_t i = 1; i <= B(NAME); i++) if (B(NAME + i) >= 'A' && B(NAME + i) <= 'Z') B(NAME + i) = (uint8_t)(B(NAME + i) + 0x20);
    uint8_t n = B(NAME) > 10 ? 10 : B(NAME);
    B(ENTRY(p)) = n; memmove(LP(DSEG, (uint16_t)(ENTRY(p) + 1)), LP(DSEG, NAME + 1), n);
    DW(ENTRY(p) + 0x0b) = SCORE;
    DW(ENTRY(p) + 0x10) = checksum((uint16_t)ENTRY(p));
    if (CFG(0x13) == 5 && CFG(0x14) == 1) { CFG(0x13) = 4; CFG(0x14) = 5; }
    else if (CFG(0x14) > 5) CFG(0x14) = 5;
    B(ENTRY(p) + 0x0f) = (uint8_t)(CFG(0x13) * 16 + CFG(0x14));
}

/* s0000_0593: wait up to n ms; a key fades out and leaves with 0Ah (the snapshot slot 1Bh is
 * checked where Enter would be expected) */
static void wait_ms(uint16_t n)
{
    for (uint16_t i = 1; i <= n; i++) {
        if (IN(4) | IN(5) | KS(0x39) | KS(0x1b) | KS(1)) {
            B(M.music_fade) = 1;
            fe_fade_out(); fe_music_stop(); fe_music_free();
            tp_halt(0x0a);
        }
        fe_delay(1);
        if (i == n) break;
    }
}

static void row(int i, uint16_t y)
{
    char s[64], a[16], b[16];
    uint16_t e = (uint16_t)ENTRY(i);
    bbk_text(LP(DSEG, e), 0x28, y);
    snprintf(s, sizeof s, "%ld", (long)(int32_t)DW(e + 0x0b)); while (strlen(s) < 7) { memmove(s + 1, s, strlen(s) + 1); s[0] = '0'; }
    bbk_cstr(s, 0xa0, y);
    snprintf(a, sizeof a, "%u", B(e + 0x0f) >> 4); snprintf(b, sizeof b, "%u", B(e + 0x0f) & 15);
    snprintf(s, sizeof s, "%s.%s", a, b); bbk_cstr(s, 0x104, y);
}

/* s0000_06ba: the table */
static void table(void)
{
    tp_mark(0x0e9c);
    fe_load_bbk("top5.bbk", 0x108a, 100);
    g_screen(0);
    g_load_pcx(pstr("gover.pcx"));
    g_load_pcx(pstr("terminal.pcx"));
    if (checksum((uint16_t)ENTRY(1)) == DW(ENTRY(1) + 0x10)) row(1, 0x46);
    for (int i = 2; i <= 5; i++) if (checksum((uint16_t)ENTRY(i)) == DW(ENTRY(i) + 0x10)) row(i, (uint16_t)(i * 0x11 + 0x3c));
    fe_fade_out();
    g_screen(1);
    fe_fade_in();
    wait_ms(5000);
    B(M.music_fade) = 1;
    fe_fade_out();
    tp_release(0x0e9c);
}

static void kb_remove(void) { if (m_kb_bios_hook) m_kb_bios_hook(1); }
static void kb_install(void)
{
    memset(LP(DSEG, U.keys), 0, 0x80);
    while (tp_keypressed()) tp_readkey();
    MEM[0x417] &= 0xf0; MEM[0x417] &= 0xf8;
    B(U.keys_held) = 0;
    if (m_kb_bios_hook) m_kb_bios_hook(0);
}

/* s0000_0949 */
void harry8_main(void)
{
    fe_units_init();
    tp_mark(0x9396); tp_release(0x9396);
    kb_remove();
    if (tp_argc > 1 && !strcmp(tp_argv[1], "CHEAT")) SCORE = (uint32_t)fe_val(tp_argc > 2 ? tp_argv[2] : "");
    B(M.cyc_on) = 0; memset(LP(DSEG, 0xcc56), 0, 10);
    fe_init_screen();
    g_screen(0);
    g_load_pcx(pstr("gover.pcx"));
    fe_load_bbk("top5.bbk", 0x108a, 100);
    g_load_bigfont(pstr("harry1.jft"));
    fe_music_load("hiscore.mod", 0);
    fe_snd_start();
    fe_music_play();
    g_screen(1);
    fe_delay(2000);
    B(M.music_fade) = 0;
    if ((int32_t)SCORE > (int32_t)DW(ENTRY(5) + 0x0b)) {
        g_screen(0); g_load_pcx(pstr("stars.pcx")); g_screen(1);
        tp_mark(0x0e9c);
        BUF1 = tp_getmem(0x7d00); BUF2 = tp_getmem(0x7d00);
        get_image(BUF1, 0, 0, 0x13f, 0x63);
        for (T = 0; T != 100; T += 2) {
            memmove(FP(BUF2), FP(BUF1), 0x7d00);
            zoom(BBK(36), BUF2, (uint16_t)(0x86 - T), 0x0f, 0x140, T);
            put_image(BUF2, 0, 0, 0x13f, 0x27);
        }
        get_image(BUF1, 0, 0x28, 0x13f, 0x64);
        for (T = 0; T != 100; T += 2) {
            memmove(FP(BUF2), FP(BUF1), 0x7d00);
            zoom(BBK(37), BUF2, (uint16_t)(0xc8 - T), 0x0a, 0x140, T);
            put_image(BUF2, 0, 0x28, 0x13f, 0x5a);
        }
        g_bigtext(0x5f, 0xb4, pstr("Enter your name"));
        B(NAME) = 0;
        get_image(BUF1, 0, 0x64, 0x13f, 0x96);
        bbk_text(LP(DSEG, NAME), (uint16_t)(0x8c - name_width() / 2), 0x64);
        B(NAME) = 0;
        MEM[0x41a] = MEM[0x41c];                 /* empty the BIOS key buffer */
        /* Enhanced: a controller writes the name (A-Z and space; the platform turns its buttons
           into keys on mn_text_buf): it starts with an A and the letter being chosen flashes */
        mn_text_buf = LP(DSEG, NAME); mn_text_max = 6; mn_text_set = 1;
        if (m_pad_active) {
            B(NAME) = 1; B(NAME + 1) = 'A';
            put_image(BUF1, 0, 0x64, 0x13f, 0x95);
            bbk_text(LP(DSEG, NAME), (uint16_t)(0x96 - name_width() / 2), 0x64);
        }
        for (;;) {
            SECS = 0;
            int flash = 0, shown = 1;
            for (;;) {                           /* 40 "seconds" of 60 ticks, or a key */
                FE_POINT();
                if (W(M.tick_count) > 0x3c) { SECS++; W(M.tick_count) = 0; }
                if (SECS == 40) break;
                if (tp_keypressed()) break;
                if (mn_text_dirty) {             /* the controller changed it: at once, lit */
                    mn_text_dirty = 0; flash = 0; shown = 1;
                    put_image(BUF1, 0, 0x64, 0x13f, 0x95);
                    bbk_text(LP(DSEG, NAME), (uint16_t)(0x96 - name_width() / 2), 0x64);
                }
                if (m_pad_active && B(NAME) && ++flash >= 25) {     /* (about 3 times a second) */
                    flash = 0; shown = !shown;
                    uint8_t keep = B(NAME + B(NAME));
                    if (!shown) B(NAME + B(NAME)) = ' ';
                    put_image(BUF1, 0, 0x64, 0x13f, 0x95);
                    bbk_text(LP(DSEG, NAME), (uint16_t)(0x96 - name_width() / 2), 0x64);
                    B(NAME + B(NAME)) = keep;
                }
                tp_idle();
            }
            if ((int32_t)SECS < 40) CH = tp_readkey();
            else { if (B(NAME) == 0) { B(NAME) = 5; memcpy(LP(DSEG, NAME + 1), "HARRY", 5); } CH = 0x0d; }
            if (CH == 0) {
                CH = *FP(DW(0x867a));            /* (the original takes a byte through a stray pointer;
                                                    the scan code stays in the BIOS buffer) */
            } else {
                uint8_t c = CH >= 'a' && CH <= 'z' ? (uint8_t)(CH - 32) : CH;
                CH = c;
                if (c == ' ' || c == '_' || c == '*' || (c >= 'A' && c <= 'Z')) {
                    if (B(NAME) < 255) { B(NAME)++; B(NAME + B(NAME)) = c; }
                } else if (c == 8) { if (B(NAME)) B(NAME)--; }
                if (B(NAME) > 6) B(NAME)--;
                put_image(BUF1, 0, 0x64, 0x13f, 0x95);
                bbk_text(LP(DSEG, NAME), (uint16_t)(0x96 - name_width() / 2), 0x64);
            }
            if (CH == 0x0d && B(NAME) > 0) break;
        }
        mn_text_buf = NULL;
        B(M.music_fade) = 0; B(M.cyc_on) = 0;
        fe_fade_out();
        insert();
        m_save_cfg();
        tp_release(0x0e9c);
    }
    kb_install();
    table();
    if (W(M.snd_rate)) { fe_music_stop(); fe_music_free(); }
    tp_halt(0);
}
