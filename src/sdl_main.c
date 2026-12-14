/* SDL2 platform layer for the HARRY5 game module (stand-alone runner).
 *
 *   harry5 [-d gamedir] [--demo] [--mission M --zone Z] [--fullscreen] [--scale N] [--nocorrect]
 *
 * The original program runs unchanged on top of this: its busy-wait loops call tp_idle(), which
 * pumps SDL events (feeding PC set-1 scancodes to the game's keyboard ISR), runs the 54.6 Hz
 * timer interrupt as real time passes, presents VRAM through the shadow DAC, and sleeps.
 * Debug/test: HH_FRAMES=n quits after n rendered frames; HH_SHOT=k writes shot_NNNNN.ppm every
 * k frames; HH_KEYS="frame:+sc,frame:-sc,..." scripted key presses (set-1 scancodes, hex). */
#include <SDL.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include "mem.h"
#include "h5vars.h"
#include "sys.h"
#include "files.h"
#include "gfx.h"
#include "input.h"
#include "engine.h"
#include "game.h"
#include "sbmix.h"
#include "settings.h"
#include "snd.h"
#include "interp.h"
#include "runahead.h"
#include "wide.h"
#include "menus.h"
#include "embedded.h"
#include "controls.h"
#include "quicksave.h"
#include "decaf.h"
#include "h5boot.h"
#include "vf.h"
#include "carnage.h"
#include "modules.h"
#include "fe.h"
#include "units.h"

extern void (*m_kb_bios_hook)(int on);
extern void (*m_set_mode_hook)(void);
extern void (*m_frame_sync_hook)(void);
extern char g_datadir[1024];
extern void (*m_cfg_loaded_hook)(void);
static int opt_mission, opt_zone;

/* No HARRY.CFG (the launcher/setup was never run): CARNAGE's first-run defaults, with Sound
 * Blaster sound.  --mission/--zone override the stored position. */
static void cfg_loaded(void)
{
    uint16_t c = U.cfg;
    if (B(c + 0x35)) {
        memset(MEM + DSEG * 16 + c, 0, 0x35);
        B(c) = 2; B(c + 3) = 1; B(c + 9) = 2; B(c + 0xa) = 100; W(c + 0x10) = 20; B(c + 0x12) = 2;
        B(c + 0x13) = 1; B(c + 0x14) = 1; B(c + 0x1d) = 2; B(c + 0x28) = 1;
        static const uint8_t keys[6] = { 0x4b, 0x4d, 0x48, 0x50, 0x38, 0x1d };
        memcpy(MEM + DSEG * 16 + c + 0x2a, keys, 6);
        B(c + 0x35) = 0;
    }
    if (c != U_H5.cfg) return;            /* the overrides are for the game module only */
    if (opt_mission) B(c + 0x13) = (uint8_t)opt_mission;
    if (opt_zone) B(c + 0x14) = (uint8_t)opt_zone;
}

static SDL_Window *win; static SDL_Renderer *ren; static SDL_Texture *tex;
static SDL_AudioDeviceID adev;
static SDL_GameController *pad;
static jmp_buf halt_jb; static int halt_code;
static double t_next_tick, t_last_present, t_sync, t_tick_due;
#define TICK (mod_pit_divisor / 1193182.0)              /* HARRY5: 5555h, 54.6 Hz; front end 54 Hz */
static int bios_mode; static uint16_t bios_q[32]; static int bios_n;
static long max_frames, shot_every;
static const char *keyscript;
static int aspect = 1;

static double now(void) { return (double)SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency(); }

/* SDL scancode -> PC set-1 scancode (0x100 flag = extended, sent with an E0 prefix) */
static int set1(SDL_Scancode s)
{
    static const uint8_t az[26] = { 0x1e, 0x30, 0x2e, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
                                    0x31, 0x18, 0x19, 0x10, 0x13, 0x1f, 0x14, 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c };
    if (s >= 4 && s <= 29) return az[s - 4];
    if (s >= 30 && s <= 39) return 2 + (s - 30);                 /* 1..9, 0 */
    if (s >= 58 && s <= 67) return 0x3b + (s - 58);              /* F1..F10 */
    switch (s) {
    case 40: return 0x1c; case 41: return 0x01; case 42: return 0x0e; case 43: return 0x0f; case 44: return 0x39;
    case 45: return 0x0c; case 46: return 0x0d; case 47: return 0x1a; case 48: return 0x1b; case 49: return 0x2b;
    case 51: return 0x27; case 52: return 0x28; case 53: return 0x29; case 54: return 0x33; case 55: return 0x34;
    case 56: return 0x35; case 57: return 0x3a; case 68: return 0x57; case 69: return 0x58;
    case 73: return 0x152; case 74: return 0x147; case 75: return 0x149; case 76: return 0x153; case 77: return 0x14f;
    case 78: return 0x151; case 79: return 0x14d; case 80: return 0x14b; case 81: return 0x150; case 82: return 0x148;
    case 88: return 0x11c; case 89: return 0x4f; case 90: return 0x50; case 91: return 0x51; case 92: return 0x4b;
    case 93: return 0x4c; case 94: return 0x4d; case 95: return 0x47; case 96: return 0x48; case 97: return 0x49;
    case 98: return 0x52; case 99: return 0x53; case 85: return 0x37; case 86: return 0x4a; case 87: return 0x4e;
    case 224: return 0x1d; case 225: return 0x2a; case 226: return 0x38; case 228: return 0x11d; case 229: return 0x36;
    case 230: return 0x138;
    }
    return 0;
}

static void key_event_raw(int sc, int down);
/* Decaf Mode tap latch: a key pressed and let go before a game frame has read it is held down
 * until one has (otherwise the DOS game never notices short taps): the release waits for the
 * first frame start (frame_sync) after a timer tick (which polls the keys) has seen the key down.
 * Only during play: the game's frames are what lets it go again. */
extern double t_start;
static long tap_down_tick[0x200]; static uint8_t tap_pending[0x200], tap_down[0x200], tap_seen[0x200];
static long frames, ticks_run;            /* ticks_run: timer ticks so far (each polls the keys) */
static int pad_ev;                      /* key_event: from the pad (already logical codes) */
static int pad_rec = -1, pad_sent[32][4], pad_nsent[32];   /* the keys a button's press sent */
static void key_event(int sc, int down)
{
    if (!sc) return;
    if (mn_capture && !pad_ev) {        /* Game Options wants a key (Esc: cancel) */
        if (down) mn_captured = (sc & 0x7f) == 0x01 ? -2 : mn_capture == 1 ? (sc & 0x7f) : mn_captured;
        return;
    }
    if (!pad_ev && in_vkeys && m_game_running) {   /* quicksave / quickload keys: the port's own */
        int a = ctl_key_action(sc, LP(DSEG, U.cfg));
        if (a == A_QSAVE || a == A_QLOAD) {
            if (down && m_in_session) { if (a == A_QSAVE) qs_save_request = 1; else qs_load_request = 1; }
            return;
        }
    }
    if (!pad_ev) {                      /* Enhanced: keys to the actions bound to them */
        static int sent_as[0x200];      /* what a key's press was sent as: its release goes the same way */
        int phys = sc & 0x1ff;
        if (down) {
            int lc = sc;
            if (in_vkeys && m_game_running) {
                int t = ctl_translate_key(sc, LP(DSEG, U.cfg));
                lc = !t ? -1 : t != (sc & 0x7f) ? t : sc;
            }
            if (!sent_as[phys] || sent_as[phys] == lc) sent_as[phys] = lc;
            if (lc < 0) return;
            sc = lc;
        } else {
            int lc = sent_as[phys]; sent_as[phys] = 0;
            if (lc < 0) return;
            if (lc) sc = lc;
            else if (in_vkeys && m_game_running) {          /* (pressed before the program started) */
                int t = ctl_translate_key(sc, LP(DSEG, U.cfg));
                if (!t) return;
                if (t != (sc & 0x7f)) sc = t;
            }
        }
    }
    if (down && pad_rec >= 0 && pad_nsent[pad_rec] < 4) pad_sent[pad_rec][pad_nsent[pad_rec]++] = sc;
    int k = sc & 0x1ff;
    if (down) { if (!tap_down[k]) { tap_down_tick[k] = ticks_run; tap_seen[k] = 0; } tap_down[k] = 1; tap_pending[k] = 0; }
    else {
        tap_down[k] = 0;
        if (getenv("HH_TAPDBG")) fprintf(stderr, "key up %x at %.0f seen %d tick %ld/%ld\n", k, (now() - t_start) * 1000, tap_seen[k], ticks_run, tap_down_tick[k]);
        if (decaf_active() && decaf_cfg.tap_latch && m_in_session && !tap_seen[k]) { tap_pending[k] = 1; return; }
    }
    key_event_raw(sc, down);
}
/* at each frame start (all = 0): a key the polls have seen down since it went down has now been
 * seen by a frame; let go of the held ones.  Leaving play (all = 1): let go of everything. */
static void tap_release(int all)
{
    for (int k = 0; k < 0x200; k++) {
        /* (in_poll makes the inputs from the previous poll's snapshot: two polls are needed) */
        if ((tap_down[k] || tap_pending[k]) && ticks_run >= tap_down_tick[k] + 2) tap_seen[k] = 1;
        if (tap_pending[k] && (all || tap_seen[k])) { tap_pending[k] = 0; key_event_raw(k, 0);
            if (getenv("HH_TAPDBG")) fprintf(stderr, "tap release %x at %.0f frame %ld\n", k, (now() - t_start) * 1000, frames); }
    }
}

static void key_event_raw(int sc, int down)
{
    if (!sc) return;
    ra_input_changed();
    if (sc & 0x100) kb_isr(0xe0);
    kb_isr((uint8_t)((sc & 0x7f) | (down ? 0 : 0x80)));
}

static void bios_push(int ascii, int scan)
{
    if (bios_mode && bios_n < 32) bios_q[bios_n++] = (uint16_t)(scan << 8 | (ascii & 0xff));
}

/* game controller -> the keys configured in HARRY.CFG (DS:F742..: L R U D fire thrust) */
static void pad_map(int b, int down);
/* a name being written with the controller (mn_text_buf): Up / Down change the last letter,
 * Right adds a letter (A), Left / B delete one, A / Start finish, Back cancels; turned into the
 * keys the game's own entry reads */
static const char *pad_text_set(void) { return mn_text_set ? "ABCDEFGHIJKLMNOPQRSTUVWXYZ " : "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 "; }
static int pad_held_dir = -1; static uint32_t pad_repeat_at;
static void pad_text(int b)
{
    const char *set = pad_text_set(); int n = (int)strlen(set), len = mn_text_buf[0];
    switch (b) {              /* (the name is changed where it is: one step, no Backspace between) */
    case PB_UP: case PB_DOWN: {
        if (!len) { mn_text_buf[0] = 1; mn_text_buf[1] = (uint8_t)set[b == PB_DOWN ? 0 : n - 1]; break; }
        const char *p = strchr(set, mn_text_buf[len]);
        int i = p ? (int)(p - set) : 0;
        mn_text_buf[len] = (uint8_t)set[(i + (b == PB_DOWN ? 1 : n - 1)) % n];
        break; }
    case PB_RIGHT: if (len < mn_text_max) { mn_text_buf[len + 1] = (uint8_t)set[0]; mn_text_buf[0] = (uint8_t)(len + 1); } break;
    case PB_LEFT: case PB_B: if (len) mn_text_buf[0] = (uint8_t)(len - 1); break;
    case PB_A: case PB_START: bios_push(13, 0x1c); return;
    case PB_BACK: bios_push(27, 0x01); return;
    default: return;
    }
    mn_text_dirty = 1;
}
/* a controller button: its press is mapped for wherever the game is (menu, play, a capture); its
 * release lets go of exactly the keys the press sent, wherever the game has got to since */
static void pad_button(int b, int down)
{
    if (b < 0 || b >= 32) return;
    if (down && hh_cfg.mode == HH_ENHANCED) m_pad_active = 1;      /* (hints name the pad's buttons) */
    if (down && b == PB_Y && m_prelevel_wait && !mn_capture) { m_pad_save = 1; return; }   /* Y: "Save" */
    if (mn_text_buf && !mn_capture) {   /* writing a name */
        if (down) { pad_text(b); if (b == PB_UP || b == PB_DOWN) { pad_held_dir = b; pad_repeat_at = SDL_GetTicks() + 400; } }
        else if (b == pad_held_dir) pad_held_dir = -1;
        return;
    }
    if (!down && pad_nsent[b] && !mn_capture) {
        pad_ev = 1;
        for (int i = 0; i < pad_nsent[b]; i++) key_event(pad_sent[b][i], 0);
        pad_ev = 0; pad_nsent[b] = 0;
        return;
    }
    if (down) { pad_nsent[b] = 0; pad_rec = b; }
    pad_map(b, down);
    pad_rec = -1;
}
static void pad_map(int b, int down)
{
    int sc = 0;
    if (mn_capture) {                   /* Game Options wants a button (or Back / Start: cancel) */
        if (down) mn_captured = b == PB_BACK || b == PB_START ? -2 : mn_capture == 2 ? b : mn_captured;
        return;
    }
    if (mn_pad_menu) {                  /* a Liberty menu: the pad as arrows, Enter, Esc, PgUp/PgDn */
        static const int ext[15] = { [9] = 0x49, [10] = 0x51, [11] = 0x48, [12] = 0x50, [13] = 0x4b, [14] = 0x4d };
        if (!down) return;
        if (b == 0 || b == 3) bios_push(13, 0x1c);
        else if (b == 1 || b == 6) bios_push(27, 0x01);
        else if (b < 15 && ext[b]) bios_push(0, ext[b]);
        return;
    }
    int play = m_in_session, sc2 = 0;
    if (play && in_vkeys) {             /* Enhanced play: the player's bindings (controls.c) */
        int lc = 0;
        switch (b) {
        case PB_UP: lc = CTL_VBASE + A_UP; break;        case PB_DOWN: lc = CTL_VBASE + A_DOWN; break;
        case PB_LEFT: lc = CTL_VBASE + A_LEFT; break;    case PB_RIGHT: lc = CTL_VBASE + A_RIGHT; break;
        case PB_BACK: lc = 0x01; if (down) bios_push(27, 0x01); break;               /* Esc */
        case PB_START: if (down && mn_enabled) m_options_request = 1; return;       /* Game Options */
        default: {
            int a = ctl_pad_action(b);
            if (a == A_QSAVE || a == A_QLOAD) { if (down) { if (a == A_QSAVE) qs_save_request = 1; else qs_load_request = 1; } return; }
            if (a >= 0) lc = ctl_logical(a); }
        }
        if (b == PB_A && down) bios_push('Y', 0x15);   /* (the game's Y/N questions) */
        if (b == PB_B && down) bios_push('N', 0x31);
        if (lc) { pad_ev = 1; key_event(lc, down); pad_ev = 0; }
        return;
    }
    switch (b) {
    case 11: sc = B(U.cfg + 0x2c); if (!play) sc2 = 0x148; break;     /* d-pad: the movement keys */
    case 12: sc = B(U.cfg + 0x2d); if (!play) sc2 = 0x150; break;     /* (and the arrows in the menus) */
    case 13: sc = B(U.cfg + 0x2a); if (!play) sc2 = 0x14b; break;
    case 14: sc = B(U.cfg + 0x2b); if (!play) sc2 = 0x14d; break;
    case 0:                                                            /* A: fire (Y in prompts) */
        sc = B(U.cfg + 0x2e);
        if (play) { if (down) bios_push('Y', 0x15); }
        else { sc2 = 0x1c; if (down) bios_push(13, 0x1c); }           /* (menus: Enter as well) */
        break;
    case 1:                                                            /* B: thrust (N) / back */
        if (play) { sc = B(U.cfg + 0x2f); if (down) bios_push('N', 0x31); }
        else { sc = 0x01; if (down) bios_push(27, 0x01); }
        break;
    case 2:                                                            /* X: next weapon / select */
        if (play) sc = 0x39;
        else { sc = 0x1c; if (down) bios_push(13, 0x1c); }
        break;
    case 3: sc = 0x1c; if (down) bios_push(13, 0x1c); break;           /* Y: Enter */
    case 4: sc = 0x01; if (down) bios_push(27, 0x01); break;           /* Back: Esc */
    case 6:                                                            /* Start */
        if (play && mn_enabled) { if (down) m_options_request = 1; return; }   /* Game Options */
        if (play) sc = 0x19;                                           /* (original menus: pause) */
        else { sc = 0x1c; if (down) bios_push(13, 0x1c); }
        break;
    case 9: sc = 0x49; break; case 10: sc = 0x51; break;               /* shoulders: look up/down */
    }
    if (sc2 && sc2 != (sc == 0x48 || sc == 0x50 || sc == 0x4b || sc == 0x4d ? sc | 0x100 : sc)) key_event(sc2, down);
    if (sc) key_event(sc > 0x80 ? sc : (sc == 0x48 || sc == 0x50 || sc == 0x4b || sc == 0x4d ? sc | 0x100 : sc), down);
}

static int axis_state[6];
static void pad_axis(int a, int v)
{
    if (a == 4 || a == 5) {             /* the triggers: buttons LT / RT */
        int st = v > 16000;
        if (st != axis_state[a]) { axis_state[a] = st; pad_button(a == 4 ? PB_LT : PB_RT, st); }
        return;
    }
    if (a > 1) return;
    int st = v < -16000 ? -1 : v > 16000 ? 1 : 0;
    if (st == axis_state[a]) return;
    int lo = a == 0 ? 13 : 11, hi = a == 0 ? 14 : 12;
    if (axis_state[a] < 0) pad_button(lo, 0);
    if (axis_state[a] > 0) pad_button(hi, 0);
    if (st < 0) pad_button(lo, 1);
    if (st > 0) pad_button(hi, 1);
    axis_state[a] = st;
}

/* ---- output stage (Phase 2a) ----
 * The picture is fitted into the window's real pixel size (HiDPI aware): 4:3 (the CRT shape the
 * game was drawn for) or square pixels, optionally whole multiples only, then drawn with
 *   nearest: plain pixel repeat (uneven pixel widths at non-integer sizes),
 *   smooth:  bilinear (soft),
 *   sharp:   nearest upscale to the next whole multiple in a render target, then a bilinear fit
 *            to the window, so pixels stay crisp and only their edges are blended. */
static SDL_Texture *sharp_tex; static int sharp_w, sharp_h;
static int can_target = 1;
static void out_rect(int sw, int sh, SDL_Rect *d)
{
    int ow = 0, oh = 0;
    SDL_GetRendererOutputSize(ren, &ow, &oh);
    if (ow < 1 || oh < 1) { ow = sw; oh = sh; }
    double ar = (double)sw / (sh * (aspect ? 1.2 : 1.0));   /* 4:3 for 320x200 with tall pixels */
    int w, h;
    if (hh_cfg.integer) {
        /* whole multiples of the base frame (320x200 square, or 320x240 with tall pixels) */
        int bw = sw, bh = aspect ? sh * 6 / 5 : sh;
        int k = ow / bw < oh / bh ? ow / bw : oh / bh;
        if (k < 1) k = 1;
        w = bw * k; h = bh * k;
        if (w > ow || h > oh) { w = ow; h = (int)(ow / ar); if (h > oh) { h = oh; w = (int)(oh * ar); } }
    } else {
        w = ow; h = (int)(ow / ar + 0.5);
        if (h > oh) { h = oh; w = (int)(oh * ar + 0.5); }
    }
    d->w = w; d->h = h; d->x = (ow - w) / 2; d->y = (oh - h) / 2;
}

extern double t_start;
static void out_shot(void)              /* HH_OUTSHOT=n: the final window image at frame n (tests) */
{
    static long at = -2; static double at_ms = -2;      /* HH_OUTSHOTMS=ms: at that wall time */
    if (at == -2) { const char *e = getenv("HH_OUTSHOT"); at = e ? atol(e) : -1; }
    if (at_ms == -2) { const char *e = getenv("HH_OUTSHOTMS"); at_ms = e ? atof(e) : -1; }
    if (at_ms >= 0 && (now() - t_start) * 1000 >= at_ms) at_ms = -1;
    else if (at < 0 || frames != at) return;
    else at = -1;
    int ow, oh; SDL_GetRendererOutputSize(ren, &ow, &oh);
    uint32_t *b = malloc((size_t)ow * oh * 4); if (!b) return;
    if (SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, b, ow * 4) == 0) {
        FILE *f = fopen("outshot.ppm", "wb");
        if (f) { fprintf(f, "P6 %d %d 255\n", ow, oh);
                 for (int i = 0; i < ow * oh; i++) { uint8_t o[3] = { (uint8_t)(b[i] >> 16), (uint8_t)(b[i] >> 8), (uint8_t)b[i] }; fwrite(o, 1, 3, f); }
                 fclose(f); }
    }
    free(b);
}
static void fake_vsync(void)            /* HH_FAKEVSYNC=hz: present blocks like vsync (tests) */
{
    static double hz = -1; if (hz < 0) { const char *e = getenv("HH_FAKEVSYNC"); hz = e ? atof(e) : 0; }
    if (hz <= 0) return;
    double t = now(), next = (floor(t * hz) + 1) / hz;
    while (now() < next) SDL_Delay(0);
}
static void output(SDL_Texture *src, int sw, int sh)
{
    SDL_Rect d;
    SDL_RenderSetLogicalSize(ren, 0, 0);
    SDL_RenderSetViewport(ren, NULL);
    out_rect(sw, sh, &d);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    int f = hh_cfg.filter;
    if (f == HH_SHARP && (d.w % sw == 0 && d.h % sh == 0)) f = HH_NEAREST;   /* exact multiple: identical */
    if (f == HH_SHARP && can_target) {
        int ix = (d.w + sw - 1) / sw, iy = (d.h + sh - 1) / sh;
        if (ix < 1) ix = 1;
        if (iy < 1) iy = 1;
        int tw = sw * ix, th = sh * iy;
        if (!sharp_tex || tw != sharp_w || th != sharp_h) {
            if (sharp_tex) SDL_DestroyTexture(sharp_tex);
            sharp_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, tw, th);
            sharp_w = tw; sharp_h = th;
            if (!sharp_tex) can_target = 0;
            else SDL_SetTextureScaleMode(sharp_tex, SDL_ScaleModeLinear);
        }
        if (sharp_tex && SDL_SetRenderTarget(ren, sharp_tex) == 0) {
            SDL_SetTextureScaleMode(src, SDL_ScaleModeNearest);
            SDL_RenderCopy(ren, src, NULL, NULL);
            SDL_SetRenderTarget(ren, NULL);
            SDL_RenderCopy(ren, sharp_tex, NULL, &d);
            out_shot();
            fake_vsync(); SDL_RenderPresent(ren);
            return;
        }
        can_target = 0;
    }
    SDL_SetTextureScaleMode(src, f == HH_SMOOTH || f == HH_SHARP ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
    SDL_RenderCopy(ren, src, NULL, &d);
    out_shot();
    fake_vsync(); SDL_RenderPresent(ren);
}

/* text mode: 80x25 cells of 8x16 (the 8x8 code page 437 glyphs doubled vertically), CGA colours,
 * blinking cursor from the BIOS data area */
extern const uint8_t font_cp437[256][8];
static SDL_Texture *tex_text;
static uint32_t text_px[640 * 400];
static void present_text(void)
{
    uint32_t *px = text_px;
    static const uint32_t cga[16] = { 0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 0xaa0000, 0xaa00aa, 0xaa5500, 0xaaaaaa,
                                      0x555555, 0x5555ff, 0x55ff55, 0x55ffff, 0xff5555, 0xff55ff, 0xffff55, 0xffffff };
    int blink = ((int)(now() * 1000) / 266) & 1;
    for (int r = 0; r < 25; r++) for (int c = 0; c < 80; c++) {
        uint8_t ch = MEM[0xb8000 + (r * 80 + c) * 2], at = MEM[0xb8000 + (r * 80 + c) * 2 + 1];
        uint32_t fg = 0xff000000u | cga[at & 15], bg = 0xff000000u | cga[(at >> 4) & 7];
        if ((at & 0x80) && blink) fg = bg;
        int cur = blink && c == MEM[0x450] && r == MEM[0x451];
        for (int y = 0; y < 16; y++) {
            uint8_t bits = font_cp437[ch][y >> 1];
            if (cur && y >= 14) bits = 0xff;
            uint32_t *o = px + (r * 16 + y) * 640 + c * 8;
            for (int x = 0; x < 8; x++) o[x] = (bits >> x & 1) ? (cur && y >= 14 ? 0xff000000u | cga[at & 15] : fg) : bg;
        }
    }
    if (!ren) return;
    if (!tex_text) tex_text = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 640, 400);
    SDL_UpdateTexture(tex_text, NULL, px, 640 * 4);
    output(tex_text, 640, 400);
}

double t_start;
static double shot_ms, next_shot_ms; static int shot_seq;
/* HH_SHOTMS=n: a screenshot every n ms of wall time (text or graphics mode) */
static int screen_off;                   /* see screen_hook */
static void shot_now(void)
{
    char nm[64]; snprintf(nm, sizeof nm, "shotms_%04d.ppm", shot_seq++);
    FILE *f = fopen(nm, "wb"); if (!f) return;
    if (g_video_mode == 3) {
        present_text();
        fprintf(f, "P6 640 400 255\n");
        for (int i = 0; i < 640 * 400; i++) { uint8_t o[3] = { (uint8_t)(text_px[i] >> 16), (uint8_t)(text_px[i] >> 8), (uint8_t)text_px[i] }; fwrite(o, 1, 3, f); }
    } else {
        fprintf(f, "P6 320 200 255\n");
        for (int i = 0; i < 320 * 200; i++) {
            const uint8_t *c = g_dac + MEM[0xa0000 + i] * 3;
            uint8_t o[3] = { (uint8_t)(c[0] << 2 | c[0] >> 4), (uint8_t)(c[1] << 2 | c[1] >> 4), (uint8_t)(c[2] << 2 | c[2] >> 4) };
            if (screen_off) o[0] = o[1] = o[2] = 0;
            fwrite(o, 1, 3, f);
        }
    }
    fclose(f);
}

/* INT 10h AX=1201h/1200h BL=36h (g_screen): video refresh off / on.  A real VGA shows black
 * meanwhile; the logo screens load each picture and fade it out while it is off, then turn it
 * on and fade in.  DOSBox ignores the call, so there (and with fades = original) the picture
 * flashes up, dips and fades in again.  fades = clean honours it. */
static void screen_hook(int on) { screen_off = !on && settings_clean_fades(); }

/* Enhanced widescreen: the canvas width for the window's shape (fill) or the chosen shape */
static double ws_shape;                 /* settings_widescreen() */
static void ws_update_width(void)
{
    double r = ws_shape;
    if (r == -2) {
        int ow = 0, oh = 0;
        if (ren) SDL_GetRendererOutputSize(ren, &ow, &oh);
        r = ow > 0 && oh > 0 ? (double)ow / oh : 16.0 / 9;
    }
    int w = r > 0 ? ((int)ceil(200 * (aspect ? 1.2 : 1.0) * r - 0.01) + 1) & ~1 : 320;   /* (rounded up to even: 16:9 = 428) */
    ws_w = w < 320 ? 320 : w > WS_MAXW ? WS_MAXW : w;
}
static SDL_Texture *tex_ws; static int tex_ws_w;
static uint8_t ws_canvas[WS_MAXW * 200], ws_screen[320 * 200], ws_view[288 * 144];

/* short notes on the screen (e.g. "Decaf Mode on"), drawn on the final picture */
static char osd_msg[64]; static double osd_until;
static void osd_set(const char *m)
{
    snprintf(osd_msg, sizeof osd_msg, "%s", m); osd_until = now() + 1.5;
    if (win) { char t[96]; snprintf(t, sizeof t, "%s - %s", mn_title(), m); SDL_SetWindowTitle(win, t); }
}
static void osd(uint32_t *buf, int w)
{
    if (!osd_msg[0]) return;
    if (now() > osd_until) { osd_msg[0] = 0; if (win) SDL_SetWindowTitle(win, mn_title()); return; }
    int tw = mn_text_width(osd_msg), x = w - tw - 6;
    for (int y = 2; y < 17; y++) for (int k = x - 3; k < w - 3; k++) if (k >= 0) buf[y * w + k] = 0xff000000u;
    mn_text_rgb(buf, w, 200, x, 3, osd_msg, 0xffffffffu, 0xff8080a0u);
}

static void audio_lock(int on);
/* the window's size at 1x: 320x240 (4:3 tall pixels) or 320x200, widened to the widescreen shape
   (fill: the desktop's) */
static int applied_scale;
static void win_base(int *bw, int *bh)
{
    *bh = aspect ? 240 : 200; *bw = 320;
    if (ws_shape) {
        SDL_Rect ub = { 0, 0, 0, 0 };
        int have = SDL_GetDisplayUsableBounds(0, &ub) == 0 && ub.w > 0 && ub.h > 0;
        double r = ws_shape > 0 ? ws_shape : have ? (double)ub.w / ub.h : 16.0 / 9;
        *bw = ((int)ceil(*bh * r - 0.01) + 1) & ~1; if (*bw < 320) *bw = 320;
    }
}
/* Game Options changed a setting: take it up at once */
static void apply_settings(void)
{
    if (!win) return;
    int fs = (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0;
    if (fs != hh_cfg.fullscreen) SDL_SetWindowFullscreen(win, hh_cfg.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);

#if SDL_VERSION_ATLEAST(2, 0, 18)
    if (ren) SDL_RenderSetVSync(ren, hh_cfg.vsync);
#endif
    aspect = hh_cfg.aspect;
    ws_shape = settings_widescreen(); ws_hud = hh_cfg.hud; mn_widescreen = ws_shape != 0;
    if (!hh_cfg.fullscreen && (mn_scale_cur != applied_scale || fs)) {   /* a size multiple chosen */
        int bw, bh; win_base(&bw, &bh);
        SDL_SetWindowSize(win, bw * mn_scale_cur, bh * mn_scale_cur);
        SDL_SetWindowPosition(win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
    applied_scale = mn_scale_cur;
    ip_enabled = settings_high_fps(); ra_enabled = settings_runahead();
    audio_lock(1); sb_set_hq(settings_audio_hq()); audio_lock(0);
    { extern int fe_clean_fades; fe_clean_fades = settings_clean_fades(); }
    { extern int h1_skip_title; h1_skip_title = !settings_text_screens(); }
    SDL_SetWindowTitle(win, mn_title());
}

static void present(void)
{
    if (shot_ms > 0 && (now() - t_start) * 1000 >= next_shot_ms) { next_shot_ms += shot_ms; shot_now(); }
    if (g_video_mode == 3) { present_text(); t_last_present = now(); return; }
    static uint32_t px[320 * 200];
    const uint8_t *v = MEM + 0xa0000, *dac = g_dac;
    int ahead = ra_enabled && ra_valid;          /* Enhanced: show the predicted next frame */
    if (ahead) dac = ra_dac;
    uint32_t pal[256];
    for (int i = 0; i < 256; i++) {
        uint8_t r = dac[i * 3], g = dac[i * 3 + 1], b = dac[i * 3 + 2];
        pal[i] = 0xff000000u | (uint32_t)((r << 2 | r >> 4) << 16) | (uint32_t)((g << 2 | g >> 4) << 8) | (uint32_t)(b << 2 | b >> 4);
        if (screen_off) pal[i] = 0xff000000u;
    }
    uint16_t st = (uint16_t)(g_crtc_start * 4);  /* CRTC display start (chain-4: in 4-byte units) */
    if (ahead) for (int i = 0; i < 320 * 200; i++) px[i] = pal[ra_vram[i]];
    else for (int i = 0; i < 320 * 200; i++) px[i] = pal[v[(uint16_t)(st + i)]];
    static int mtrace = -1; if (mtrace < 0) mtrace = getenv("HH_MOTION") != NULL;
    double shown_cx = cam_x;                     /* HH_MOTION: the camera x actually shown */
    if (ahead) shown_cx = ra_kpred.cx;
    if (ahead && ra_nsub) {
        double a = (now() - t_sync) / (2 * TICK);
        int k = (int)(a * ra_nsub + 0.5); if (k < 0) k = 0; if (k > ra_nsub) k = ra_nsub;
        shown_cx = ip_kcur.cx + (ra_kpred.cx - ip_kcur.cx) * (double)k / ra_nsub;
        for (int y = 0; y < 144; y++) for (int x = 0; x < 288; x++) px[y * 320 + 16 + x] = pal[ra_sub[k][y * 288 + x]];
    } else if (!ahead && ip_enabled && ip_ready()) {              /* Enhanced: in-between picture of the play area */
        double a = (now() - t_sync) / (2 * TICK);
        ip_render(a);
        if (a > 1) a = 1;
        if (a < 0) a = 0;
        shown_cx = ip_kprev.cx + (ip_kcur.cx - ip_kprev.cx) * a;
        for (int y = 0; y < 144; y++) for (int x = 0; x < 288; x++) px[y * 320 + 16 + x] = pal[ip_view[y * 288 + x]];
    }
    /* Enhanced widescreen / HUD off: the canvas replaces the screen while the play loop runs */
    int wide = 0;
    ws_update_width();
    if (ws_enabled() && m_in_session && !screen_off && ip_kcur.valid && W(0x054a) == ip_kcur.frame
        && mn_pic_frame != W(0x054a)) {              /* (not while a full-screen picture is up) */
        static uint32_t wpx[WS_MAXW * 200];
        const uint8_t *canvas = NULL;
        if (ahead && ra_ws_w == ws_w && ra_ws_hud == ws_hud) {
            double a = (now() - t_sync) / (2 * TICK);
            int k = ra_wn ? (int)(a * ra_wn + 0.5) : 0; if (k < 0) k = 0; if (k > ra_wn) k = ra_wn;
            memcpy(ws_canvas, ra_wide[k], (size_t)ws_w * 200);
            wide = ws_compose(ra_vram, NULL, ws_canvas);
        } else if (!ahead) {
            if (ip_enabled && ip_ready()) ws_render(&ip_kprev, &ip_kcur, (now() - t_sync) / (2 * TICK), ws_canvas);
            else ws_render(&ip_kcur, &ip_kcur, 1.0, ws_canvas);
            for (int i = 0; i < 320 * 200; i++) ws_screen[i] = v[(uint16_t)(st + i)];
            ws_buf_view(ws_view);
            wide = ws_compose(ws_screen, ws_view, ws_canvas);
        }
        canvas = ws_canvas;
        if (wide && ren) {
            for (int i = 0; i < ws_w * 200; i++) wpx[i] = pal[canvas[i]];
            if (!tex_ws || tex_ws_w != ws_w) {
                if (tex_ws) SDL_DestroyTexture(tex_ws);
                tex_ws = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, ws_w, 200);
                tex_ws_w = ws_w;
            }
            if (tex_ws) { osd(wpx, ws_w); SDL_UpdateTexture(tex_ws, NULL, wpx, ws_w * 4); output(tex_ws, ws_w, 200); }
            else wide = 0;
        }
    }
    /* Enhanced menus: a widened picture behind the 320x200 screen (main menu) */
    if (!wide && mn_wide_active && ws_shape && ws_w > 320 && !screen_off && ren) {
        static uint32_t wpx[WS_MAXW * 200];
        int ox = (ws_w - mn_wide_w) / 2, cx = (ws_w - 320) / 2;
        for (int y = 0; y < 200; y++)
            for (int x = 0; x < ws_w; x++) {
                int sx = x - ox;
                wpx[y * ws_w + x] = sx >= 0 && sx < mn_wide_w ? pal[mn_wide_px[y * mn_wide_w + sx]] : 0xff000000u;
            }
        for (int y = 0; y < 200; y++) memcpy(wpx + y * ws_w + cx, px + y * 320, 320 * 4);
        if (!tex_ws || tex_ws_w != ws_w) {
            if (tex_ws) SDL_DestroyTexture(tex_ws);
            tex_ws = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, ws_w, 200);
            tex_ws_w = ws_w;
        }
        if (tex_ws) { osd(wpx, ws_w); SDL_UpdateTexture(tex_ws, NULL, wpx, ws_w * 4); output(tex_ws, ws_w, 200); wide = 1; }
    }
    if (ren && !wide) {
        osd(px, 320);
        SDL_UpdateTexture(tex, NULL, px, 320 * 4);
        output(tex, 320, 200);
    }
    if (mtrace) fprintf(stderr, "motion %.2f %.2f %s\n", (now() - t_start) * 1000, shown_cx, ahead ? "ra" : ip_ready() ? "ip" : "real");
    t_last_present = now();
}

static void shot(void)
{
    char nm[64]; snprintf(nm, sizeof nm, "shot_%05ld.ppm", frames);
    FILE *f = fopen(nm, "wb"); if (!f) return;
    fprintf(f, "P6 320 200 255\n");
    for (int i = 0; i < 320 * 200; i++) {
        const uint8_t *c = g_dac + MEM[0xa0000 + i] * 3;
        uint8_t o[3] = { (uint8_t)(c[0] << 2 | c[0] >> 4), (uint8_t)(c[1] << 2 | c[1] >> 4), (uint8_t)(c[2] << 2 | c[2] >> 4) };
        fwrite(o, 1, 3, f);
    }
    fclose(f);
}

static void do_halt(int code) { halt_code = code; longjmp(halt_jb, 1); }
static int carnage_halt_flag;

static void quit_all(void) { carnage_halt_flag = 1; longjmp(halt_jb, 2); }
/* the mouse pointer: shown when the mouse moves; in fullscreen hidden again after 3 seconds */
static uint32_t mouse_moved_at;
static void pointer_update(void)
{
    static int shown = -1;
    int fs = win && (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP);
    int want = !fs || (mouse_moved_at && SDL_GetTicks() - mouse_moved_at < 3000);
    if (want != shown) { SDL_ShowCursor(want ? SDL_ENABLE : SDL_DISABLE); shown = want; }
}
static void pump(void)
{
    SDL_Event e;
    pointer_update();
    if (pad_held_dir >= 0) {            /* holding Up / Down while writing a name: letters run on */
        if (!mn_text_buf) pad_held_dir = -1;
        else if ((int32_t)(SDL_GetTicks() - pad_repeat_at) >= 0) { pad_text(pad_held_dir); pad_repeat_at = SDL_GetTicks() + 90; }
    }
    while (SDL_PollEvent(&e)) {
        if (getenv("HH_EVDEBUG")) fprintf(stderr, "event %x\n", e.type);
        switch (e.type) {
        case SDL_QUIT: quit_all();
        case SDL_MOUSEMOTION: mouse_moved_at = SDL_GetTicks(); if (!mouse_moved_at) mouse_moved_at = 1; break;
        case SDL_KEYDOWN: case SDL_KEYUP: {
            int down = e.type == SDL_KEYDOWN;
            if (down) m_pad_active = 0;                                  /* the keyboard again */
            if (down && e.key.keysym.scancode == 40 && (e.key.keysym.mod & KMOD_ALT)) {     /* Alt+Enter */
                if (!e.key.repeat) {
                    hh_cfg.fullscreen = !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP);
                    SDL_SetWindowFullscreen(win, hh_cfg.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                }
                break;
            }
            if (down && e.key.keysym.scancode == SDL_SCANCODE_F12 && !(e.key.keysym.mod & (KMOD_CTRL | KMOD_ALT | KMOD_SHIFT))) {
                /* F12 alone: Decaf Mode (Ctrl+Alt+RShift+F12 is still the game's own debug key) */
                if (!e.key.repeat) {
                    decaf_on = !decaf_on;
                    osd_set(decaf_on ? "Decaf Mode on" : "Decaf Mode off");
                }
                break;
            }
            int sc = set1(e.key.keysym.scancode);
            key_event(sc, down);                     /* repeats arrive as typematic make codes */
            if (down) {
                int sym = e.key.keysym.sym, a = 0;
                if (sym >= 32 && sym < 127) a = sym; else if (sym == 13 || sym == 27 || sym == 8) a = sym;
                bios_push(a, sc & 0x7f);
            }
            break; }
        case SDL_CONTROLLERDEVICEADDED: if (!pad) pad = SDL_GameControllerOpen(e.cdevice.which); break;
        case SDL_CONTROLLERBUTTONDOWN: case SDL_CONTROLLERBUTTONUP:
            pad_button(e.cbutton.button, e.type == SDL_CONTROLLERBUTTONDOWN); break;
        case SDL_CONTROLLERAXISMOTION: pad_axis(e.caxis.axis, e.caxis.value); break;
        }
    }
}

/* scripted keys for automated runs: "frame:+sc" / "frame:-sc" (rendered frames), or
 * "@ms:+sc" (milliseconds since start, for screens that are not game frames) */
static long last_ms_done = -1;
static void script_keys_ex(int timed)
{
    if (!keyscript) return;
    const char *p = keyscript;
    long ms = (long)((now() - t_start) * 1000);
    while (*p) {
        int at = *p == '@'; if (at) p++;
        long f = strtol(p, (char **)&p, 10);
        if (*p != ':') break;
        p++;
        int down = *p == '+'; p++;
        int sc = (int)strtol(p, (char **)&p, 16);
        if (((timed && at && f > last_ms_done && f <= ms) || (!timed && !at && f == frames)) && sc >= 0x1000)
            pad_button(sc - 0x1000, down);              /* 1000 + n: controller button n (SDL's) */
        else if ((timed && at && f > last_ms_done && f <= ms) || (!timed && !at && f == frames)) {
            key_event(sc, down);
            if (down) {                         /* and the BIOS character, for prompts */
                static const char row[] = "\0\x1b" "1234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./";
                int c = (sc & 0x7f) < (int)sizeof row - 1 && !(sc & 0x100) ? row[sc & 0x7f] : 0;
                bios_push(c, sc & 0x7f);
            }
        }
        if (*p == ',') p++;
    }
    if (timed) last_ms_done = ms;
}
static void script_keys(void) { script_keys_ex(0); }

static void run_timers(void)
{
    double t = now();
    int n = 0;
    while (t >= t_next_tick && n < 8) { t_tick_due = t_next_tick; mod_timer_tick(); t_next_tick += TICK; n++; ticks_run++; }
    /* a held-back release is let go anyway once the game has stopped starting frames for a while
       (a pause, a prompt, a menu: they wait for the key to go up) */
    for (int k = 0; k < 0x200; k++)
        if (tap_pending[k] && ticks_run >= tap_down_tick[k] + 8) { tap_pending[k] = 0; key_event_raw(k, 0); }
    if (t > t_next_tick + 1.0) t_next_tick = t;           /* after a stall, don't race */
}

static double t_cap_next;                /* framerate = 60: when the next picture is due */
static void idle(void)
{
    script_keys_ex(1);
    pump();
    run_timers();
    if (!m_in_session) tap_release(1);
    ra_service();
    /* in-between pictures as often as the display takes them (vsync paces), at most 300/s, or on an
       even 60 a second for framerate = 60 (a schedule, not "16.7 ms since the last", which the 1 ms
       sleeps would stretch to ~55/s) */
    if ((ip_enabled && ip_ready()) || (ra_enabled && ra_valid)) {
        double t = now(), step = 1.0 / settings_fps_cap();
        if (settings_fps_cap() >= 300) { if (t - t_last_present >= step) present(); }
        else if (t >= t_cap_next) {
            t_cap_next = t - t_cap_next > step ? t + step : t_cap_next + step;   /* after a stall: restart */
            present();
        }
    }
    else if (now() - t_last_present >= 1.0 / 70) present();
    SDL_Delay(1);
}

/* called at the 27 Hz frame sync of the original's render routine */
/* the DOS environment's BLASTER variable, as DOSBox sets it, for the set-up screen: the
 * emulated card is at 220h, IRQ 7 (without it HARRY0 shows its "set BLASTER" note on S) */
extern const char *(*h0_blaster_hook)(void);
static const char *blaster_env(void) { return "A220 I7 D1 T3"; }

static void frame_sync(void)
{
    tap_release(0);
    {   /* HH_TELEPORT=frame,x,y (tests): put the player there at that frame */
        static int tf = -2, tx, ty;
        if (tf == -2) { const char *e = getenv("HH_TELEPORT"); tf = -1; if (e) sscanf(e, "%d,%d,%d", &tf, &tx, &ty); }
        if (tf >= 0 && frames == tf) { I(0x734f) = (int16_t)tx; I(0x7351) = (int16_t)ty; }
    }
    /* the in-between pictures are timed from when the tick that ended the wait was due, not from
     * when it was noticed (a vsync-blocked present can delay that by most of a refresh), so the
     * motion follows the game's own even 27 Hz timeline */
    double t = now();
    t_sync = t - t_tick_due < 2 * TICK ? t_tick_due : t;
    /* with in-between pictures or run-ahead, the screen already shows this frame (or later): a
     * plain present of it here would step back in time */
    if (!(ip_enabled || ra_enabled)) present();
    frames++;
    { static int pt = -1; if (pt < 0) pt = getenv("HH_PTRACE") != NULL;      /* (tests) */
      if (pt && m_in_session) fprintf(stderr, "pt %ld %.0f x=%d y=%d st=%d\n", frames, (now() - t_start) * 1000, I(0x734f), I(0x7351), B(0x98ac)); }
    if (shot_every && frames % shot_every == 0) shot();
    script_keys();
    if (max_frames && frames >= max_frames) { fprintf(stderr, "frame limit\n"); quit_all(); }
}

static void vsync(void)
{
    double t = now(), target = t_last_present + 1.0 / 70;
    if (target < t) target = t;
    while (now() < target) { script_keys_ex(1); pump(); run_timers(); SDL_Delay(1); }
    present();
}

static void delay(uint16_t ms)
{
    double end = now() + ms / 1000.0;
    do { script_keys_ex(1); pump(); run_timers(); if (now() - t_last_present >= 1.0 / 70) present(); SDL_Delay(1); } while (now() < end);
}

static int bios_ext = -1;
static int keypressed(void) { pump(); run_timers(); return bios_n > 0 || bios_ext >= 0; }
/* Crt.ReadKey: an extended key (ASCII 0) gives 0, then its scan code on the next call */
static int readkey(void)
{
    if (bios_ext >= 0) { int k = bios_ext; bios_ext = -1; return k; }
    while (!bios_n) idle();
    int k = bios_q[0] & 0xff, sc = bios_q[0] >> 8; memmove(bios_q, bios_q + 1, (size_t)--bios_n * 2);
    if (k == 0) bios_ext = sc;
    return k;
}
static void kb_bios(int on) { bios_mode = on; bios_n = 0; bios_ext = -1; }

static void missing_file(const char *file)
{
    char m[1400], up[64]; size_t i;
    for (i = 0; file[i] && i < sizeof up - 1; i++) up[i] = (char)toupper((unsigned char)file[i]);
    up[i] = 0;
    snprintf(m, sizeof m, "%s can't find %s in the game folder:\n%s\n\nIt needs the files of the "
             "freeware Alien Carnage release (see required_files.txt).", mn_title(), up, g_datadir);
    fprintf(stderr, "%s\n", m);
    SDL_ShowSimpleMessageBox(0x10, mn_title(), m, win);
}

static void fatal(const char *msg)
{
    fprintf(stderr, "Fatal: %s\n", msg);
    SDL_ShowSimpleMessageBox(0x10, mn_title(), msg, win);
    do_halt(0xff);
}
static void runerror(int code) { char m[64]; snprintf(m, sizeof m, "Runtime error %d", code); fatal(m); }

/* ---- audio ---- */
static FILE *wav_out;                               /* HH_WAV: raw 16-bit stereo dump of the output */
static void audio_cb(void *u, Uint8 *stream, int len)
{
    (void)u; sb_render((int16_t *)stream, len / 4);
    if (wav_out) fwrite(stream, 1, (size_t)len, wav_out);
}
static void audio_lock(int on) { if (!adev) return; if (on) SDL_LockAudioDevice(adev); else SDL_UnlockAudioDevice(adev); }
static void no_joystick(void) { W(0xb984) = 0xffff; W(0xb986) = 0xffff; }
static void no_tick(void) {}
/* CARNAGE's end screen: shown until a key (or the window is closed) */
static void text_screen(const uint8_t *cells)
{
    if (!settings_text_screens()) return;           /* Enhanced: straight back to the desktop */
    mod_timer_tick = no_tick;
    g_text_mode();
    memcpy(MEM + 0xb8000, cells, 4000);
    MEM[0x450] = 0; MEM[0x451] = 23;               /* DOS prompt line below the screen */
    bios_n = 0; bios_mode = 1;
    present();
    if (max_frames || keyscript) return;            /* automated runs */
    while (!bios_n) idle();
}
static int sb_present(void) { return adev != 0; }
static void unported(const char *p) { fprintf(stderr, "(%s is not ported yet: stand-in used)\n", p); }
static void carnage_halt_cb(int code) { halt_code = code; longjmp(halt_jb, 3); }

int main(int argc, char **argv)
{
    const char *dir = NULL;
    int fullscreen = -1, scale = -1, demo = 0, opt_aspect = -1, opt_mode = -1;
    const char *single = NULL; char *cargs[17]; int nargs = 0; cargs[nargs++] = "carnage";
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-d") && i + 1 < argc) dir = argv[++i];
        else if (!strcmp(argv[i], "--demo")) demo = 1;
        else if (!strcmp(argv[i], "--fullscreen")) fullscreen = 1;
        else if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--nocorrect")) opt_aspect = 0;
        else if (!strcmp(argv[i], "--original")) opt_mode = HH_ORIGINAL;
        else if (!strcmp(argv[i], "--enhanced")) opt_mode = HH_ENHANCED;
        else if (!strcmp(argv[i], "--mission") && i + 1 < argc) opt_mission = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--zone") && i + 1 < argc) opt_zone = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--module") && i + 1 < argc) single = argv[++i];
        else if (nargs < 16) cargs[nargs++] = argv[i];          /* passed to CARNAGE (SKIP, /C ...) */
    }
    /* the game folder: -d, else the executable's own folder if the game is there, else the
       current folder */
    if (!dir) {
        char *base = SDL_GetBasePath(); static char bdir[1024];
        dir = ".";
        if (base) {
            char probe[1100]; snprintf(probe, sizeof probe, "%sHARRY5.-0", base);
            FILE *f = fopen(probe, "rb");
            if (!f) { snprintf(probe, sizeof probe, "%sharry5.-0", base); f = fopen(probe, "rb"); }
            if (f) { fclose(f); snprintf(bdir, sizeof bdir, "%s", base); dir = bdir; }
            SDL_free(base);
        }
    }
    snprintf(g_datadir, sizeof g_datadir, "%s", dir);
    settings_load();                                    /* harryport.ini; the options override it */
    if (opt_mode >= 0) hh_cfg.mode = opt_mode;
    if (fullscreen < 0) fullscreen = hh_cfg.fullscreen;
    if (scale < 1) scale = hh_cfg.scale;
    aspect = opt_aspect >= 0 ? opt_aspect : hh_cfg.aspect;
    sb_set_hq(settings_audio_hq());
    ip_enabled = settings_high_fps(); ip_init();
    ra_enabled = settings_runahead(); ra_init();
    ws_shape = settings_widescreen(); ws_hud = hh_cfg.hud; mn_widescreen = ws_shape != 0;
    mn_embedded = liberty_embedded;
    mn_brand = hh_cfg.branding; vf_override_hook = mn_file_override;
    g_pcx_hook = mn_pcx_loaded; g_pcx_at_hook = mn_pcx_at; mn_apply_hook = apply_settings;
    in_vkeys = hh_cfg.mode == HH_ENHANCED;          /* the player's bindings (controls.c) */
    mn_init(settings_new_menus());
    if (mn_enabled) m_options_hook = mn_options_ingame;   /* the pad's Start / F3 in play */
    m_fix_prompts = 1;                   /* (in both modes: the original's N never worked) */
    g_screen_hook = screen_hook;
    { extern int fe_clean_fades; fe_clean_fades = settings_clean_fades(); }
    { extern int h1_skip_title; h1_skip_title = !settings_text_screens(); }
    if (getenv("HH_FRAMES")) max_frames = atol(getenv("HH_FRAMES"));
    if (getenv("HH_SHOT")) shot_every = atol(getenv("HH_SHOT"));
    if (getenv("HH_WAV")) wav_out = fopen(getenv("HH_WAV"), "wb");
    keyscript = getenv("HH_KEYS");
    if (getenv("HH_SHOTMS")) { shot_ms = atof(getenv("HH_SHOTMS")); next_shot_ms = shot_ms; }

    SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "permonitorv2");    /* real pixels on scaled (e.g. 250%) displays */
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1;
    }
    int base_w, base_h;
    SDL_Rect ub = { 0, 0, 0, 0 };
    int have_ub = SDL_GetDisplayUsableBounds(0, &ub) == 0 && ub.w > 0 && ub.h > 0;
    win_base(&base_w, &base_h);
    mn_scale_max = 8;
    if (have_ub) {                           /* Game Options offers the multiples that fit the desktop */
        int k1 = ub.w * 95 / 100 / base_w, k2 = ub.h * 90 / 100 / base_h;
        mn_scale_max = k1 < k2 ? k1 : k2;
        if (mn_scale_max < 1) mn_scale_max = 1;
    }
    if (scale < 1) {                         /* auto: the largest whole multiple that fits comfortably */
        scale = 3;
        if (have_ub) {
            int k1 = ub.w * 85 / 100 / base_w, k2 = ub.h * 85 / 100 / base_h;
            scale = k1 < k2 ? k1 : k2;
            if (scale < 1) scale = 1;
        }
    }
    if (scale > mn_scale_max) mn_scale_max = scale;
    mn_scale_cur = applied_scale = scale;
    win = SDL_CreateWindow(mn_title(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, base_w * scale,
                           base_h * scale, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    if (win) SDL_SetWindowMinimumSize(win, 320, base_h);
    for (const struct lib_file *e = liberty_embedded; win && e->name; e++)      /* the title bar icon */
        if (!strcmp(e->name, "icon32.rgba") && e->size == 32 * 32 * 4) {
            SDL_Surface *ic = SDL_CreateRGBSurfaceWithFormatFrom((void *)e->data, 32, 32, 32, 128, SDL_PIXELFORMAT_RGBA32);
            if (ic) { SDL_SetWindowIcon(win, ic); SDL_FreeSurface(ic); }
        }
    ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE | (hh_cfg.vsync ? SDL_RENDERER_PRESENTVSYNC : 0)) : NULL;
    if (!ren && win) ren = SDL_CreateRenderer(win, -1, 0);
    if (ren) {
        SDL_RendererInfo ri;
        if (SDL_GetRendererInfo(ren, &ri) == 0 && !(ri.flags & SDL_RENDERER_TARGETTEXTURE)) can_target = 0;
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 320, 200);
    }
    SDL_AudioSpec want = { 0 }, have;
    want.freq = 44100; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 1024; want.callback = audio_cb;
    adev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    sb_output_rate(adev ? have.freq : 44100); snd_lock_hook = audio_lock;
    if (adev) SDL_PauseAudioDevice(adev, 0);
    for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_IsGameController(i)) { pad = SDL_GameControllerOpen(i); break; }

    tp_idle_hook = idle; tp_delay_hook = delay; tp_readkey_hook = readkey; tp_keypressed_hook = keypressed;
    tp_runerror_hook = runerror; g_vsync_hook = vsync;
    g_fatal_hook = fatal; vf_fatal_hook = fatal; mod_missing_hook = missing_file; qs_notice_hook = osd_set; m_kb_bios_hook = kb_bios;
    e_joy_read_hook = no_joystick; e_speaker_hook = sb_speaker;
    h0_blaster_hook = blaster_env;
    m_frame_sync_hook = frame_sync; m_cfg_loaded_hook = cfg_loaded;

    carnage_exec = mod_exec; carnage_halt = carnage_halt_cb; carnage_text_screen = text_screen;
    carnage_enhanced = hh_cfg.mode == HH_ENHANCED;
    { extern int dlg_space_steps; dlg_space_steps = carnage_enhanced; }   /* intro: Space = one step */
    mod_unported_hook = unported; fe_sb_probe_hook = sb_present;
    { FILE *t = fs_open("HARRY5.-0", "rb");
      if (!t) { const char *m = "HARRY5.-0 not found: use -d <Alien Carnage folder>";
                fprintf(stderr, "%s\n", m); SDL_ShowSimpleMessageBox(0x10, mn_title(), m, win); return 1; }
      fclose(t); }
    t_next_tick = t_start = now();
    int j = setjmp(halt_jb);
    if (!j) {
        if (single || demo || opt_mission) {
            char a[128]; const char *ma = getenv("HH_MODARGS");     /* (tests: the program's own arguments) */
            snprintf(a, sizeof a, "%s%s%s-RUN", demo ? "*DEMOMODE* " : "", ma ? ma : "", ma ? " " : "");
            halt_code = mod_exec(single ? single : "harry5.-0", a);
        } else carnage_main(nargs, cargs);
    }
    fprintf(stderr, "exit code %d (0x%02x)\n", halt_code, halt_code);
    SDL_Quit();
    return halt_code;
}
