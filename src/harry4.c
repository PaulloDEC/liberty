/* HARRY4.-0: the end-of-mission animation, "<missionN.rob> Mn" (CLEAR.MOD).  A ROB file: a
 * frame count, a table of (offset, size) per frame, a PCX first frame, then delta frames (skip,
 * count-1, bytes...).  Every frame lasts 9 retraces; with a one-in-three chance per frame the
 * colour 0 flashes with BOOM3.4BT on the next of four channels (missions 1-3: red, and the
 * display start moves down three lines for that frame; mission 4: white).  No key ends it.
 * Mn marks mission n completed (CFG+14h+n, which unlocks mission 4) and CFG / TOP are saved;
 * afterwards the palette fades out and the exit code is 0. */
#include <string.h>
#include "mem.h"
#include "sys.h"
#include "gfx.h"
#include "vf.h"
#include "game.h"
#include "fe.h"

static const fe_module M = {
    .file = "HARRY4.-0", .dgroup = 0x0605,
    .sys = { .heap = 0x0c84, .rand = 0x0cac, .tmp = 0x620c },
    .u = { .cfg = 0x5ea6, .keys = 0x1ff0, .keysnap = 0x12c2, .inputs = 0x12ba, .joyin = 0x1fe8,
           .keys_held = 0x20f2, .last_scan = 0x20f1,
           .vf_eof = 0x5b84, .vf_size = 0x5ba4, .vf_open = 0x5cb6, .vf_disk = 0x5cb7, .vf_bank = 0x5ba8,
           .pal_work = 0x2482, .pal_cur = 0x2782, .vga_bank = 0x0320 },
    .cyc_on = 0x59c2, .music_fade = 0x0322, .bank_fn = 0x59c4, .page_fn = 0x59c8,
    .snd_rate = 0x5a30, .music_vol = 0x59fc, .music_end = 0x59fa, .music_handle = 0x12b8,
};
const fe_module *harry4_module(void) { return &M; }

#define FRAME   B(0x0002)                 /* next delta frame (starts at 1) */
#define CHAN_A  B(0x0004)                 /* effect channels of the two kinds of flash */
#define CHAN_B  B(0x0006)
#define BUF     DW(0x0d40)
#define BOOM    W(0x0d46)

static uint32_t offs[256]; static uint16_t sizes[256]; static uint8_t nframes;

static uint32_t pstr(const char *s)
{
    uint8_t *d = FP(SCRATCH(0x200)); size_t n = strlen(s); if (n > 255) n = 255;
    d[0] = (uint8_t)n; memcpy(d + 1, s, n); return SCRATCH(0x200);
}
static void set_bank(const char *b) { size_t n = strlen(b); B(U.vf_bank) = (uint8_t)n; memcpy(LP(DSEG, (uint16_t)(U.vf_bank + 1)), b, n); }
static void vsync(void) { if (g_vsync_hook) g_vsync_hook(); }
static void color0(uint8_t r, uint8_t g, uint8_t b) { uint8_t c[3] = { r, g, b }; g_dac_write(0, 3, c); }

/* s0000_032e: n-1 retraces */
static void retraces(uint8_t n) { for (uint8_t i = 1; i + 1 <= n; i++) vsync(); }

/* s0000_025f / s0000_0000: the PCX first frame and its palette, at once */
static void first_frame(void)
{
    vf_read(SCRATCH(0), 4);
    uint32_t size = *(uint32_t *)FP(SCRATCH(0));
    uint32_t p = tp_getmem((uint16_t)size);       /* (never freed) */
    vf_read(p, (uint16_t)size);
    uint8_t pal[0x300];
    memcpy(pal, FP(p + (uint16_t)(size - 0x300)), 0x300);
    for (int i = 0; i < 0x300; i++) pal[i] >>= 2;
    g_dac_write(0, 0x300, pal);
    uint16_t pos = 0x80, seg = (uint16_t)(p >> 16), off = (uint16_t)p;
    for (uint16_t y = 0; y < 200; y++) {
        uint16_t x = 0;
        while (x < 320) {
            uint8_t b = *LP(seg, (uint16_t)(off + pos++));
            if ((b & 0xc0) != 0xc0) { *LP(0xa000, (uint16_t)(y * 320 + x)) = b; x++; }
            else {
                uint8_t c = *LP(seg, (uint16_t)(off + pos++));
                for (uint16_t k = 0; k < (b & 0x3f); k++) *LP(0xa000, (uint16_t)(y * 320 + x + k)) = c;
                x = (uint16_t)(x + (b & 0x3f));
            }
        }
    }
}

/* s0000_0217 / s0000_018f: the next delta frame */
static void next_frame(void)
{
    vf_seek(offs[FRAME]);
    vf_read(BUF, sizes[FRAME]);
    FRAME++;
    uint16_t pos = 0, dst = 0, bs = (uint16_t)(BUF >> 16), bo = (uint16_t)BUF;
    while (dst < 0xf9ff) {
        dst = (uint16_t)(dst + *LP(bs, (uint16_t)(bo + pos))); pos++;
        if (dst == 0xf9ff) continue;
        uint16_t cnt = (uint16_t)(*LP(bs, (uint16_t)(bo + pos)) + 1); pos++;
        for (uint16_t k = 0; k < cnt; k++) *LP(0xa000, (uint16_t)(dst + k)) = *LP(bs, (uint16_t)(bo + pos + k));
        dst = (uint16_t)(dst + cnt); pos = (uint16_t)(pos + cnt);
    }
}

/* s0000_036f (missions 1-3) / s0000_042c (mission 4) */
static void play(int last)
{
    for (uint16_t i = 1; i <= nframes; i++) {
        if (!last) g_set_start(0);
        color0(0, 0, 0);
        if (tp_random(3) == 0) {                   /* s0000_02d1 / s0000_03d6 */
            uint8_t *ch = last ? &CHAN_B : &CHAN_A;
            int pitch = (int)tp_random(5) - 10;
            fe_sfx(BOOM, pitch, 0x40, *ch);
            if (++*ch > 3) *ch = 0;
            if (!last) { g_set_start(0xf0); color0(0x38, 0x1d, 0x1d); }
            else color0(0x38, 0x38, 0x38);
        }
        next_frame();
        retraces(10);
        if (i == nframes) break;
    }
}

/* s0000_04bd */
void harry4_main(void)
{
    fe_units_init();
    FE_POINT();                                  /* (the keyboard unit's init flushes the BIOS buffer) */
    tp_mark(0x20f8); tp_release(0x20f8);
    set_bank("sfx.-0");
    BOOM = (uint16_t)fe_sfx_load("boom3.4bt");
    set_bank("harry.-0");
    fe_music_load("clear.mod", 0);
    fe_snd_start();
    fe_music_play();
    B(M.music_vol) = 0xff;
    fe_init_screen();
    BUF = tp_getmem(0xffff);
    const char *rob = tp_argc > 1 ? tp_argv[1] : "", *m = tp_argc > 2 ? tp_argv[2] : "";
    vf_open(pstr(rob));
    vf_read(SCRATCH(0), 1); nframes = *FP(SCRATCH(0));
    for (uint16_t i = 1; i <= nframes; i++) {
        vf_read(SCRATCH(0), 4); offs[i] = *(uint32_t *)FP(SCRATCH(0));
        vf_read(SCRATCH(0), 2); sizes[i] = *(uint16_t *)FP(SCRATCH(0));
    }
    first_frame();
    for (int k = 1; k <= 4; k++) {                 /* missions completed (CFG+15h..18h) */
        char mk[3] = { 'M', (char)('0' + k), 0 };
        if (!B(U.cfg + 0x14 + k)) B(U.cfg + 0x14 + k) = !strcmp(m, mk);
    }
    m_save_cfg();
    if (!strcmp(m, "M1") || !strcmp(m, "M2") || !strcmp(m, "M3")) play(0);
    if (!strcmp(m, "M4")) play(1);
    vf_close();
    color0(0, 0, 0);
    memcpy(LP(DSEG, U.pal_work), g_dac, 0x300);
    memcpy(LP(DSEG, U.pal_cur), g_dac, 0x300);
    B(M.music_fade) = 1;
    fe_fade_out();
    fe_music_stop();
    tp_halt(0);
}
