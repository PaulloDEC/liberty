/* Front-end runtime: the shared units of the front-end programs.  See fe.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mem.h"
#include "files.h"
#include "gfx.h"
#include "input.h"
#include "vf.h"
#include "fe.h"
#include "snd.h"
#include "game.h"

const fe_module *FE;
static char music_name[32];

/* the head of a busy loop that only watches the key state (the tests sample the screen there,
 * as they do at the original's loop heads) */
void (*fe_point_hook)(void);

/* sound effects: a .4BT sample from the current bank (s133d_05f8 in each module's copy of the
 * mixer unit) and a play request (s133d_0436: sample, pitch, volume, channel) */
static int fe_sfx_next = 200;
#define SFX_SLOT(id) (16 + (((id) - 200) & 31))     /* (HARRY5 uses slots 1-15) */
int fe_sfx_load(const char *name)
{
    int id = fe_sfx_next++;
    if (B(U.cfg) == 2 || B(U.cfg) == 3) snd_sfx_load(SFX_SLOT(id), U.vf_bank, name);
    return id;
}
void fe_sfx(int id, int pitch, int vol, int chan) { if (B(U.cfg) == 2 || B(U.cfg) == 3) snd_sfx(chan, vol, pitch, SFX_SLOT(id)); }

/* Sound Blaster DSP found at 210h..280h?  (no hook: absent, as the reference emulator reports) */
int (*fe_sb_probe_hook)(void);
int fe_sb_probe(void) { return fe_sb_probe_hook ? fe_sb_probe_hook() : 0; }

/* load the module image (relocated at FE_BASE), DGROUP, heap and the units' layouts */
int fe_boot(const fe_module *m)
{
    FILE *f = fs_open(m->file, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc((size_t)n);
    if (fread(d, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(d); return 0; }
    fclose(f);
    uint16_t lastp = d[2] | d[3] << 8, npages = d[4] | d[5] << 8, nrel = d[6] | d[7] << 8, hdr = d[8] | d[9] << 8;
    uint16_t ss = d[0x0e] | d[0x0f] << 8, sp = d[0x10] | d[0x11] << 8, reloff = d[0x18] | d[0x19] << 8;
    long size = (long)npages * 512 - (lastp ? 512 - lastp : 0);
    memset(MEM, 0, MEM_SIZE);
    memcpy(MEM + FE_BASE * 16, d + hdr * 16, (size_t)(size - hdr * 16));
    for (int i = 0; i < nrel; i++) {
        uint16_t o = d[reloff + 4 * i] | d[reloff + 4 * i + 1] << 8, s = d[reloff + 4 * i + 2] | d[reloff + 4 * i + 3] << 8;
        uint8_t *p = MEM + (FE_BASE + s) * 16 + o;
        uint16_t v = (uint16_t)((p[0] | p[1] << 8) + FE_BASE); p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    }
    free(d);
    FE = m; g_sys = m->sys; U = m->u;
    DSEG = (uint16_t)(FE_BASE + m->dgroup);
    uint16_t heap = (uint16_t)(FE_BASE + ss + (sp >> 4));
    W(g_sys.heap) = 0; W(g_sys.heap + 2) = heap;
    W(g_sys.heap + 4) = 0; W(g_sys.heap + 6) = heap;
    W(g_sys.heap + 8) = 0; W(g_sys.heap + 10) = 0xa000;
    W(g_sys.heap + 12) = 0; W(g_sys.heap + 14) = heap;
    return 1;
}

/* s00ec_01af: whole palette to the DAC after waiting for vertical retrace (the "slow palette"
 * CFG option only changes how the bytes are written) */
void fe_set_palette(uint16_t pal) { g_set_palette(((uint32_t)DSEG << 16) | pal); }

/* s00ec_0619: fade the working palette to black (with "music fade" the music volume drops too) */
int fe_clean_fades;      /* Enhanced (fades = clean): a fade of a picture nobody can see is instant */
void fe_fade_out(void)
{
    if (FE->cyc_on) B(FE->cyc_on) = 0;
    memmove(LP(DSEG, U.pal_cur), LP(DSEG, U.pal_work), 0x300);
    if (fe_clean_fades && !g_screen_on && !(FE->music_fade && B(FE->music_fade))) {
        memset(LP(DSEG, U.pal_cur), 0, 0x300);
        fe_set_palette(U.pal_cur);
        return;
    }
    uint8_t done;
    do {
        done = 1;
        for (int i = 0; i < 0x300; i++) if (B(U.pal_cur + i)) { B(U.pal_cur + i)--; done = 0; }
        if (FE->music_fade && B(FE->music_fade) && B(FE->music_vol) > 0x0a) B(FE->music_vol) -= 0x0a;
        fe_set_palette(U.pal_cur);
    } while (!done);
}

/* s00ec_0678: fade from black up to the working palette */
void fe_fade_in(void)
{
    if (FE->cyc_on) B(FE->cyc_on) = 0;
    memset(LP(DSEG, U.pal_cur), 0, 0x300);
    uint8_t done;
    do {
        done = 1;
        for (int i = 0; i < 0x300; i++) if (B(U.pal_cur + i) < B(U.pal_work + i)) { B(U.pal_cur + i)++; done = 0; }
        if (FE->music_fade && B(FE->music_fade)) { if (B(FE->music_vol) < 0xf5) B(FE->music_vol) += 0x0a; else B(FE->music_vol) = 0xff; }
        fe_set_palette(U.pal_cur);
    } while (!done);
}

/* s00ec_00d3: needs -RUN; mode 13h (both SVGA banks cleared if already in it) */
void fe_init_screen(void)
{
    if (!tp_has_param("-RUN")) tp_halt(0xff);
    g_video_mode = 0x13;
    for (int b = 0; b < 2; b++) { g_vga_bank((uint8_t)b); memset(LP(0xa000, 0), 0, 0xfa00); }
    g_vga_bank(0); g_vga_page(0);
}

static int sb(void) { uint8_t d = B(U.cfg); return d >= 2 && d <= 3; }

/* s020b_04af (SB only): load "<name minus 'mod'>4md" from the current bank; HARRY9 and HARRY14
 * ask for the samples halved */
void fe_music_load(const char *name, int halve)
{
    if (!sb()) return;
    size_t n = strlen(name);
    if (n < 3 || n > 28) return;
    memcpy(music_name, name, n - 3); memcpy(music_name + n - 3, "4md", 4);
    snd_music_load(U.vf_bank, music_name, halve);
    W(FE->music_handle) = 1;
}

/* s0170_06ab: start the SB mixer: mixing rate 16384 (CFG 2) or 8192 Hz (3) */
void fe_snd_start(void)
{
    if (!sb()) return;
    B(FE->music_vol) = 0xff;
    W(FE->snd_rate) = B(U.cfg) == 2 ? 0x4000 : 0x2000;   /* (1e6 / (1e6 / (v << 10))) */
    snd_start(B(U.cfg), FE->music_vol);
}

/* s0170_08f6: play the loaded song from the start (channels stay muted if music is off) */
void fe_music_play(void)
{
    if (!sb()) return;
    B(FE->music_end) = 0;
    snd_play(B(U.cfg + 3) != 0);
}

/* Enhanced (not in the DOS game): the song a previous program left playing becomes this one's,
 * as if fe_music_load / fe_snd_start / fe_music_play had run; 0 if there is none */
int fe_music_adopt(void)
{
    if (!sb() || !snd_running()) return 0;
    W(FE->music_handle) = 1;
    W(FE->snd_rate) = B(U.cfg) == 2 ? 0x4000 : 0x2000;
    B(FE->music_end) = 0;
    B(FE->music_vol) = 0xff;
    snd_volume_attach(FE->music_vol);
    return 1;
}

/* s0170_0888: stop the SB output */
void fe_music_stop(void)
{
    if (!sb() || W(FE->snd_rate) == 0) return;
    snd_stop();
    W(FE->snd_rate) = 0;
}

/* s0170_094e: release the song */
void fe_music_free(void) { if (sb()) snd_free(); W(FE->music_handle) = 0; }

void fe_delay(uint16_t ms) { tp_delay(ms); }

/* unit initialisations common to the front-end programs: bank name (s02b9_0552), CFG/TOP
 * (s046c_00b2), joystick reported absent (s001d_0469 / s044e) */
void fe_units_init(void)
{
    static const char bank[] = "harry.-0";
    B(U.vf_bank) = (uint8_t)(sizeof bank - 1); memcpy(LP(DSEG, (uint16_t)(U.vf_bank + 1)), bank, sizeof bank - 1);
    m_load_cfg();
    B(FE->joy_on) = 0; B(U.cfg + 1) = 0;
}

/* s001d_0361 (body of the INT 8 handler, 54.6 Hz): joystick, input poll, counters, speaker
 * effects, palette cycling; the music-end flag comes from the mixer */
void fe_timer_tick(void)
{
    B(FE->isr_count)++;
    if (!FE->no_poll || B(FE->no_poll) == 0) in_poll();
    if (FE->snd_rate && W(FE->snd_rate) && snd_looped()) B(FE->music_end) = 1;
    if (B(FE->isr_busy)) return;
    B(FE->isr_busy) = 1;
    W(FE->isr_ticks)++;
    W(FE->tick_count)++;
    if (W(FE->isr_ticks) % 3 == 0 && B(FE->cyc_on)) {
        for (int i = 1; i <= 5; i++)
            if (W(FE->cyc_table + i * 2) > 0) g_pal_cycle(B(FE->cyc_table + 1 + i * 2), B(FE->cyc_table + i * 2), 1);
        /* the radar colours (CFG "radar mode") */
        if (B(U.cfg + 0x34) && FE->radar_count && W(FE->radar_count) > 0) g_pal_cycle(0xe0, 0xfe, 1);
    }
    B(FE->isr_busy) = 0;
}

/* ---------------------------------------------------------------- boxes */
/* s02c4_0b1f: filled box x1..x2-1, y1..y2 */
void fe_fill_box(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint8_t c)
{
    for (uint16_t y = y1; y <= y2; y++) memset(LP(0xa000, (uint16_t)(y * 320 + x1)), c, (uint16_t)(x2 - x1));
}
/* s02c4_0bd6: box outline (top / bottom rows x1..x2-1, sides x1 and x2) */
void fe_frame_box(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint8_t c)
{
    memset(LP(0xa000, (uint16_t)(y1 * 320 + x1)), c, (uint16_t)(x2 - x1));
    memset(LP(0xa000, (uint16_t)(y2 * 320 + x1)), c, (uint16_t)(x2 - x1));
    for (uint16_t y = y1; y <= y2; y++) { *LP(0xa000, (uint16_t)(y * 320 + x1)) = c; *LP(0xa000, (uint16_t)(y * 320 + x2)) = c; }
}
/* HARRY9 s0000_122b / HARRY11 s0000_0000: rectangle outline x1..x2, y1..y2 inclusive (on VRAM,
 * stride 320; a box two rows high draws its sides 65536 times as in the original) */
void fe_rect(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint8_t c)
{
    if (y2 < y1 || x2 < x1) return;
    uint16_t w = (uint16_t)(x2 - x1 + 1), h = (uint16_t)(y2 - y1 + 1);
    uint16_t di = (uint16_t)(y1 * 320 + x1);
    memset(LP(0xa000, di), c, w); di = (uint16_t)(di + 320);
    uint16_t n = (uint16_t)(h - 2);
    do { *LP(0xa000, di) = c; *LP(0xa000, (uint16_t)(di + w - 1)) = c; di = (uint16_t)(di + 320); } while (--n);
    memset(LP(0xa000, di), c, w);
}

/* HARRY11 s0177_0143: filled block x1..x2, y1..y2 inclusive (rows of x2-x1+1 bytes) */
void fe_fill_block(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint8_t c)
{
    uint16_t w = (uint16_t)(x2 - x1 + 1), h = (uint16_t)(y2 - y1 + 1), di = (uint16_t)(y1 * 320 + x1);
    do { for (uint16_t k = 0; k < w; k++) *LP(0xa000, (uint16_t)(di + k)) = c; di = (uint16_t)(di + 320); } while (--h);
}

/* Val(s, v, code) for a LongInt, 0 when the conversion fails (HARRY9 s01ec_0031 and the
 * modules that call Val directly and ignore the error position) */
int fe_val_err(const char *s, int32_t *out)
{
    int i = 0, neg = 0; uint32_t v = 0; int any = 0;
    while (s[i] == ' ') i++;
    if (s[i] == '-') { neg = 1; i++; } else if (s[i] == '+') i++;
    if (s[i] == '$') {
        i++;
        for (; s[i]; i++) {
            int c = s[i], d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0 || v > 0x0fffffff) { *out = 0; return 1; }
            v = v * 16 + (uint32_t)d; any = 1;
        }
    } else {
        for (; s[i]; i++) {
            if (s[i] < '0' || s[i] > '9') { *out = 0; return 1; }
            if (v > 214748364u) { *out = 0; return 1; }
            v = v * 10 + (uint32_t)(s[i] - '0'); any = 1;
            if (v > 0x7fffffffu + (uint32_t)neg) { *out = 0; return 1; }
        }
    }
    if (!any) { *out = 0; return 1; }
    *out = neg ? -(int32_t)v : (int32_t)v;
    return 0;
}
int32_t fe_val(const char *s) { int32_t v; fe_val_err(s, &v); return v; }


/* HARRY9 s0000_0000 / s01c2_0108 (and the other modules' copies): masked blit of a (w, h, pixels) image to VRAM with clipping to
 * 320x200; non-zero pixels get `add` added.  (Images that end exactly at x = 320 or y = 200 are
 * still drawn unclipped, one column too far, as in the original.) */
void fe_blit(uint32_t img, int16_t x, int16_t y, uint8_t add) { fe_blit_to(img, 0xa0000000u, x, y, add); }
/* (into any 320-wide buffer) */
void fe_blit_to(uint32_t img, uint32_t dst, int16_t x, int16_t y, uint8_t add)
{
    uint16_t w = *(uint16_t *)FP(img), h = *(uint16_t *)FP(img + 2);
    uint16_t sx = 0, sy = 0, cw = w;
    int16_t x2 = (int16_t)(x + w - 1), y2 = (int16_t)(y + h - 1);
    if (!(x >= 0 && y >= 0 && x2 <= 320 && y2 <= 200)) {
        if (x2 <= 0 || x >= 320 || y2 <= 0 || y >= 200) return;
        if (x2 >= 320) cw = (uint16_t)(w - (x2 - 320) - 1);
        if (x < 0) sx = (uint16_t)-x;
        if (y < 0) sy = (uint16_t)-y;
        if (y2 >= 200) h = (uint16_t)(h - (y2 - 200) - 1);
        cw = (uint16_t)(cw - sx); h = (uint16_t)(h - sy);
    }
    uint16_t di = (uint16_t)((uint16_t)dst + (y + sy) * 320 + x + sx), dseg = (uint16_t)(dst >> 16);
    uint16_t si = (uint16_t)((uint16_t)img + 4 + (uint16_t)(sy * w) + sx);
    uint16_t seg = (uint16_t)(img >> 16);
    do {
        uint16_t c = cw, s = si, d = di;
        do {
            uint8_t p = *LP(seg, s++);
            if (p) *LP(dseg, d) = (uint8_t)(p + add);
            d++;
        } while (--c);
        di = (uint16_t)(di + 320); si = (uint16_t)(si + w);
    } while (--h);
}


/* HARRY9 s01c2_0019 / HARRY2 s002a_0019: load a BBK / ICO (consecutive (w, h, pixels) images)
 * into GetMem blocks, far pointers in the table at DS:table (index range 0..max) */
void fe_load_bbk(const char *name, uint16_t table, uint16_t max)
{
    uint8_t *ps = FP(SCRATCH(0x200)); size_t ln = strlen(name); ps[0] = (uint8_t)ln; memcpy(ps + 1, name, ln);
    vf_open(SCRATCH(0x200));
    for (uint16_t i = 0; !B(U.vf_eof); i++) {
        vf_read(SCRATCH(0), 2); vf_read(SCRATCH(2), 2);
        uint16_t w = *(uint16_t *)FP(SCRATCH(0)), h = *(uint16_t *)FP(SCRATCH(2));
        vf_skip(-4);
        uint16_t sz = (uint16_t)(w * h + 4);
        if (tp_maxavail() < sz) {
            g_text_mode();
            tp_halt(0xff);
        }
        uint32_t p = tp_getmem(sz);
        if (i > max) tp_runerror(201);
        DW(table + i * 4) = p;
        vf_read(p, sz);
    }
    vf_close();
}

