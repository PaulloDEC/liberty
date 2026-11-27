/* HARRY13.-0: the logo screens (Apogee with its jingle, SubZero, IBI).  Any of Fire, Esc,
 * Enter, Ctrl or Space skips (exit code 0Ah); otherwise exit code 0. */
#include "mem.h"
#include "gfx.h"
#include "fe.h"
#include "game.h"

static const fe_module M = {
    .file = "HARRY13.-0", .dgroup = 0x0633,
    .sys = { .heap = 0x0e5c, .rand = 0x0e84, .tmp = 0xd440 },
    .u = { .cfg = 0xd0c6, .keys = 0x8f0a, .keysnap = 0x81f6, .inputs = 0x81ee, .joyin = 0xd0be, .swap = 0x01e2,
           .demo = 0x0e46, .keys_held = 0x900c, .last_scan = 0x900b,
           .vf_eof = 0xcd9e, .vf_size = 0xcdbe, .vf_open = 0xced0, .vf_disk = 0xced1, .vf_bank = 0xcdc2,
           .pal_file = 0xc90e, .pal_work = 0x939c, .pal_cur = 0x969c, .pcx_now = 0x04fd, .vga_bank = 0x04f4,
           .text_x = 0, .bigfont = 0x9118, .font = 0x9318 },
    .isr_count = 0x01d6, .isr_busy = 0x01da, .isr_ticks = 0x01d8, .tick_count = 0x0500, .no_poll = 0x0002,
    .joy_on = 0x0e9e, .cyc_on = 0xc8dc, .cyc_table = 0xc8d0, .radar_count = 0x6e2c,
    .music_fade = 0x04f6, .slowpal = 0xd0f7, .bank_fn = 0xc8de, .page_fn = 0xc8e2,
    .snd_rate = 0xcc4a, .music_vol = 0xcc16, .music_end = 0xcc14, .music_handle = 0x0e98,
};

static uint32_t pstr(const char *s)
{
    uint8_t *d = FP(SCRATCH(0)); size_t n = 0; while (s[n]) { d[1 + n] = (uint8_t)s[n]; n++; }
    d[0] = (uint8_t)n; return SCRATCH(0);
}
#define KS(k) B(U.keysnap + (k))

/* s0000_0000: wait n ms; Fire / Esc / Enter / Ctrl / Space: fade out (with the music), stop the
 * music and leave with exit code 0Ah */
static void wait(uint16_t n)
{
    for (uint16_t i = 1; i <= n; i++) {
        if (B(U.inputs + 4) || KS(0x1c) || KS(0x1d) || KS(0x39) || KS(1)) {
            B(M.music_fade) = 1;
            fe_fade_out();
            if (W(M.snd_rate) > 0) { fe_music_stop(); fe_music_free(); }
            tp_halt(0x0a);
        }
        fe_delay(1);
    }
}

static void show(const char *pcx)
{
    g_screen(0);
    g_load_pcx(pstr(pcx));
    fe_fade_out();
    g_screen(1);
    fe_fade_in();
}

/* s0000_016f */
void harry13_main(void)
{
    fe_units_init();
    fe_init_screen();
    /* s0000_0089: Apogee logo with its tune (to the tune's end, else one second) */
    fe_music_load("apogee.mod", 0);
    fe_snd_start();
    fe_music_play();
    B(M.music_fade) = 0; B(M.music_vol) = 0xff;
    show("apogee.pcx");
    if (W(M.snd_rate) > 0) {
        do wait(1); while (!B(M.music_end));
        fe_music_stop();
    } else wait(1000);
    fe_fade_out();
    /* s0000_0110: SubZero and IBI */
    show("sub-0.pcx"); wait(1000); fe_fade_out();
    show("ibi.pcx"); wait(1000); fe_fade_out();
    tp_halt(0);
}

const fe_module *harry13_module(void) { return &M; }
