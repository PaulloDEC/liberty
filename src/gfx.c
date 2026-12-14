/* HARRY5 graphics unit (original segment 10f8).
 * screen_buf0: off-screen frame, 408 bytes per row; offsets wrap inside its 64 KB segment.
 * screen_buf1: tile graphics (MISSIONn.CHR) during play, 256 bytes per tile. */
#include "h5vars.h"
#include "gfx.h"
#include "units.h"
#include "engine.h"

#define BUF_W 0x198

static inline uint8_t *seg_at(uint32_t fp, uint16_t add) { return LP((uint16_t)(fp >> 16), (uint16_t)((uint16_t)fp + add)); }
/* Word access at seg:FFFF touches the byte at seg*16+10000h (no wrap), as on DOSBox/386 real mode.
 * Offsets themselves wrap at 16 bits between accesses. */
int g_word_wrap;
static inline void movsw(uint32_t dfp, uint16_t d, uint32_t sfp, uint16_t s)
{
    uint8_t *dp = seg_at(dfp, d), *sp = seg_at(sfp, s);
    dp[0] = sp[0];
    /* the game's own pictures only ever start a word at an even offset, so this never spills;
       the Enhanced redraws (an odd in-between camera) would put the spilled byte on the tile
       graphics that follow screen_buf0 -- tile 0's first pixel, which the front layer then draws
       as a dot on every blank tile (Paul's "dots").  The byte belongs to a pixel below the view
       (offset 10000h), so it is dropped. */
    if (!(g_word_wrap && d == 0xffff)) dp[1] = sp[1];
}

/* s10f8_14d8: opaque 16x16 tile at (x, y) of screen_buf0 */
void g_tile_opaque(uint8_t tile, int16_t y, int16_t x)
{
    uint16_t d = (uint16_t)(BUF_W * (uint16_t)y + (uint16_t)x);
    uint16_t s = (uint16_t)(tile << 8);
    for (int row = 0; row < 16; row++) {
        for (int k = 0; k < 16; k += 2) movsw(screen_buf0, (uint16_t)(d + k), screen_buf1, (uint16_t)(s + k));
        d = (uint16_t)(d + BUF_W); s = (uint16_t)(s + 16);
    }
}

/* s10f8_0b24: masked 16x16 tile (colour 0 transparent) */
void g_tile_masked(uint8_t tile, int16_t y, int16_t x)
{
    uint16_t d = (uint16_t)(BUF_W * (uint16_t)y + (uint16_t)x);
    uint16_t s = (uint16_t)(tile << 8);
    for (int row = 0; row < 16; row++) {
        for (int k = 0; k < 16; k += 2) {
            uint8_t *sp = seg_at(screen_buf1, (uint16_t)(s + k));    /* lodsw: no wrap inside the word */
            if (sp[0]) *seg_at(screen_buf0, (uint16_t)(d + k)) = sp[0];
            if (sp[1]) *seg_at(screen_buf0, (uint16_t)(d + k + 1)) = sp[1];
        }
        d = (uint16_t)(d + BUF_W); s = (uint16_t)(s + 16);
    }
}

/* s10f8_1588: draw a map layer (record {w,h,sx,sy,seg} at DS:layer) into screen_buf0.
 * mode 0: every tile opaque (parallax background).  mode 1: foreground; tiles >= FDh skipped,
 * tiles flagged in tile_opaque[] (DS:BA12) copied opaque, others masked. */
/* Enhanced views reaching past the map (widescreen, HUD off): with g_layer_bounds the scroll
 * position is signed and tiles outside the layer are black (back layer) or absent (front layer)
 * instead of whatever the index wraps to. */
int g_layer_bounds;
static void tile_fill(int16_t y, int16_t x, uint8_t c)
{
    uint16_t d = (uint16_t)(BUF_W * (uint16_t)y + (uint16_t)x);
    for (int row = 0; row < 16; row++) {
        for (int k = 0; k < 16; k++) *seg_at(screen_buf0, (uint16_t)(d + k)) = c;
        d = (uint16_t)(d + BUF_W);
    }
}

void g_draw_layer(uint16_t layer, uint8_t mode)
{
    uint16_t w = W(layer), sx = W(layer + 4), sy = W(layer + 6), seg = W(layer + 8);
    for (uint16_t ty = 0; ; ty++) {
        for (uint16_t tx = 0; ; tx++) {
            uint16_t idx = (uint16_t)((uint32_t)((sy >> 4) + ty) * w + (sx >> 4) + tx);
            int16_t px = (int16_t)(tx * 16 - (sx & 15));
            int16_t py = (int16_t)(ty * 16 - (sy & 15));
            if (g_layer_bounds) {
                int mx = ((int16_t)sx >> 4) + tx, my = ((int16_t)sy >> 4) + ty;
                /* the backdrop (a quarter-speed layer, narrower than the views can reach on
                   very wide screens) repeats sideways rather than ending in black */
                if (mode == 0 && w) mx = ((mx % (int)w) + (int)w) % (int)w;
                if (mx < 0 || my < 0 || mx >= w || my >= W(layer + 2)) {
                    if (mode == 0) tile_fill(py, px, 0);
                    if (tx == 0x12) break;
                    continue;
                }
                idx = (uint16_t)(my * w + mx);
            }
            uint8_t t = *LP(seg, idx);
            if (mode == 0) g_tile_opaque(t, py, px);
            else if (t < 0xfd) {
                if (B(0xba12 + t)) g_tile_opaque(t, py, px);
                else g_tile_masked(t, py, px);
            }
            if (tx == 0x12) break;
        }
        if (ty == 9) break;
    }
}

/* s10f8_16f4: copy the 288x144 view from screen_buf0 to VGA A000:0010 (stride 320) */
void g_present(void)
{
    uint16_t s = 0, d = 0x10;
    for (int row = 0; row < 0x90; row++) {
        for (int k = 0; k < 288; k++) *LP(0xa000, (uint16_t)(d + k)) = *seg_at(screen_buf0, (uint16_t)(s + k));
        s = (uint16_t)(s + 288 + 0x78); d = (uint16_t)(d + 320);
    }
}

#include "sys.h"
#include "files.h"
#include <stdlib.h>

/* s10f8_17b3: pointer to sprite frame f (w, h, pixels), loading it from HARRY.HSB on demand and
 * evicting other frames round-robin from f+1 while the heap is short (exact TP heap behaviour). */
uint32_t g_frame_data(uint16_t f)
{
    if (FRAME_LOADED(f)) { frame_hits++; return FRAME_PTR(f); }
    uint16_t size = (uint16_t)(FRAME_W(f) * FRAME_H(f) + 4);
    if (!(size <= tp_maxavail())) {
        uint16_t k = (uint16_t)(f + 1);
        if (k >= frame_count) k = 0;
        for (;;) {
            if (FRAME_LOADED(k)) {
                tp_freemem(FRAME_PTR(k), (uint16_t)(FRAME_W(k) * FRAME_H(k) + 4));
                FRAME_LOADED(k) = 0;
            }
            k++;
            if (k >= frame_count) k = 0;
            if (k == f) tp_runerror(0);                     /* original prints "SHIT!" and halts */
            if (size <= tp_maxavail()) break;
        }
    }
    uint32_t p = tp_getmem(size);
    FRAME_PTR(f) = p;
    fs_read_at("harry.hsb", (long)FRAME_FOFS(f), FP(p), size);
    FRAME_LOADED(f) = 1;
    return FRAME_PTR(f);
}

/* s10f8_1983: draw sprite frame at view position (x, y) into screen_buf0.
 * Vertical clipping only; horizontal overflow lands in the 120-px right margin of the buffer.
 * mirror: draw right-to-left starting at x+w.  flash: draw the silhouette in that colour. */
/* Enhanced redraws (interp.c, wide.c) must not touch the game's heap, so a frame that is not in
 * the game's frame cache (an actor that has not yet been in the game's own view, e.g. in a
 * widescreen margin) is drawn from the port's own copy, read from HARRY.HSB once. */
int g_noload;
static struct { uint32_t ofs; uint8_t *d; } own[0x200];
static const uint8_t *own_frame(uint16_t f)
{
    if (f >= 0x200) return NULL;
    uint32_t ofs = FRAME_FOFS(f);
    uint16_t size = (uint16_t)(FRAME_W(f) * FRAME_H(f) + 4);
    if (own[f].d && own[f].ofs == ofs) return own[f].d;
    free(own[f].d); own[f].d = malloc(size ? size : 1); own[f].ofs = ofs;
    if (!own[f].d) return NULL;
    memset(own[f].d, 0, size);
    fs_read_at("harry.hsb", (long)ofs, own[f].d, size);
    return own[f].d;
}
static void sprite_own(const uint8_t *fr, int16_t x, int16_t y, uint8_t mirror, uint8_t flash)
{
    uint16_t w = (uint16_t)(fr[0] | fr[1] << 8), h = (uint16_t)(fr[2] | fr[3] << 8);
    const uint8_t *src = fr + 4;
    if (x > 0x11f || y > 0x8f || !w || !h) return;
    if ((int32_t)y + h < 1 || (int32_t)x + w < 1) return;
    if (y < 0) { src += (uint32_t)(uint16_t)(-y) * w; h = (uint16_t)(h + y); y = 0; }
    if ((int32_t)y + h >= 0x90) h = (uint16_t)(0x90 - y);
    uint16_t d0 = (uint16_t)((uint16_t)screen_buf0 + (uint16_t)(y * 0x198) + (uint16_t)x);
    uint16_t bs = (uint16_t)(screen_buf0 >> 16);
    for (uint16_t r = 0; r < h; r++) {
        for (uint16_t k = 0; k < w; k++) {
            uint8_t a = src[(uint32_t)r * w + k];
            if (a) *LP(bs, (uint16_t)(mirror ? d0 + w - k : d0 + k)) = flash ? flash : a;
        }
        d0 = (uint16_t)(d0 + 0x198);
    }
}

void g_sprite(uint16_t f, int16_t x, int16_t y, uint8_t mirror, uint8_t flash)
{
    static int force = -1; if (force < 0) force = getenv("HH_OWNFRAMES") != NULL;   /* (self-test) */
    if (g_noload && (!FRAME_LOADED(f) || force)) {
        const uint8_t *fr = own_frame(f);
        if (fr) sprite_own(fr, x, y, mirror, flash);
        return;
    }
    uint32_t p = g_frame_data(f);
    uint16_t ps = (uint16_t)(p >> 16), si = (uint16_t)p;
    uint16_t w = *(uint16_t *)LP(ps, si), h = *(uint16_t *)LP(ps, (uint16_t)(si + 2));
    si = (uint16_t)(si + 4);
    if (x > 0x11f || y > 0x8f) return;
    if ((int32_t)y + h < 1) return;
    if ((int32_t)x + w < 1) return;
    if (y < 0) {
        si = (uint16_t)(si + (uint16_t)((uint32_t)(uint16_t)(-y) * w));
        h = (uint16_t)(h + y);
        y = 0;
    }
    if ((int32_t)y + h >= 0x90) h = (uint16_t)(0x90 - y);
    uint16_t d0 = (uint16_t)((uint16_t)screen_buf0 + (uint16_t)(y * 0x198) + (uint16_t)x);
    uint16_t bs = (uint16_t)(screen_buf0 >> 16);
    int step = mirror ? -1 : 1;
    if (mirror) d0 = (uint16_t)(d0 + w);
    do {
        uint16_t di = d0, cx = (uint16_t)(w >> 1);
        do {
            uint8_t *sp = LP(ps, si); si = (uint16_t)(si + 2);   /* lodsw */
            uint8_t a = sp[0], b = sp[1];
            if (a) *LP(bs, di) = flash ? flash : a;
            if (b) *LP(bs, (uint16_t)(di + step)) = flash ? flash : b;
            di = (uint16_t)(di + 2 * step);
        } while (--cx);
        if (w & 1) {
            uint8_t a = *LP(ps, si); si = (uint16_t)(si + 1);
            if (a) *LP(bs, di) = flash ? flash : a;
        }
        d0 = (uint16_t)(d0 + 0x198);
    } while (--h);
}

/* ---------------------------------------------------------------- HUD / palette primitives
 * The port always runs with SVGA paging off (CFG +9 = 2), so the bank-switch hooks are no-ops and
 * each VRAM write is done once (the original repeats it per bank when paging is on). */
void (*g_vsync_hook)(void);
void (*g_dac_hook)(uint8_t first, uint16_t count, const uint8_t *rgb);

/* shadow of the VGA DAC (6-bit RGB), so code that reads the DAC back (port 3C9h) can be served */
uint8_t g_dac[768];
/* write `nbytes` of DAC data starting at entry `first` (the index wraps like the hardware) */
void g_dac_write(uint8_t first, uint16_t nbytes, const uint8_t *src)
{
    for (uint16_t i = 0; i < nbytes; i++) g_dac[(first * 3 + i) % 768] = src[i] & 0x3f;
    if (g_dac_hook) {
        if (first * 3 + nbytes <= 768) g_dac_hook(first, (uint16_t)(nbytes / 3), src);
        else g_dac_hook(0, 256, g_dac);
    }
}

/* s10f8_024f: wait for vertical retrace, then load all 256 DAC entries from far ptr */
void g_set_palette(uint32_t pal)
{
    if (g_vsync_hook) g_vsync_hook();
    g_dac_write(0, 0x300, FP(pal));
}

/* s10f8_029e: load `count` bytes of DAC data starting at index `first` (no retrace wait) */
void g_set_pal_range(uint32_t pal, uint8_t first, uint16_t count)
{
    g_dac_write(first, count, FP(pal));
}

/* s10f8_02d5: white flash: colour 0 := (63,63,63), fades in e_draw_actors() */
void g_flash(void)
{
    W(0x0eb2) = 0x3f;
    e_hw_dac(0, 0x3f, 0x3f, 0x3f);
}

/* s10f8_1744: fade the palette (DS:BD96) to black one step per retrace; also fades the music
 * volume (F610) by 10 per step when flag EB0 is set. */
void g_fade_out(void)
{
    B(0xf2d6) = 0;
    memmove(DSP(U.pal_cur), DSP(U.pal_work), 0x300);
    for (;;) {
        int done = 1;
        for (int i = 0; i < 0x300; i++)
            if (B(U.pal_cur + i)) { B(U.pal_cur + i)--; done = 0; }
        if (B(0x0eb0) && B(0xf610) > 0x0a) B(0xf610) -= 0x0a;
        g_set_palette(((uint32_t)DSEG << 16) | U.pal_cur);
        if (done) break;
    }
}

/* s10f8_0143: fill rectangle (x1,y1)-(x2,y2) inclusive in a buffer with the given stride */
void g_rect(uint32_t buf, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t stride, uint8_t c)
{
    uint16_t w = (uint16_t)(x2 - x1 + 1), h = (uint16_t)(y2 - y1 + 1);
    uint16_t d = (uint16_t)((uint16_t)buf + (uint16_t)(y1 * stride) + x1);
    uint16_t s = (uint16_t)(buf >> 16);
    do {
        for (uint16_t k = 0; k < w; k++) *LP(s, (uint16_t)(d + k)) = c;
        d = (uint16_t)(d + stride);
    } while (--h);
}

/* s10f8_2264: fill VRAM rows y1..y2 from x1 for (x2-x1) pixels */
void g_vfill(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint8_t c)
{
    if (y1 > y2) return;
    for (uint16_t y = y1; ; y++) {
        uint16_t d = (uint16_t)(y * 320 + x1);
        for (uint16_t k = 0; k < (uint16_t)(x2 - x1); k++) *LP(0xa000, (uint16_t)(d + k)) = c;
        if (y == y2) break;
    }
}

/* s10f8_21d2: draw a Pascal string with the 8x8 font (segment at DS:BD12) directly to VRAM.
 * mode 1 = transparent (colour 0 skipped), otherwise opaque. */
int g_text_gap;                          /* Enhanced: extra pixels between letters (names) */
void g_text(uint16_t x, uint16_t y, uint32_t str, uint8_t mode)
{
    uint16_t fseg = W(U.font);
    uint16_t di = (uint16_t)(320 * y + x);
    uint16_t cnt = *FP(str);                     /* loop is do-while on CX: length 0 draws 65536 chars */
    uint16_t sp = (uint16_t)str + 1, ss = (uint16_t)(str >> 16);
    do {
        uint16_t si = (uint16_t)((uint8_t)(*LP(ss, sp) - 0x20) << 6); sp = (uint16_t)(sp + 1);
        uint16_t d = di;
        for (int row = 0; row < 8; row++) {
            for (int k = 0; k < 8; k += 2) {
                uint8_t *g = LP(fseg, (uint16_t)(si + k));
                if (mode == 1) {
                    if (g[0]) *LP(0xa000, (uint16_t)(d + k)) = g[0];
                    if (g[1]) *LP(0xa000, (uint16_t)(d + k + 1)) = g[1];
                } else {
                    uint8_t *dp = LP(0xa000, (uint16_t)(d + k)); dp[0] = g[0]; dp[1] = g[1];
                }
            }
            si = (uint16_t)(si + 8); d = (uint16_t)(d + 320);
        }
        di = (uint16_t)(di + 8 + g_text_gap);
    } while (--cnt);
}

/* s10f8_1b7b: draw HUD icon `icon` from ALIEN.ICO at VRAM (x, y); masked if mode != 0.
 * The last icon read is cached in the buffer at DS:F1C6 (id in DS:0EC0). */
void g_icon(uint16_t icon, uint16_t x, uint16_t y, uint8_t masked)
{
    uint16_t desc = (uint16_t)(0xed96 + icon * 21);
    if (W(0x0ec0) != icon) {
        fs_read_at("alien.ico", (long)DW(desc + 0x11), FP(DW(0xf1c6)), (uint16_t)(W(desc + 5) * W(desc + 7) + 4));
        W(0x0ec0) = icon;
    }
    uint16_t ps = (uint16_t)(DW(0xf1c6) >> 16), si = (uint16_t)DW(0xf1c6);
    uint16_t w = *(uint16_t *)LP(ps, si), h = *(uint16_t *)LP(ps, (uint16_t)(si + 2));
    si = (uint16_t)(si + 4);
    uint16_t di = (uint16_t)(y * 320 + x);
    do {
        for (uint16_t k = 0; k < w; k++) {
            uint8_t c = *LP(ps, (uint16_t)(si + k));
            if (!masked || c) *LP(0xa000, (uint16_t)(di + k)) = c;
        }
        si = (uint16_t)(si + w); di = (uint16_t)(di + 320);
    } while (--h);
}

/* DS:F2D8 / DS:F2DC: SVGA bank-select and display-page procedures chosen from CFG byte F721
 * (0 = Tseng-style port 3CDh, 1 = Trident sequencer reg 0Eh, 2 = plain VGA: both no-ops).
 * The original double-buffers in two 64K banks on SVGA cards; the port presents a single frame
 * buffer, so only the bank variable DS:0EAE is kept. */
void (*g_page_hook)(uint8_t page);
void g_vga_bank(uint8_t bank)
{
    if (B(U.cfg + 9) == 0 || B(U.cfg + 9) == 1) B(U.vga_bank) = bank;
}
void g_vga_page(uint8_t page)
{
    if (B(U.cfg + 9) <= 1 && g_page_hook) g_page_hook(page);
}

/* s10f8_0570: rotate palette entries lo..hi of the working palette DS:BD96 by one (dir > 0:
 * towards hi), copy it to DS:C096 and upload entries lo..hi+1 to the DAC. */
void g_pal_cycle(uint8_t lo, uint8_t hi, int8_t dir)
{
    uint8_t *pal = LP(DSEG, U.pal_work), t[3];
    if (dir > 0) {
        memcpy(t, pal + hi * 3, 3);
        if (hi >= lo + 1) for (uint16_t j = hi; ; j--) { memmove(pal + j * 3, pal + (j - 1) * 3, 3); if (j == lo + 1) break; }
        memcpy(pal + lo * 3, t, 3);
    } else {
        memcpy(t, pal + lo * 3, 3);
        if (lo <= (uint16_t)(hi - 1)) for (uint16_t j = lo; ; j++) { memmove(pal + j * 3, pal + (j + 1) * 3, 3); if (j == hi - 1) break; }
        memcpy(pal + hi * 3, t, 3);
    }
    memmove(LP(DSEG, U.pal_cur), pal, 0x300);
    g_set_pal_range(((uint32_t)DSEG << 16) | (uint16_t)(U.pal_work + lo * 3), lo, (uint16_t)((hi - lo + 2) * 3));
}

#include "vf.h"
/* s10f8_02fb: (option DS:0EB7) upload the loaded palette DS:F308 at once; in monochrome mode
 * (CFG F71A = 1) let the BIOS grey-scale DAC entries 0..254 (INT 10h/101Bh) and read the result
 * back into the working palettes. */
void g_pcx_palette_now(void)
{
    g_set_palette(((uint32_t)DSEG << 16) | U.pal_file);
    if (B(U.cfg + 2) != 1) return;
    for (int i = 0; i < 255; i++) {          /* IBM VGA BIOS summing: 30% R + 59% G + 11% B */
        uint8_t *c = g_dac + i * 3;
        uint8_t v = (uint8_t)((c[0] * 0x4d + c[1] * 0x97 + c[2] * 0x1c + 0x80) >> 8);
        c[0] = c[1] = c[2] = v;
    }
    if (g_dac_hook) g_dac_hook(0, 256, g_dac);
    memcpy(LP(DSEG, U.pal_file), g_dac, 0x300);
    memmove(LP(DSEG, U.pal_work), LP(DSEG, U.pal_file), 0x300);
    memmove(LP(DSEG, U.pal_cur), LP(DSEG, U.pal_file), 0x300);
}

/* s10f8_03c5: load a 320x200 PCX from the current bank straight into VRAM (cleared first); its
 * palette (6-bit) goes to DS:F308 and the working palettes DS:BD96 / DS:C096. */
void (*g_pcx_hook)(const uint8_t *pname);
int (*g_pcx_at_hook)(const uint8_t *pname, uint16_t x, uint16_t y);

void g_load_pcx(uint32_t pname)
{
    uint8_t name[64]; memcpy(name, FP(pname), sizeof name);    /* (the string's buffer is reused) */
    g_vga_bank(0);
    memset(LP(0xa000, 0), 0, 0xfa00);
    g_vga_page(0);
    vf_open(pname);
    vf_seek(DW(U.vf_size) - 0x300);
    vf_read(((uint32_t)DSEG << 16) | U.pal_file, 0x300);
    for (int i = 0; i < 0x300; i++) B(U.pal_file + i) = (uint8_t)(B(U.pal_file + i) >> 2);
    memmove(LP(DSEG, U.pal_work), LP(DSEG, U.pal_file), 0x300);
    memmove(LP(DSEG, U.pal_cur), LP(DSEG, U.pal_file), 0x300);
    if (B(U.pcx_now)) g_pcx_palette_now();
    uint16_t w, h;
    vf_seek(0x0c);
    vf_read(SCRATCH(0), 2); w = *(uint16_t *)FP(SCRATCH(0));
    vf_read(SCRATCH(0), 2); h = *(uint16_t *)FP(SCRATCH(0));
    vf_seek(0x80);
    /* s10f8_035f: 2 KB read buffer */
    static uint8_t buf[0x800]; uint16_t cnt = 0;
    memset(buf, 0, sizeof buf);
#define NEXT(v) do { if (cnt == 0 || cnt + 1 > 0x800) { vf_read(SCRATCH(0x100), 0x800); memcpy(buf, FP(SCRATCH(0x100)), 0x800); cnt = 0; } v = buf[cnt++]; } while (0)
    uint16_t last = (uint16_t)(h - 1);
    for (uint16_t y = 0; ; y++) {
        uint16_t x = 0;
        while (x < w) {
            uint8_t b; NEXT(b);
            if ((b & 0xc0) != 0xc0) { *LP(0xa000, (uint16_t)(y * 0x140 + x)) = b; x++; }
            else {
                uint8_t c; NEXT(c);
                uint16_t n = b & 0x3f, d = (uint16_t)(y * 0x140 + x);
                for (uint16_t k = 0; k < n; k++) *LP(0xa000, (uint16_t)(d + k)) = c;
                x = (uint16_t)(x + n);
            }
        }
        if (y == last) break;
    }
#undef NEXT
    vf_close();
    if (g_pcx_hook) g_pcx_hook(name);
}

/* HARRY3 / HARRY14 s0217_02ff: the same PCX decoding into a 320-wide buffer (not cleared);
 * the palette goes to the working palettes and is uploaded at the end if DS:0553 is set */
void g_load_pcx_to(uint32_t pname, uint32_t dst)
{
    vf_open(pname);
    vf_seek(DW(U.vf_size) - 0x300);
    vf_read(((uint32_t)DSEG << 16) | U.pal_file, 0x300);
    for (int i = 0; i < 0x300; i++) B(U.pal_file + i) = (uint8_t)(B(U.pal_file + i) >> 2);
    memmove(LP(DSEG, U.pal_work), LP(DSEG, U.pal_file), 0x300);
    memmove(LP(DSEG, U.pal_cur), LP(DSEG, U.pal_file), 0x300);
    uint16_t w, h, seg = (uint16_t)(dst >> 16), off = (uint16_t)dst;
    vf_seek(0x0c);
    vf_read(SCRATCH(0), 2); w = *(uint16_t *)FP(SCRATCH(0));
    vf_read(SCRATCH(0), 2); h = *(uint16_t *)FP(SCRATCH(0));
    vf_seek(0x80);
    static uint8_t buf[0x800]; uint16_t cnt = 0;
#define NEXT(v) do { if (cnt == 0 || cnt + 1 > 0x800) { vf_read(SCRATCH(0x100), 0x800); memcpy(buf, FP(SCRATCH(0x100)), 0x800); cnt = 0; } v = buf[cnt++]; } while (0)
    uint16_t last = (uint16_t)(h - 1);
    for (uint16_t y = 0; y <= last; y++) {
        uint16_t x = 0;
        while (x < w) {
            uint8_t b; NEXT(b);
            if ((b & 0xc0) != 0xc0) { *LP(seg, (uint16_t)(off + y * 0x140 + x)) = b; x++; }
            else {
                uint8_t c; NEXT(c);
                uint16_t n = b & 0x3f, d = (uint16_t)(off + y * 0x140 + x);
                for (uint16_t k = 0; k < n; k++) *LP(seg, (uint16_t)(d + k)) = c;
                x = (uint16_t)(x + n);
            }
        }
        if (y == last) break;
    }
#undef NEXT
    if (B(U.pcx_now)) g_pcx_palette_now();
    vf_close();
}

/* front-end gfx unit s02c4_056e (HARRY9): a PCX picture (no palette) drawn at (x, y): rows
 * 0..Ymax, columns 0..Xmax inclusive, from the header's Xmax / Ymax */
void g_draw_pcx_at(uint32_t pname, uint16_t x, uint16_t y)
{
    if (g_pcx_at_hook && g_pcx_at_hook(FP(pname), x, y)) return;
    vf_open(pname);
    vf_seek(8);
    vf_read(SCRATCH(0), 2); uint16_t xmax = *(uint16_t *)FP(SCRATCH(0));
    vf_read(SCRATCH(0), 2); uint16_t ymax = *(uint16_t *)FP(SCRATCH(0));
    vf_seek(0x80);
    static uint8_t buf[0x800]; uint16_t cnt = 0;
#define NEXT(v) do { if (cnt == 0 || cnt + 1 > 0x800) { vf_read(SCRATCH(0x100), 0x800); memcpy(buf, FP(SCRATCH(0x100)), 0x800); cnt = 0; } v = buf[cnt++]; } while (0)
    for (uint16_t row = 0; ; row++) {
        uint16_t col = 0;
        while (col <= xmax) {
            uint8_t b; NEXT(b);
            uint16_t d = (uint16_t)((uint16_t)(y + row) * 0x140 + (uint16_t)(x + col));
            if ((b & 0xc0) != 0xc0) { *LP(0xa000, d) = b; col++; }
            else {
                uint8_t c; NEXT(c);
                for (uint16_t k = 0; k < (b & 0x3f); k++) *LP(0xa000, (uint16_t)(d + k)) = c;
                col = (uint16_t)(col + (b & 0x3f));
            }
        }
        if (row == ymax) break;
    }
#undef NEXT
    vf_close();
}

#include "files.h"
#include "sys.h"
/* s10f8_0200: fatal error: text mode, "Fatal Error : <msg>", halt 255 */
void (*g_fatal_hook)(const char *msg);
void g_fatal(const char *msg)
{
    if (g_fatal_hook) g_fatal_hook(msg);
    fprintf(stderr, "Fatal Error : %s\n", msg);
    tp_halt(0xff);
}

/* s14c8_0080: allocate `size` bytes on a paragraph boundary (GetMem(size+16); the paragraph
 * after the block start is returned in the word at `pseg`; the block's pointer and size are kept
 * in the 6 bytes before it).  Returns 0 if MemAvail is too small. */
uint8_t g_alloc_para(uint32_t pseg, uint16_t size)
{
    if ((uint32_t)size > tp_memavail()) return 0;
    uint32_t p = tp_getmem((uint16_t)(size + 0x10));
    uint16_t seg = (uint16_t)((p >> 16) + 1);
    *(uint16_t *)LP((uint16_t)(seg - 1), 0x0e) = (uint16_t)(size + 0x10);
    *(uint16_t *)LP((uint16_t)(seg - 1), 0x0a) = (uint16_t)p;
    *(uint16_t *)LP((uint16_t)(seg - 1), 0x0c) = (uint16_t)(p >> 16);
    *(uint16_t *)FP(pseg) = seg;
    return 1;
}

/* read a plain (non-bank) file into memory */
static uint8_t *slurp(const char *name, long *len)
{
    FILE *f = fs_open(name, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); *len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(*len ? (size_t)*len : 1);
    if (fread(d, 1, (size_t)*len, f) != (size_t)*len) { free(d); fclose(f); return NULL; }
    fclose(f);
    return d;
}

static void pstr_to_c(uint32_t p, char *out) { uint8_t n = *FP(p); memcpy(out, FP(p) + 1, n); out[n] = 0; }

/* s10f8_0712: index the sprite bank (HARRY.HSB, a plain file): per frame (u16 bbox0, u16 bbox1,
 * u16 w, u16 h, pixels) -> descriptor DS:C396 + 21*i (+5 w, +7 h, +0Dh/+0Fh bbox words,
 * +11h file offset of w/h).  Frame count - 1 -> DS:F2CA.  Descriptor words +9/+0Bh are filled
 * from an uninitialised local in the original (unused); the port writes 0. */
void g_load_frames(uint32_t pname)
{
    char name[256]; pstr_to_c(pname, name);
    memset(LP(DSEG, 0xc396), 0, 0x2a00);
    long len; uint8_t *d = slurp(name, &len);
    if (!d) g_fatal("Missing frame bank.");
    long pos = 0; uint16_t n = 0;
    while (pos < len) {
        uint16_t v[4];
        for (int k = 0; k < 4; k++) { v[k] = pos + 1 < len ? (uint16_t)(d[pos] | d[pos + 1] << 8) : 0; pos += 2; }
        uint16_t e = (uint16_t)(0xc396 + n * 21);
        W(e + 0x0d) = v[0]; W(e + 0x0f) = v[1];
        W(e + 9) = 0; W(e + 0x0b) = 0;
        W(e + 5) = v[2]; W(e + 7) = v[3];
        DW(e + 0x11) = (uint32_t)(pos - 4);
        pos += (uint16_t)(v[2] * v[3]);
        n++;
        if (n >= 0x200) g_fatal("Maximum frame count exceeded!");
    }
    free(d);
    W(0xf2ca) = (uint16_t)(n - 1);
}

/* s10f8_091a: index the icon bank (ALIEN.ICO, plain file): up to 35 icons (u16 w, u16 h, pixels)
 * -> DS:ED96 + 21*i (+5 w, +7 h, +11h offset of w/h). */
void g_load_icons(uint32_t pname)
{
    char name[256]; pstr_to_c(pname, name);
    memset(LP(DSEG, 0xed96), 0, 0x42f);
    long len; uint8_t *d = slurp(name, &len);
    if (!d) g_fatal("Missing icon bank.");
    long pos = 0;
    for (uint16_t n = 0; pos < len && n < 0x23; n++) {
        uint16_t w = pos + 1 < len ? (uint16_t)(d[pos] | d[pos + 1] << 8) : 0;
        uint16_t h = pos + 3 < len ? (uint16_t)(d[pos + 2] | d[pos + 3] << 8) : 0;
        pos += 4;
        uint16_t e = (uint16_t)(0xed96 + n * 21);
        W(e + 5) = w; W(e + 7) = h; DW(e + 0x11) = (uint32_t)(pos - 4);
        pos += (uint16_t)(w * h);
    }
    free(d);
}

/* s10f8_0a6a: load the tile set (MISSIONn.CHR, bank) into screen_buf1 (tiles 253/254 cleared)
 * and flag every tile without transparent (0) pixels as opaque (DS:BA12). */
void g_load_tiles(uint32_t pname)
{
    vf_open(pname);
    vf_read(screen_buf1, (uint16_t)DW(U.vf_size));
    vf_close();
    uint16_t s = (uint16_t)(screen_buf1 >> 16), o = (uint16_t)screen_buf1;
    for (uint16_t k = 0; k < 0x200; k++) *LP(s, (uint16_t)(o + 0xfd00 + k)) = 0;
    uint16_t p = o;
    for (uint16_t t = 0; t <= 0xff; t++) {
        B(0xba12 + t) = 1;
        for (uint16_t i = 0; i <= 0xff; i++) { if (*LP(s, p) == 0) B(0xba12 + t) = 0; p++; }
    }
}

/* s10f8_1d24: load the 8x8 HUD font (bank) into paragraph-aligned memory (segment DS:BD12,
 * size DS:BD14). */
void g_load_font(uint32_t pname)
{
    vf_open(pname);
    if (tp_maxavail() < DW(U.vf_size)) g_fatal("Not enough memory to load font file.");
    else g_alloc_para(((uint32_t)DSEG << 16) | U.font, (uint16_t)DW(U.vf_size));
    W(U.font + 2) = (uint16_t)DW(U.vf_size);
    vf_read((uint32_t)W(U.font) << 16, (uint16_t)DW(U.vf_size));
    vf_close();
}

/* s10f8_1dbf: load the proportional font (HARRY1.JFT, bank): one (w, h, pixels) glyph per
 * character code from 0 up, each in its own paragraph-aligned block (segments at DS:BB12). */
void g_load_bigfont(uint32_t pname)
{
    memset(LP(DSEG, U.bigfont), 0, 0x200);
    vf_open(pname);
    for (uint16_t c = 0; B(U.vf_eof) == 0; c++) {
        vf_read(SCRATCH(0), 2); vf_read(SCRATCH(2), 2);
        uint16_t w = *(uint16_t *)FP(SCRATCH(0)), h = *(uint16_t *)FP(SCRATCH(2));
        vf_skip(-4);
        uint16_t sz = (uint16_t)(w * h + 4);
        if (!g_alloc_para(((uint32_t)DSEG << 16) | (uint16_t)(U.bigfont + c * 2), sz)) {
            if (g_fatal_hook) g_fatal_hook("error allocating memory for frames");
            fprintf(stderr, "error allocating memory for frames\n"); tp_halt(0xff);
        }
        vf_read((uint32_t)W(U.bigfont + c * 2) << 16, sz);
    }
    vf_close();
}

/* s10f8_1e9d: draw glyph data (w, h, pixels; 0 = transparent) at (x, y) of a 320x200 buffer,
 * clipped to the screen. */
static void glyph(uint32_t src, uint32_t dst, int16_t x, int16_t y)
{
    const int16_t sw = 0x140, sh = 0xc8;
    uint16_t gw = *(uint16_t *)FP(src), gh = *(uint16_t *)FP(src + 2);
    src += 4;
    int16_t cx = 0, cy = 0;
    uint16_t cols = gw, rows = gh;
    int32_t x2 = (int32_t)x + gw - 1, y2 = (int32_t)y + gh - 1;
    if (x < 0 || y < 0 || (int16_t)x2 > sw || (int16_t)y2 > sh) {
        if (!((int16_t)x2 > 0 && x < sw && (int16_t)y2 > 0 && y < sh)) return;
        if ((int16_t)x2 >= sw) cols = (uint16_t)(gw - ((int16_t)x2 - sw) - 1);
        if (x < 0) cx = (int16_t)-x;
        if (y < 0) cy = (int16_t)-y;
        if ((int16_t)y2 >= sh) rows = (uint16_t)(gh - ((int16_t)y2 - sh) - 1);
        cols = (uint16_t)(cols - cx); rows = (uint16_t)(rows - cy);
    }
    uint16_t d = (uint16_t)((uint16_t)((y + cy) * sw) + x + cx);
    uint16_t so = (uint16_t)((uint16_t)src + (uint16_t)(cy * gw + cx));
    uint16_t ss = (uint16_t)(src >> 16), ds = (uint16_t)(dst >> 16), dofs = (uint16_t)((uint16_t)dst + d);
    do {
        uint16_t sp = so, dp = dofs, k = cols;
        do { uint8_t c = *LP(ss, sp++); if (c) *LP(ds, dp) = c; dp++; } while (--k);
        dofs = (uint16_t)(dofs + sw); so = (uint16_t)(so + gw);
    } while (--rows);
}

/* s10f8_2023: draw a string in the proportional font on both pages at (x, y); the end x goes to
 * DS:F2E0. */
void g_bigtext(uint16_t x, uint16_t y, uint32_t str)
{
    uint8_t s[256]; memcpy(s, FP(str), (size_t)FP(str)[0] + 1);
    for (int page = 0; page < 2; page++) {
        if (page == 1 && B(U.cfg + 9) == 2) break;
        g_vga_bank((uint8_t)page);
        uint16_t cx = x;
        for (uint16_t i = 1; i <= s[0]; i++) {
            uint16_t gs = W(U.bigfont + s[i] * 2);
            if (cx > 0x7fff || y > 0x7fff) tp_runerror(201);   /* {$R+} range check on x, y */
            glyph((uint32_t)gs << 16, 0xa0000000u, (int16_t)cx, (int16_t)y);
            cx = (uint16_t)(cx + *(uint16_t *)LP(gs, 0) + 1);
        }
        W(U.text_x) = cx;
    }
}

/* INT 10h AX=1201h/1200h BL=36h: video refresh off / on (used to hide screen rebuilds) */
void (*g_screen_hook)(int on);
int g_screen_on = 1;
void g_screen(int on) { g_screen_on = on; if (g_screen_hook) g_screen_hook(on); }

/* ---------------------------------------------------------------- text mode (80x25, B800h)
 * INT 10h AX=0003h as the BIOS does it: the text buffer is cleared to grey-on-black blanks.
 * The cursor is kept in the BIOS data area (0040:0050) like the real BIOS, for the renderer. */
uint8_t g_video_mode = 0x13;
/* CRTC registers 0Ch/0Dh: display start address (HARRY4 shakes the screen with it) */
uint16_t g_crtc_start;
void g_set_start(uint16_t a) { g_crtc_start = a; }
void g_text_mode(void)
{
    g_video_mode = 3;
    for (int i = 0; i < 0x2000; i++) { MEM[0xb8000 + 2 * i] = 0x20; MEM[0xb8000 + 2 * i + 1] = 0x07; }
    MEM[0x450] = 0; MEM[0x451] = 0; MEM[0x449] = 3;
}
/* Crt.GotoXY (1-based, full-screen window) */
void g_gotoxy(uint8_t x, uint8_t y)
{
    if (x < 1 || x > 80 || y < 1 || y > 25) return;
    MEM[0x450] = (uint8_t)(x - 1); MEM[0x451] = (uint8_t)(y - 1);
}
/* Write / WriteLn on the text screen through Crt (attribute 7), with scrolling */
void g_tty_write(const char *s, int newline)
{
    uint8_t x = MEM[0x450], y = MEM[0x451];
    for (;; s++) {
        int c = *s ? (uint8_t)*s : (newline ? '\n' : 0);
        if (!c) break;
        if (c == '\n') { x = 0; y++; }
        else if (c == '\r') x = 0;
        else { MEM[0xb8000 + (y * 80 + x) * 2] = (uint8_t)c; MEM[0xb8000 + (y * 80 + x) * 2 + 1] = 7; if (++x == 80) { x = 0; y++; } }
        if (y == 25) {
            memmove(MEM + 0xb8000, MEM + 0xb8000 + 160, 160 * 24);
            for (int i = 0; i < 80; i++) { MEM[0xb8000 + 160 * 24 + 2 * i] = 0x20; MEM[0xb8000 + 160 * 24 + 2 * i + 1] = 7; }
            y = 24;
        }
        if (!*s) break;
    }
    MEM[0x450] = x; MEM[0x451] = y;
}
