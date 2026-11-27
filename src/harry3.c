/* HARRY3.-0: mission briefings and endings, "<dialogue> <music> [END <ending dialogue>]"
 * (CARNAGE: "MISSIONn.DLG seb3.mod", after a mission "MISSIONn.DLG seb3.mod END MISmEND.DLG",
 * after the last "MIS4END.DLG seb3.mod").  "S[starbase.pcx]", "=Back at Starbase Liberty...",
 * "P2", then the ending dialogue if given and the dialogue (see dlg.c), from HARRY.-0, in 200
 * line blocks.  Exit 0; fire / Enter / Esc during a wait: 0Ah. */
#include <string.h>
#include "mem.h"
#include "sys.h"
#include "gfx.h"
#include "vf.h"
#include "fe.h"
#include "dlg.h"

static const fe_module M = {
    .file = "HARRY3.-0", .dgroup = 0x07c4,
    .sys = { .heap = 0x0eb2, .rand = 0x0eda, .tmp = 0xe4e2 },
    .u = { .cfg = 0xe17c, .keys = 0x9fac, .keysnap = 0x9298, .inputs = 0x9290, .joyin = 0xe160, .swap = 0x0238,
           .demo = 0x0e9c, .keys_held = 0xa0ae, .last_scan = 0xa0ad,
           .vf_eof = 0xde40, .vf_size = 0xde60, .vf_open = 0xdf72, .vf_disk = 0xdf73, .vf_bank = 0xde64,
           .pal_file = 0xd9b0, .pal_work = 0xa43e, .pal_cur = 0xa73e, .pcx_now = 0x0553, .vga_bank = 0x054a,
           .text_x = 0xd988, .bigfont = 0xa1ba },
    .isr_count = 0x022c, .isr_busy = 0x0230, .isr_ticks = 0x022e, .tick_count = 0x0556, .no_poll = 0x0058,
    .joy_on = 0x1f40, .cyc_on = 0xd97e, .cyc_table = 0xd972, .radar_count = 0x7ece,
    .music_fade = 0x054c, .slowpal = 0xe1ad, .bank_fn = 0xd980, .page_fn = 0xd984,
    .snd_rate = 0xdcec, .music_vol = 0xdcb8, .music_end = 0xdcb6, .music_handle = 0x16d8,
};
const fe_module *harry3_module(void) { return &M; }

static const dlg_cfg D = {
    .speaker = 0x10f0, .anim_spk = 0x10f1, .faces = 0x1da8, .buf = 0x115a, .lines = 0x115a,
    .line_size = 0xa0, .abort = 0x1158, .free_lines = 0, .intro = 0,
};

static uint32_t pstr(const char *s)
{
    uint8_t *d = FP(SCRATCH(0x200)); size_t n = strlen(s); if (n > 255) n = 255;
    d[0] = (uint8_t)n; memcpy(d + 1, s, n); return SCRATCH(0x200);
}
static const char *param(int i) { return i < tp_argc ? tp_argv[i] : ""; }

/* s0000_0ad4 */
void harry3_main(void)
{
    DLG = &D;
    fe_units_init();
    DW(M.sys.rand) = 1000;                       /* RandSeed */
    tp_mark(0xa0b4); tp_release(0xa0b4);
    for (int i = 1; i <= 200; i++) DW(D.lines + i * 4) = tp_getmem(0xa1);
    fe_init_screen();
    B(U.pcx_now) = 0;
    DW(D.buf) = tp_getmem(0xfa00);               /* (in line block 0's pointer) */
    fe_load_bbk("faces.ico", D.faces, 100);
    g_load_bigfont(pstr("harry1.jft"));
    vf_open(pstr(param(1)));                     /* (left open: only an existence check) */
    B(D.anim_spk) = 4;
    fe_music_load(param(2), 0);
    fe_snd_start();
    fe_music_play();
    B(M.music_vol) = 0xff;
    dlg_cmd("S[starbase.pcx]");
    dlg_cmd("=Back at Starbase Liberty...");
    dlg_cmd("P2");
    if (!strcmp(param(3), "END")) { dlg_load(pstr(param(4))); dlg_run(); }
    dlg_load(pstr(param(1)));
    dlg_run();
    fe_fade_out();
    fe_music_stop(); fe_music_free();
    tp_halt(0);
}
