/* HARRY2.-0: the Continue screen.  CONT3.PCX with the credits left and a countdown of ten digits
 * (CONTDIG.ICO, two seconds each) to CONTINUE.MOD.  A key spends a credit (HARRY.CFG) and exits
 * with 0Ah; letting the count run out exits with 64h. */
#include <stdio.h>
#include <string.h>
#include "mem.h"
#include "sys.h"
#include "gfx.h"
#include "vf.h"
#include "game.h"
#include "fe.h"

static const fe_module M = {
    .file = "HARRY2.-0", .dgroup = 0x06b9,
    .sys = { .heap = 0x0e60, .rand = 0x0e88, .tmp = 0xd7b2 },
    .u = { .cfg = 0xd44c, .keys = 0x927c, .keysnap = 0x8568, .inputs = 0x8560, .joyin = 0xd430, .swap = 0x01e6,
           .demo = 0x0e4a, .keys_held = 0x937e, .last_scan = 0x937d,
           .vf_eof = 0xd110, .vf_size = 0xd130, .vf_open = 0xd242, .vf_disk = 0xd243, .vf_bank = 0xd134,
           .pal_file = 0xcc80, .pal_work = 0x970e, .pal_cur = 0x9a0e, .pcx_now = 0x0501, .vga_bank = 0x04f8,
           .text_x = 0xcc58, .bigfont = 0x948a },
    .isr_count = 0x01da, .isr_busy = 0x01de, .isr_ticks = 0x01dc, .tick_count = 0x0504,
    .joy_on = 0x1210, .cyc_on = 0xcc4e, .cyc_table = 0xcc42, .radar_count = 0x719e,
    .music_fade = 0x04fa, .slowpal = 0xd47d, .bank_fn = 0xcc50, .page_fn = 0xcc54,
    .snd_rate = 0xcfbc, .music_vol = 0xcf88, .music_end = 0xcf86, .music_handle = 0x0ea0,
};
const fe_module *harry2_module(void) { return &M; }

#define KS(k)   B(0x8568 + (k))
#define IN(i)   B(0x8560 + (i))
#define CREDITS B(0xd44c + 0x1d)
#define COUNT   W(0x0e9e)
#define SAVED   DW(0x0ea6)                 /* the background behind the digit (45 rows) */

static uint32_t pstr(const char *s)
{
    uint8_t *d = FP(SCRATCH(0x200)); size_t n = strlen(s); if (n > 255) n = 255;
    d[0] = (uint8_t)n; memcpy(d + 1, s, n); return SCRATCH(0x200);
}
static int key(void) { return IN(4) | IN(5) | KS(0x1c) | KS(0x39) | KS(1); }

/* s0000_0038 */
void harry2_main(void)
{
    fe_units_init();
    tp_mark(0x9384); tp_release(0x9384);  /* (the graphics unit marked the heap there) */
    SAVED = tp_getmem(0x3841);
    fe_init_screen();
    g_load_bigfont(pstr("harry1.jft"));
    g_screen(0);
    g_load_pcx(pstr("cont3.pcx"));
    static const uint8_t grey[6] = { 0x1e, 0x1e, 0x1e, 0x32, 0x32, 0x32 };
    g_dac_write(0xfd, 6, grey);
    fe_load_bbk("contdig.ico", 0x1078, 100);
    char s[300];
    snprintf(s, sizeof s, "CREDITS: %u", CREDITS);
    g_bigtext(0xf0, 0xb9, pstr(s));
    fe_music_load("continue.mod", 0);
    fe_snd_start();
    fe_music_play();
    B(M.music_vol) = 0xff;
    g_screen(1);
    COUNT = 0;
    memmove(FP(SAVED), LP(0xa000, 0x3e80), 0x3840);
    for (;;) {
        if (COUNT <= 9) {
            memmove(LP(0xa000, 0x3e80), FP(SAVED), 0x3840);
            fe_blit(DW(0x1078 + COUNT * 4), 0x8c, 0x32, 0);
        }
        for (uint32_t i = 1; ; i++) {          /* two seconds, or a key */
            fe_delay(2);
            if (key() || i == 1000) break;
        }
        COUNT++;
        if (key() || COUNT == 10) break;
    }
    fe_fade_out();
    fe_music_stop();
    fe_music_free();
    if (COUNT < 10) {
        CREDITS--;
        m_save_cfg();
        tp_halt(0x0a);
    }
    tp_halt(0x64);
}
