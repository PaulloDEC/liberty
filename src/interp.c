/* Enhanced: high-framerate display by interpolation (Phase 2b).
 *
 * The game logic stays at its 27 Hz (two ticks of the 54.6 Hz timer).  While HARRY5 waits for
 * the second tick after drawing frame n, the platform may ask for in-between pictures: the scene
 * of frame n is redrawn with the camera and every actor, shot and the player moved back towards
 * where they were in frame n-1, by (1 - alpha).  Everything else (animation frames, the HUD)
 * is frame n's.  The redraw runs on the real memory and is then undone by restoring a snapshot,
 * so the game state, demos and the Original mode are untouched.
 *
 * The scene pass (m_draw_scene) adds 1 to every record's +13h counter; the redraw starts from
 * the post-draw state, so the counters are first taken back by one to give the same picture. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "h5vars.h"
#include "gfx.h"
#include "game.h"
#include "interp.h"
#include "gfx.h"
#include "game.h"

ip_keyframe ip_kprev, ip_kcur;
void (*ip_pre_draw_hook)(int16_t view_cx, int16_t view_cy);
#define kprev ip_kprev
#define kcur ip_kcur
static uint8_t save_ds[0x10000], save_buf[0x10001];
static uint8_t dac_save[768];
static int waiting, trace, check;   /* HH_IPTRACE: log; HH_IPCHECK: self-test every frame */
int ip_enabled, ip_in_wait;
uint8_t ip_view[288 * 144];

static uint16_t rec_at(int i)
{
    if (i <= SHOT_MAX) return SHOT(i);
    return ACT(i - SHOT_MAX);
}

void ip_capture(ip_keyframe *k)
{
    k->valid = 1; k->frame = W(0x054a);
    k->cx = cam_x; k->cy = cam_y;
    for (int i = 0; i < IP_NREC; i++) {
        uint16_t a = rec_at(i);
        k->t[i] = B(a); k->x[i] = I(a + R_X); k->y[i] = I(a + R_Y);
    }
}

static int exact_bg;     /* the self-test: the backdrop exactly as the game places it */
static double lerpd(int16_t a, int16_t b, double t, int lim)
{
    int d = b - a;
    if (d > lim || d < -lim) return b;
    return b - d * (1.0 - t);
}
static int16_t lerp(int16_t a, int16_t b, double t, int lim)
{
    int d = b - a;
    if (d > lim || d < -lim) return b;
    return (int16_t)(b - (int)((double)d * (1.0 - t) + (d > 0 ? 0.5 : -0.5)));
}

void ip_hook(int phase)
{
    if (phase == 0) return;
    if (phase == 1) {
        kprev = kcur; ip_capture(&kcur);
        ip_in_wait = 1;
        if (!ip_enabled) return;
        waiting = kprev.valid && (uint16_t)(kprev.frame + 1) == kcur.frame;
        if (waiting && check) {     /* test: alpha 1 must redraw frame n exactly */
            static long n, bad;
            uint16_t bs = (uint16_t)(screen_buf0 >> 16), bo = (uint16_t)screen_buf0;
            uint8_t dac0[768]; memcpy(dac0, g_dac, 768);
            exact_bg = 1; ip_render(1.0); exact_bg = 0;
            int diff = 0;
            for (int y = 0; y < 144; y++) for (int x = 0; x < 288; x++)
                diff += ip_view[y * 288 + x] != *LP(bs, (uint16_t)(bo + y * 0x198 + x));
            static uint8_t *m0; if (!m0) m0 = malloc(MEM_SIZE);
            memcpy(m0, MEM, MEM_SIZE); ip_render(0.5);
            diff += (memcmp(MEM, m0, MEM_SIZE) != 0) * 100000 + (memcmp(dac0, g_dac, 768) != 0) * 1000000;
            n++; if (diff) bad++;
            if (n % 100 == 0 || diff) fprintf(stderr, "ipcheck %ld frames, %ld differ (last %d)\n", n, bad, diff);
        }
        return;
    }
    waiting = 0; ip_in_wait = 0;
}

void ip_init(void) { m_interp_hook = ip_hook; trace = getenv("HH_IPTRACE") != NULL; check = getenv("HH_IPCHECK") != NULL; }

int ip_ready(void) { return waiting; }

/* draw the play area as it would be at alpha between keyframes a (0) and b (1), the current
 * memory being b's state just after its own scene pass, into out (288x144) */
void ip_draw_between(const ip_keyframe *ka, const ip_keyframe *kb, double alpha, uint8_t *out)
{
    ip_draw_view(ka, kb, alpha, 0, 0, out);
}

/* the same, for a 288x144 window moved by (ox, oy) pixels from the game's view (the Enhanced
 * wide views are put together from several of these) */
void ip_draw_view(const ip_keyframe *ka, const ip_keyframe *kb, double alpha, int ox, int oy, uint8_t *out)
{
    if (alpha < 0) alpha = 0;
    if (alpha > 1) alpha = 1;
    /* the scene pass writes only DS (records, counters, frame table) and screen_buf0; sprite
     * frames not already loaded are skipped so the heap is never touched */
    uint8_t *ds = MEM + DSEG * 16, *buf = MEM + (uint32_t)(screen_buf0 >> 16) * 16;
    memcpy(save_ds, ds, 0x10000); memcpy(save_buf, buf, 0x10001);
    memcpy(dac_save, g_dac, 768);
    /* camera, then the layer scroll positions exactly as m_camera derives them */
    int16_t cx = lerp(ka->cx, kb->cx, alpha, 64), cy = lerp(ka->cy, kb->cy, alpha, 64);
    W(0x055e) = (uint16_t)cx; W(0x0560) = (uint16_t)cy;
    FGL_SX = (uint16_t)cx; FGL_SY = (uint16_t)cy;
    /* the parallax backdrop: the game moves it at a quarter of the camera's speed in whole
     * 2-pixel steps ((cam >> 2) & FFFEh), which taken from the in-between camera would still
     * jump 2 px a few times a second.  In between pictures it follows the in-between camera at a
     * quarter speed to the pixel (centred on the game's even steps), so it glides as well. */
    if (map_bgmode) { BGL_SX = FGL_SX; BGL_SY = FGL_SY; }
    else {
        double ex = lerpd(ka->cx, kb->cx, alpha, 64), ey = lerpd(ka->cy, kb->cy, alpha, 64);
        int bx = (int)floor(ex / 4.0 - 0.5), by = (int)floor(ey / 4.0 - 0.5);
        BGL_SX = (uint16_t)(bx < 0 ? 0 : bx); BGL_SY = (uint16_t)(by < 0 ? 0 : by);
        if (exact_bg) { BGL_SX = (uint16_t)((FGL_SX >> 2) & 0xfffe); BGL_SY = (uint16_t)((FGL_SY >> 2) & 0xfffe); }
    }
    if (ox || oy) {                     /* (both layers move with the window: screen space) */
        W(0x055e) = (uint16_t)(W(0x055e) + ox); W(0x0560) = (uint16_t)(W(0x0560) + oy);
        FGL_SX = (uint16_t)(FGL_SX + ox); FGL_SY = (uint16_t)(FGL_SY + oy);
        BGL_SX = (uint16_t)(BGL_SX + ox); BGL_SY = (uint16_t)(BGL_SY + oy);
    }
    if (trace) fprintf(stderr, "ip f%u a=%.2f cam %d,%d bg %d,%d\n", kb->frame, alpha, cx, cy, BGL_SX, BGL_SY);
    for (int i = 0; i < IP_NREC; i++) {
        uint16_t a = rec_at(i);
        W(a + R_13)--;
        if (!kb->t[i] || kb->t[i] != ka->t[i] || B(a) != kb->t[i]) continue;
        I(a + R_X) = lerp(ka->x[i], kb->x[i], alpha, 48);
        I(a + R_Y) = lerp(ka->y[i], kb->y[i], alpha, 48);
    }
    if (ip_pre_draw_hook) ip_pre_draw_hook(kb->cx, kb->cy);
    g_noload = 1; g_word_wrap = 1; m_draw_scene(); g_word_wrap = 0; g_noload = 0;
    uint16_t bs = (uint16_t)(screen_buf0 >> 16), bo = (uint16_t)screen_buf0;
    for (int y = 0; y < 144; y++)
        for (int x = 0; x < 288; x++) out[y * 288 + x] = *LP(bs, (uint16_t)(bo + y * 0x198 + x));
    memcpy(ds, save_ds, 0x10000); memcpy(buf, save_buf, 0x10001);
    memcpy(g_dac, dac_save, 768);
}

/* the in-between picture for alpha in [0, 1] (1 = frame n itself) into ip_view */
void ip_render(double alpha)
{
    if (waiting) ip_draw_between(&kprev, &kcur, alpha, ip_view);
}
