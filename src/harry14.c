/* HARRY14.-0: the intro (CARNAGE runs it after the logos when it exists).  Bank INTRO.-0:
 * INTRO.DLG is read into 70 line blocks, SEB3.MOD plays, then "S[starbase.pcx]",
 * "=Space Station Liberty", "P2", "=High above Earth (2030 AD).", "P2" and the script up to
 * "-EOT-" (see dlg.c).  Exit 0; fire / thrust / Enter / Esc during a wait: 0Ah. */
#include <string.h>
#include "mem.h"
#include "sys.h"
#include "gfx.h"
#include "vf.h"
#include "fe.h"
#include "dlg.h"

static const fe_module M = {
    .file = "HARRY14.-0", .dgroup = 0x07cb,
    .sys = { .heap = 0x0eb2, .rand = 0x0eda, .tmp = 0xe2dc },
    .u = { .cfg = 0xdf76, .keys = 0x9da6, .keysnap = 0x9092, .inputs = 0x908a, .joyin = 0xdf5a, .swap = 0x0238,
           .demo = 0x0e9c, .keys_held = 0x9ea8, .last_scan = 0x9ea7,
           .vf_eof = 0xdc3a, .vf_size = 0xdc5a, .vf_open = 0xdd6c, .vf_disk = 0xdd6d, .vf_bank = 0xdc5e,
           .pal_file = 0xd7aa, .pal_work = 0xa238, .pal_cur = 0xa538, .pcx_now = 0x0553, .vga_bank = 0x054a,
           .text_x = 0xd782, .bigfont = 0x9fb4 },
    .isr_count = 0x022c, .isr_busy = 0x0230, .isr_ticks = 0x022e, .tick_count = 0x0556, .no_poll = 0x0058,
    .joy_on = 0x1d3a, .cyc_on = 0xd778, .cyc_table = 0xd76c, .radar_count = 0x7cc8,
    .music_fade = 0x054c, .slowpal = 0xdfa7, .bank_fn = 0xd77a, .page_fn = 0xd77e,
    .snd_rate = 0xdae6, .music_vol = 0xdab2, .music_end = 0xdab0, .music_handle = 0x14d2,
};
const fe_module *harry14_module(void) { return &M; }

static const dlg_cfg D = {
    .speaker = 0x10f4, .anim_spk = 0x10f5, .faces = 0x1ba2, .buf = 0x1276, .lines = 0x115a,
    .line_size = 0x7a, .abort = 0x115c, .free_lines = 1, .intro = 1,
};

static uint32_t pstr(const char *s)
{
    uint8_t *d = FP(SCRATCH(0x200)); size_t n = strlen(s); if (n > 255) n = 255;
    d[0] = (uint8_t)n; memcpy(d + 1, s, n); return SCRATCH(0x200);
}

/* s0000_0b22 */
void harry14_main(void)
{
    DLG = &D;
    fe_units_init();
    DW(M.sys.rand) = 1000;                       /* RandSeed */
    B(U.vf_bank) = 8; memcpy(LP(DSEG, (uint16_t)(U.vf_bank + 1)), "intro.-0", 8);
    tp_mark(0x9eae); tp_release(0x9eae);
    for (int i = 1; i <= 70; i++) DW(D.lines + i * 4) = tp_getmem(0x7b);
    fe_init_screen();
    B(U.pcx_now) = 0;
    DW(D.buf) = tp_getmem(0xfa00);
    fe_load_bbk("faces.ico", D.faces, 100);
    g_load_bigfont(pstr("harry1.jft"));
    B(D.anim_spk) = 4;
    dlg_load(pstr("intro.dlg"));
    fe_music_load("seb3.mod", 1);
    fe_snd_start();
    fe_music_play();
    B(M.music_vol) = 0xff;
    dlg_cmd("S[starbase.pcx]");
    dlg_cmd("=Space Station Liberty");
    dlg_cmd("P2");
    dlg_cmd("=High above Earth (2030 AD).");
    dlg_cmd("P2");
    dlg_run();
    fe_fade_out();
    fe_music_stop(); fe_music_free();
    tp_halt(0);
}
