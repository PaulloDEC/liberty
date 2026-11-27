/* HARRY10.-0: the end-of-level elevator tally (ELEVATOR.PCX, CLEAR.MOD).  Three counters run down
 * into the score with a BOUNCE.4BT tick each: the bonus count (1000 points each, for bonus down to
 * 0, so bonus + 1 times), the hostages / items count (100 each, likewise) and the time left (30
 * points per 30 seconds, shown as m:ss).  The digits are EOLDIGIT.BBK glyphs drawn into
 * off-screen copies of the strips.  Any key leaves (exit code 0Ah) after saving HARRY.CFG; there
 * is no other way out.  (The score is shown as its low 16 bits, as in the original.) */
#include <stdio.h>
#include <string.h>
#include "mem.h"
#include "sys.h"
#include "gfx.h"
#include "vf.h"
#include "game.h"
#include "fe.h"

static const fe_module M = {
    .file = "HARRY10.-0", .dgroup = 0x06dc,
    .sys = { .heap = 0x0e60, .rand = 0x0e88, .tmp = 0xd6ae },
    .u = { .cfg = 0xd334, .keys = 0x9178, .keysnap = 0x8464, .inputs = 0x845c, .joyin = 0xd32c, .swap = 0x01e6,
           .demo = 0x0e4a, .keys_held = 0x927a, .last_scan = 0x9279,
           .vf_eof = 0xd00c, .vf_size = 0xd02c, .vf_open = 0xd13e, .vf_disk = 0xd13f, .vf_bank = 0xd030,
           .pal_file = 0xcb7c, .pal_work = 0x960a, .pal_cur = 0x990a, .pcx_now = 0x0501, .vga_bank = 0x04f8 },
    .isr_count = 0x01da, .isr_busy = 0x01de, .isr_ticks = 0x01dc, .tick_count = 0x0504,
    .joy_on = 0x110c, .cyc_on = 0xcb4a, .cyc_table = 0xcb3e, .radar_count = 0x709a,
    .music_fade = 0x04fa, .slowpal = 0xd365, .bank_fn = 0xcb4c, .page_fn = 0xcb50,
    .snd_rate = 0xceb8, .music_vol = 0xce84, .music_end = 0xce82, .music_handle = 0x0eaa,
};
const fe_module *harry10_module(void) { return &M; }

#define KS(k)    B(0x8464 + (k))
#define IN(i)    B(0x845c + (i))
#define CFG(o)   B(0xd334 + (o))
#define SCORE    DW(0xd334 + 0x19)
#define COUNT    DW(0x0e9c)
#define BUF(i)   W(0x0ea0 + (i) * 2)       /* 4 strips of 320x25 (segments) */
#define SAMPLE   W(0x0ea8)

static uint32_t pstr(const char *s)
{
    uint8_t *d = FP(SCRATCH(0x200)); size_t n = strlen(s); if (n > 255) n = 255;
    d[0] = (uint8_t)n; memcpy(d + 1, s, n); return SCRATCH(0x200);
}
static void set_bank(const char *name) { uint8_t n = (uint8_t)strlen(name); B(U.vf_bank) = n; memcpy(LP(DSEG, (uint16_t)(U.vf_bank + 1)), name, n); }

/* s0078_0108 / 0156: copy the screen rectangle x1..x2, y1..y2 to / from a packed buffer */
static void get_image(uint16_t seg, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    uint16_t w = (uint16_t)(x2 - x1 + 1), h = (uint16_t)(y2 - y1 + 1), si = (uint16_t)(y1 * 320 + x1), di = 0;
    do { for (uint16_t k = 0; k < w; k++) *LP(seg, di++) = *LP(0xa000, (uint16_t)(si + k)); si = (uint16_t)(si + 320); } while (--h);
}
static void put_image(uint16_t seg, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    /* (the buffer side steps by 320 per row, the screen side by the width: the same for the
     * full-width strips used) */
    uint16_t w = (uint16_t)(x2 - x1 + 1), h = (uint16_t)(y2 - y1 + 1), di = (uint16_t)(y1 * 320 + x1), si = 0;
    do { for (uint16_t k = 0; k < w; k++) *LP(0xa000, di++) = *LP(seg, (uint16_t)(si + k)); si = (uint16_t)(si + 320); } while (--h);
}
static void copy_buf(uint16_t from, uint16_t to) { memmove(LP(to, 0), LP(from, 0), 0x1f40); }

/* s0000_0076: a number with leading zeros (at most 10 characters) in EOLDIGIT glyphs */
static void number(uint16_t seg, uint16_t x, uint16_t y, uint16_t value, uint16_t digits)
{
    char s[16]; snprintf(s, sizeof s, "%u", value);
    while (strlen(s) < digits && strlen(s) < 10) { memmove(s + 1, s, strlen(s) + 1); s[0] = '0'; }
    for (size_t i = 0; s[i]; i++) {
        uint32_t g = DW(0x0f74 + (s[i] - '0') * 4);
        fe_blit_to(g, (uint32_t)seg << 16, (int16_t)x, (int16_t)y, 0);
        x = (uint16_t)(x + *(uint16_t *)FP(g));
    }
}

static int key(void) { return IN(4) | IN(5) | KS(0x1c) | KS(0x1d) | KS(0x39); }

/* s0000_014e: n steps of two frames with the strip colours cycling; a key ends the program */
static void frames(uint16_t n)
{
    for (uint16_t i = 1; i <= n; i++) {
        if (g_vsync_hook) g_vsync_hook();
        if (g_vsync_hook) g_vsync_hook();
        g_pal_cycle(0x18, 0x1f, -1);
        g_pal_cycle(0x14, 0x17, -1);
        g_pal_cycle(0x10, 0x13, 1);
        if (key()) {
            B(M.music_fade) = 0;
            fe_fade_out();
            fe_music_stop();
            m_save_cfg();
            tp_halt(0x0a);
        }
        if (i == n) break;
    }
}

/* one tick of a counter: the strip with the counter, and the score */
static void show(uint16_t y1, uint16_t y2, void (*draw)(void))
{
    copy_buf(BUF(0), BUF(1));
    copy_buf(BUF(2), BUF(3));
    draw();
    number(BUF(3), 0xe9, 0, (uint16_t)SCORE, 6);
    put_image(BUF(1), 0, y1, 0x13f, y2);
    put_image(BUF(3), 0, 0x66, 0x13f, 0x7e);
}
static void draw_count(void) { number(BUF(1), 0xf6, 0, (uint16_t)COUNT, 3); }
static void draw_time(void)
{
    number(BUF(1), 0xf6, 0, (uint16_t)(COUNT / 60), 1);
    number(BUF(1), 0x10a, 0, (uint16_t)(COUNT % 60), 2);
}

/* s0000_0256 */
void harry10_main(void)
{
    fe_units_init();
    set_bank("sfx.-0");
    SAMPLE = (uint16_t)fe_sfx_load("bounce.4bt");
    set_bank("harry.-0");
    fe_music_load("clear.mod", 0);
    fe_snd_start();
    fe_music_play();
    B(M.music_vol) = 0xff;
    fe_init_screen();
    for (int i = 0; i < 4; i++) g_alloc_para(((uint32_t)DSEG << 16) | (uint16_t)(0x0ea0 + i * 2), 0x1f40);
    fe_load_bbk("eoldigit.bbk", 0x0f74, 100);
    g_screen(0);
    g_load_pcx(pstr("elevator.pcx"));
    g_screen(1);
    get_image(BUF(2), 0, 0x66, 0x13f, 0x7e);
    get_image(BUF(0), 0, 0x1e, 0x13f, 0x36);
    /* bonus: for count := bonus downto 0 */
    for (COUNT = CFG(0x1e); ; COUNT--) {
        fe_sfx(SAMPLE, 0, 0x40, 0);
        SCORE += 1000;
        show(0x1e, 0x36, draw_count);
        frames(10);
        if (COUNT == 0) break;
    }
    CFG(0x1e) = 0;
    frames(0x32);
    get_image(BUF(0), 0, 0x32, 0x13f, 0x4a);
    for (COUNT = W(0xd334 + 0x10); ; COUNT--) {
        fe_sfx(SAMPLE, 0, 0x40, 0);
        SCORE += 100;
        show(0x32, 0x4a, draw_count);
        frames(1);
        if (COUNT == 0) break;
    }
    W(0xd334 + 0x10) = 0;
    frames(0x32);
    get_image(BUF(0), 0, 0x46, 0x13f, 0x5e);
    COUNT = DW(0xd334 + 0x1f);
    while ((int32_t)COUNT > 0) {
        fe_sfx(SAMPLE, 0, 0x40, 0);
        SCORE += 30;
        COUNT = (int32_t)COUNT - 30 < 0 ? 0 : COUNT - 30;
        show(0x46, 0x5e, draw_time);
        frames(1);
    }
    for (;;) frames(100);
}
