/* Enhanced: run-ahead (Phase 2c).
 *
 * While HARRY5 waits for the tick after drawing frame n, the next step is run ahead of time with
 * the controls as they are now (m_spec_frame), the resulting frame n+1 is kept for display, and
 * the whole state is put back.  The game then runs that step for real when the tick comes; if the
 * controls change in between, the prediction is made again.  So what is on screen during the
 * wait is one step ahead: the extra frame of delay the in-between pictures bring is taken back
 * (with framerate = original it is one frame less delay than the DOS game).
 *
 * Anything that would leave the game's memory during the step -- sound, the speaker, a key
 * prompt, a delay, the end of the program -- stops the prediction instead (no prediction for that
 * frame).  The C globals the game keeps outside its memory are saved and put back. */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "h5vars.h"
#include "sys.h"
#include "gfx.h"
#include "game.h"
#include "engine.h"
#include "snd.h"
#include "input.h"
#include "interp.h"
#include "runahead.h"
#include "wide.h"
#include "decaf.h"

extern int16_t e_1cc3_prev_dx, e_1cc3_prev_dy;
extern uint16_t e_4965_cx;
extern void (*m_kb_bios_hook)(int on);
extern void (*m_set_mode_hook)(void);

int ra_enabled;
int ra_valid;                       /* a prediction for the frame after the current one */
uint8_t ra_vram[320 * 200];         /* its screen (as shown: from the CRTC start) */
uint8_t ra_dac[768];
uint8_t ra_sub[RA_SUBS + 1][288 * 144];   /* play area at alpha k/RA_SUBS from frame n to n+1 */
int ra_nsub;                        /* 0: no in-between pictures made */
uint8_t ra_wide[RA_WSUBS + 1][WS_MAXW * 200];    /* the same as wide canvases (wide.c) */
int ra_wn, ra_ws_w = -1, ra_ws_hud;
ip_keyframe ra_kpred;
#define kpred ra_kpred

static jmp_buf jb;
static int spec, need, check, checkable;
static unsigned input_serial, spec_serial;
static uint8_t *snapmem;
static long n_spec, n_fail;

void ra_input_changed(void) { input_serial++; }
int ra_predicting(void) { return spec; }

/* ---- stand-ins for the platform hooks while running ahead: any of them ends the attempt ---- */
static void stop(void) { longjmp(jb, 2); }
static void stop_v(void) { stop(); }
static void stop_i(int a) { (void)a; stop(); }
static void stop_u16(uint16_t a) { (void)a; stop(); }
static void stop_s(const char *m) { (void)m; stop(); }
static int stop_r(void) { stop(); return 0; }

static void hook(int phase)
{
    if (spec) {
        if (phase == 1) longjmp(jb, 1);       /* frame n+1 drawn: the prediction is complete */
        return;
    }
    if (phase == 1 && check && checkable) {
        /* test: the frame just drawn must be the one predicted */
        static long n, bad;
        uint16_t st = (uint16_t)(g_crtc_start * 4);
        int d = 0;
        for (int i = 0; i < 320 * 200; i++) d += ra_vram[i] != MEM[0xa0000 + (uint16_t)(st + i)];
        d += memcmp(ra_dac, g_dac, 768) != 0;
        n++; if (d) bad++;
        if (n % 100 == 0 || d) fprintf(stderr, "racheck %ld frames, %ld differ (last %d), %ld runs, %ld stopped\n",
                                       n, bad, d, n_spec, n_fail);
    }
    ip_hook(phase);
    if (phase == 1) { need = 1; ra_valid = 0; }
    else if (phase == 2) { checkable = ra_valid && spec_serial == input_serial; need = 0; ra_valid = 0; }
}

void ra_init(void)
{
    check = getenv("HH_RACHECK") != NULL;
    m_interp_hook = hook;
}

static void run(void)
{
    if (!snapmem && !(snapmem = malloc(MEM_SIZE))) { ra_enabled = 0; return; }
    memcpy(snapmem, MEM, MEM_SIZE);
    static uint8_t dac[768];
    memcpy(dac, g_dac, 768);
    uint16_t crtc = g_crtc_start;
    int16_t pdx = e_1cc3_prev_dx, pdy = e_1cc3_prev_dy; uint16_t cx = e_4965_cx;
    static uint8_t dstate[256]; decaf_save(dstate);       /* Decaf Mode's own state */
    void (*h_idle)(void) = tp_idle_hook; void (*h_delay)(uint16_t) = tp_delay_hook;
    int (*h_rk)(void) = tp_readkey_hook, (*h_kp)(void) = tp_keypressed_hook;
    void (*h_halt)(int) = tp_halt_hook, (*h_rte)(int) = tp_runerror_hook, (*h_kbb)(int) = m_kb_bios_hook;
    void (*h_vs)(void) = g_vsync_hook, (*h_mode)(void) = m_set_mode_hook, (*h_scr)(int) = g_screen_hook;
    void (*h_fat)(const char *) = g_fatal_hook, (*h_spk)(uint16_t) = e_speaker_hook;
    void (*h_kx)(void) = kb_emergency_exit_hook;
    tp_idle_hook = stop_v; tp_delay_hook = stop_u16; tp_readkey_hook = stop_r; tp_keypressed_hook = stop_r;
    tp_halt_hook = stop_i; tp_runerror_hook = stop_i; m_kb_bios_hook = stop_i; g_vsync_hook = stop_v;
    m_set_mode_hook = stop_v; g_screen_hook = stop_i; g_fatal_hook = stop_s; e_speaker_hook = NULL;
    kb_emergency_exit_hook = stop_v;
    snd_hold = 1; spec = 1;
    spec_serial = input_serial; n_spec++;
    volatile int r = setjmp(jb);
    if (r == 0) { m_spec_frame(); r = 2; }
    spec = 0;
    if (r == 1) {
        uint16_t st = (uint16_t)(g_crtc_start * 4);
        for (int i = 0; i < 320 * 200; i++) ra_vram[i] = MEM[0xa0000 + (uint16_t)(st + i)];
        memcpy(ra_dac, g_dac, 768);
        ip_capture(&kpred);
        ra_nsub = 0; ra_ws_w = -1;
        if (ws_enabled()) {                    /* (wide views cost more: fewer steps) */
            int ok = ip_enabled && ip_kcur.valid && (uint16_t)(ip_kcur.frame + 1) == kpred.frame;
            ra_wn = ok ? RA_WSUBS : 0;
            for (int k = 0; k <= ra_wn; k++)
                ws_render(ok ? &ip_kcur : &kpred, &kpred, ra_wn ? (double)k / ra_wn : 1.0, ra_wide[k]);
            ra_ws_w = ws_w; ra_ws_hud = ws_hud;
        } else if (ip_enabled && ip_kcur.valid && (uint16_t)(ip_kcur.frame + 1) == kpred.frame) {
            for (int k = 0; k <= RA_SUBS; k++) ip_draw_between(&ip_kcur, &kpred, (double)k / RA_SUBS, ra_sub[k]);
            ra_nsub = RA_SUBS;
        }
    } else { n_fail++; if (check && n_fail < 5) fprintf(stderr, "ra: run %ld stopped (%d)\n", n_spec, r); }
    tp_idle_hook = h_idle; tp_delay_hook = h_delay; tp_readkey_hook = h_rk; tp_keypressed_hook = h_kp;
    tp_halt_hook = h_halt; tp_runerror_hook = h_rte; m_kb_bios_hook = h_kbb; g_vsync_hook = h_vs;
    m_set_mode_hook = h_mode; g_screen_hook = h_scr; g_fatal_hook = h_fat; e_speaker_hook = h_spk;
    kb_emergency_exit_hook = h_kx;
    snd_hold = 0;
    memcpy(MEM, snapmem, MEM_SIZE);
    memcpy(g_dac, dac, 768);
    g_crtc_start = crtc;
    e_1cc3_prev_dx = pdx; e_1cc3_prev_dy = pdy; e_4965_cx = cx;
    decaf_restore(dstate);
    ra_valid = r == 1;
}

/* called by the platform while it waits: (re)predict when needed */
void ra_service(void)
{
    if (!ra_enabled || spec || !ip_in_wait) return;
    if (tp_argc > 1 && !strcmp(tp_argv[1], "*DEMOSAVE*")) return;     /* recording a demo */
    if (need || spec_serial != input_serial) {
        need = 0;
        run();
    }
}
