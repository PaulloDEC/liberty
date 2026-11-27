/* HARRY15.-0: credits.  CARNAGE runs it between the attract demos with the music file as the
 * first parameter (seb7.mod / finale.mod).  ALIEN-6.PCX for five seconds; then on ALIEN-8.PCX
 * the six CREDIES.BBK pictures, each revealed downwards row by row in the lower half and held
 * for two seconds; then the high-score table on TERMINAL.PCX for five seconds.  Exit 100; a key
 * (fire, space, Enter, Esc) at any wait fades out and exits 0Ah. */
#include <stdio.h>
#include <string.h>
#include "mem.h"
#include "sys.h"
#include "gfx.h"
#include "vf.h"
#include "game.h"
#include "fe.h"

static const fe_module M = {
    .file = "HARRY15.-0", .dgroup = 0x06cb,
    .sys = { .heap = 0x0e60, .rand = 0x0e88, .tmp = 0xd6c0 },
    .u = { .cfg = 0xd35a, .keys = 0xd23e, .keysnap = 0xc510, .inputs = 0xc508, .joyin = 0xd236, .swap = 0x0b38,
           .demo = 0x0e4a, .keys_held = 0xd340, .last_scan = 0xd33f,
           .vf_eof = 0xc1fa, .vf_size = 0xc21a, .vf_open = 0xc32c, .vf_disk = 0xc32d, .vf_bank = 0xc21e,
           .pal_file = 0xbd6a, .pal_work = 0x87f8, .pal_cur = 0x8af8, .pcx_now = 0x01e9, .vga_bank = 0x01e0,
           .text_x = 0xbd42, .bigfont = 0x8574 },
    .isr_count = 0x01d6, .isr_busy = 0x01da, .isr_ticks = 0x01d8, .tick_count = 0x01ec,
    .joy_on = 0x0ec2, .cyc_on = 0xbd38, .cyc_table = 0xbd2c, .radar_count = 0x6e50,
    .music_fade = 0x01e2, .slowpal = 0xd38b, .bank_fn = 0xbd3a, .page_fn = 0xbd3e,
    .snd_rate = 0xc0a6, .music_vol = 0xc072, .music_end = 0xc070, .music_handle = 0x0ebc,
};
const fe_module *harry15_module(void) { return &M; }

#define KS(k)    B(0xc510 + (k))
#define IN(i)    B(0xc508 + (i))
#define ENTRY(p) (0xd37c + (p) * 0x14)     /* table entries 1..5: name, score +0Bh, level +0Fh, sum +10h */
#define MARK     0x846e                    /* (the original marks into locals) */
#define BBK(i)   DW(0x82da + (i) * 4)      /* CREDIES.BBK, then TOP5.BBK */

static uint32_t pstr(const char *s)
{
    uint8_t *d = FP(SCRATCH(0x200)); size_t n = strlen(s); if (n > 255) n = 255;
    d[0] = (uint8_t)n; memcpy(d + 1, s, n); return SCRATCH(0x200);
}
static uint16_t glyph_w(uint32_t g) { return *(uint16_t *)FP(g); }

/* s0000_0000: wait n ms; fire, space, Enter or Esc fades out and leaves with 0Ah */
static void wait_ms(uint16_t n)
{
    for (uint16_t i = 1; i <= n; i++) {
        if (IN(4) | IN(5) | KS(0x39) | KS(0x1c) | KS(1)) {
            B(M.music_fade) = 1;
            fe_fade_out(); fe_music_stop(); fe_music_free();
            tp_halt(0x0a);
        }
        fe_delay(1);
        if (i == n) break;
    }
}

/* s0000_04ce: name checksum */
static uint32_t checksum(uint16_t s) { uint32_t t = 0; for (int i = 1; i <= B(s); i++) t += B(s + i); return t; }

/* s0000_0072: text in TOP5.BBK letters (as HARRY8's) */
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

/* s0000_02c7: credit picture i, centred on x = 150 at row 1 of the buffer; then for each
 * row r = 1..width (sic) the buffer's row r is copied to screen rows r..height (+100), one
 * millisecond per copy, so the picture unrolls downwards */
static void credit(uint8_t i, uint32_t buf)
{
    uint32_t img = BBK(i);
    uint16_t w = *(uint16_t *)FP(img), h = *(uint16_t *)FP(img + 2);
    fe_blit_to(img, buf, (int16_t)(0x96 - (w >> 1)), 1, 0);
    for (uint16_t r = 1; r <= w; r++) {
        for (uint16_t c = r; c <= h; c++) {
            wait_ms(1);
            memmove(LP(0xa000, (uint16_t)((c + 100) * 320)), LP((uint16_t)(buf >> 16), (uint16_t)((uint16_t)buf + r * 320)), 320);
            if (c == h) break;
        }
        if (r == w) break;
    }
    wait_ms(2000);
    memset(LP(0xa000, 0x7d00), 0, 0x6a40);
    memset(FP(buf), 0, 0xfa00);
}

/* s0000_042f */
static void credits(void)
{
    tp_mark(MARK);
    g_screen(0);
    g_load_pcx(pstr("alien-8.pcx"));
    fe_fade_out();
    g_screen(1);
    fe_fade_in();
    fe_load_bbk("credies.bbk", 0x82da, 100);
    uint32_t buf = tp_getmem(0xfa00);
    memset(FP(buf), 0, 0xfa00);
    for (uint8_t i = 0; i <= 5; i++) credit(i, buf);
    fe_fade_out();
    tp_release(MARK);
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

/* s0000_0564: the high-score table */
static void table(void)
{
    tp_mark(MARK);
    fe_load_bbk("top5.bbk", 0x82da, 100);
    g_screen(0);
    g_load_pcx(pstr("terminal.pcx"));
    if (checksum((uint16_t)ENTRY(1)) == DW(ENTRY(1) + 0x10)) row(1, 0x46);
    for (int i = 2; i <= 5; i++) if (checksum((uint16_t)ENTRY(i)) == DW(ENTRY(i) + 0x10)) row(i, (uint16_t)(i * 0x11 + 0x3c));
    fe_fade_out();
    g_screen(1);
    fe_fade_in();
    wait_ms(5000);
    B(M.music_fade) = 1;
    fe_fade_out();
    tp_release(MARK);
}

/* s0000_079d */
static void title(void)
{
    g_screen(0);
    g_load_pcx(pstr("alien-6.pcx"));
    fe_fade_out();
    g_screen(1);
    fe_fade_in();
    wait_ms(5000);
    fe_fade_out();
}

/* s0000_07d1 */
void harry15_main(void)
{
    fe_units_init();
    tp_mark(0x846e); tp_release(0x846e);
    fe_init_screen();
    fe_music_load(tp_argc > 1 ? tp_argv[1] : "", 0);
    fe_snd_start();
    fe_music_play();
    B(M.music_fade) = 0;
    B(M.music_vol) = 0xff;
    title();
    credits();
    table();
    fe_music_stop(); fe_music_free();
    tp_halt(0x64);
}
