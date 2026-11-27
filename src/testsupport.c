#include <string.h>
#include <stdio.h>
#include <stdlib.h>
/* Hooks used by the end-to-end differential test (not part of the game). */
#include "h5vars.h"
#include "engine.h"
#include "game.h"
#include "sys.h"
#include <setjmp.h>

static jmp_buf ts_jb; static int ts_watch;
static void ts_halt(int code) { longjmp(ts_jb, 0x1000 | (code & 0xff)); }
static void ts_delay(uint16_t ms) { (void)ms; if (++ts_watch > 20000) longjmp(ts_jb, 0x2000); }

static int ts_budget, ts_before;
extern void (*m_frame_sync_hook)(void);
static void ts_sync(void)
{
    while (ts_before > 0 && ts_budget > 0) { e_timer_tick(); ts_budget--; ts_before--; }
}
static void ts_idle(void)
{
    if (ts_budget > 0) { e_timer_tick(); ts_budget--; ts_before--; }
    else W(0x0ec4) = 2;                 /* out of recorded ticks: let the wait finish */
    if (++ts_watch > 20000) longjmp(ts_jb, 0x2000);
}

/* one iteration of the s0000_4345 session loop starting at the player tick (the original is
 * stopped at its call at 0000:43E4), with `nticks` timer interrupts in between; returns the
 * number of ticks left unused, which are then run at the end. */
int ts_session_step(int nticks, int nbefore)
{
    ts_budget = nticks; ts_before = nbefore; ts_watch = 0;
    tp_idle_hook = ts_idle; m_frame_sync_hook = ts_sync;
    tp_halt_hook = ts_halt; tp_delay_hook = ts_delay;
    int j = setjmp(ts_jb);
    if (j) return -j;                   /* 0x1000|code: module exit; 0x2000: blocked waiting */
    m_player_tick(); e_update_actors();
    if (B(0xf74b)) { m_player_tick(); e_update_actors(); }
    m_frame_render();
    m_pause();
    if (W(0x011a) > 0) W(0x011a)--;
    if (B(0xac62 + 1)) m_quit_prompt();
    if (B(0x0fec) && B(0xf934) > 0) m_quit_prompt();
    int left = ts_budget;
    while (ts_budget > 0) { e_timer_tick(); ts_budget--; }
    if (!B(0x1c23) && B(0x0fec)) m_demo_play();
    return left;
}

#include "carnage.h"
static jmp_buf ts_cjb;
static void ts_chalt(int code) { longjmp(ts_cjb, 0x100 | (code & 0xff)); }
/* CARNAGE under test: returns the halt code (or 0 for a normal end) */
int ts_carnage(int argc, char **argv)
{
    carnage_halt = ts_chalt;
    int j = setjmp(ts_cjb);
    if (j) return j & 0xff;
    carnage_main(argc, argv);
    return 0;
}

/* ---- front-end programs: observation of the visible state ---------------------------------
 * The test records the distinct (VRAM, DAC) states seen at every Delay and palette upload; the
 * same is done with the original under the emulator.  Keys are applied when a given number of
 * distinct states has been seen. */
#include "modules.h"
#include "gfx.h"
#include "input.h"
#include "fe.h"
#include "units.h"
static uint64_t ts_obs_buf[65536]; static int ts_obs_n;
static const int *ts_keys; static int ts_nkeys, ts_ki;
static double ts_ms; static long ts_calls;
static uint64_t ts_hash(void)
{
    uint64_t h = 1469598103934665603ull;
    for (int i = 0; i < 64000; i++) { h ^= MEM[0xa0000 + i]; h *= 1099511628211ull; }
    for (int i = 0; i < 768; i++) { h ^= g_dac[i]; h *= 1099511628211ull; }
    for (int i = 0; i < 4000; i++) { h ^= MEM[0xb8000 + i]; h *= 1099511628211ull; }
    h ^= (uint8_t)(g_crtc_start >> 8); h *= 1099511628211ull;      /* CRTC start address (0Ch, 0Dh) */
    h ^= (uint8_t)g_crtc_start; h *= 1099511628211ull;
    return h;
}
static int ts_bq[32], ts_bq_n;               /* BIOS keyboard buffer */
static long ts_still;                         /* samples since the last new state */
static double ts_now, ts_still_since;          /* test time (ms); when the screen last changed */
static int ts_lastkey;
static void ts_observe(void)
{
    if (++ts_calls > 3000000) longjmp(ts_jb, 0x2000);
    uint64_t h = ts_hash();
    ts_still++;
    if (ts_obs_n == 0 || ts_obs_buf[ts_obs_n - 1] != h) {
        ts_still = 0; ts_still_since = ts_now;
        if (ts_obs_n < 65536) ts_obs_buf[ts_obs_n++] = h;
        const char *dd = getenv("TS_DUMP");
        if (dd) {                                   /* debugging: every distinct state to a file */
            char nm[600]; snprintf(nm, sizeof nm, "%s/port_%04d.bin", dd, ts_obs_n - 1);
            FILE *f = fopen(nm, "wb");
            if (f) { fwrite(MEM + 0xa0000, 1, 64000, f); fwrite(g_dac, 1, 768, f); fwrite(MEM + 0xb8000, 1, 4000, f); fputc(g_crtc_start >> 8, f); fputc(g_crtc_start & 0xff, f); fclose(f); }
        }
    }
    /* keys go straight into the key table and its snapshot (scan | 80h: release) */
    /* a key "at" state n, or (n < 0) once the screen has stayed the same for 200 samples */
    /* (n >= 100000: n - 100000 states after the previous key) */
    while (ts_ki < ts_nkeys && (ts_keys[2 * ts_ki] < 0 ? ts_still >= 200 && ts_now - ts_still_since >= 300 :
                                ts_keys[2 * ts_ki] >= 100000 ? ts_keys[2 * ts_ki] - 100000 + ts_lastkey <= ts_obs_n :
                                ts_keys[2 * ts_ki] <= ts_obs_n)) {
        if (ts_keys[2 * ts_ki] < 0) { ts_still = 0; ts_still_since = ts_now; }
        ts_lastkey = ts_obs_n;
        int k = ts_keys[2 * ts_ki + 1];
        if (k & 0x10000) {                           /* a BIOS key (ascii, scan): pressed and let go */
            if (ts_bq_n < 32) ts_bq[ts_bq_n++] = k & 0xffff;
            if (U.last_scan) B(U.last_scan) = (uint8_t)(((k >> 8) & 0x7f) | 0x80);
            ts_ki++; continue;
        }
        uint8_t was = U.keys ? B(U.keys + (k & 0x7f)) : 0;        /* the ISR's count of keys down */
        if (U.keys_held && !(k & 0x80) && !was) B(U.keys_held)++;
        if (U.keys_held && (k & 0x80) && was && B(U.keys_held)) B(U.keys_held)--;
        if (U.keys) B(U.keys + (k & 0x7f)) = (uint8_t)!(k & 0x80);
        if (U.keysnap) B(U.keysnap + (k & 0x7f)) = (uint8_t)!(k & 0x80);
        if (U.last_scan) B(U.last_scan) = (uint8_t)k;
        ts_ki++;
    }
}
static void ts_advance(double ms)
{
    ts_ms += ms; ts_now += ms;
    while (ts_ms >= 1000.0 * mod_pit_divisor / 1193182) { ts_ms -= 1000.0 * mod_pit_divisor / 1193182; mod_timer_tick(); }
}
static void ts_fe_delay(uint16_t ms) { if (ms) ts_observe(); ts_advance(ms); }
static void ts_fe_idle(void) { ts_fe_delay(1); }
static int ts_ext;                            /* CRT ReadKey: an extended key gives 0, then its scan code */
static int ts_readkey(void)
{
    if (ts_ext) { int e = ts_ext; ts_ext = 0; return e; }
    while (!ts_bq_n) ts_fe_idle();
    int k = ts_bq[0]; memmove(ts_bq, ts_bq + 1, (size_t)--ts_bq_n * sizeof ts_bq[0]);
    if (!(k & 0xff)) ts_ext = (k >> 8) & 0xff;
    return k & 0xff;
}
static int ts_keypressed(void) { ts_observe(); return ts_bq_n > 0 || ts_ext; }
static void ts_fe_vsync(void) { ts_observe(); ts_advance(1000.0 / 70); }
static void ts_fe_dac(uint8_t first, uint16_t count, const uint8_t *rgb)
{ (void)rgb; if (first + count >= 256) ts_observe(); }
/* run a program; keys = pairs (state index, scancode); returns the exit code (-1 if blocked) */
int ts_fe_run(const char *prog, const char *args, const int *keys, int nkeys, uint64_t *obs, int *nobs)
{
    ts_obs_n = 0; ts_still = 0; ts_lastkey = 0; ts_now = ts_still_since = 0; ts_keys = keys; ts_nkeys = nkeys; ts_ki = 0; ts_ms = 0; ts_calls = 0;
    fe_point_hook = ts_observe;
    memset(MEM + 0xa0000, 0, 0x20000); memset(g_dac, 0, 768); g_crtc_start = 0;   /* a fresh machine each run */
    ts_bq_n = 0; ts_ext = 0; tp_readkey_hook = ts_readkey; tp_keypressed_hook = ts_keypressed;
    tp_delay_hook = ts_fe_delay; tp_idle_hook = ts_fe_idle; g_vsync_hook = ts_fe_vsync; g_dac_hook = ts_fe_dac;
    int code;
    void (*h)(int) = tp_halt_hook;
    tp_halt_hook = ts_halt;
    if (setjmp(ts_jb)) code = -1;            /* blocked (or ran away) */
    else code = mod_exec(prog, args);
    tp_halt_hook = h;
    ts_observe();
    for (int i = 0; i < ts_obs_n; i++) obs[i] = ts_obs_buf[i];
    *nobs = ts_obs_n;
    return code;
}
/* the same FNV-1a over a caller's buffer (the test hashes the emulator's states with it) */
uint64_t ts_fnv(const uint8_t *p, int n)
{
    uint64_t h = 1469598103934665603ull;
    for (int i = 0; i < n; i++) { h ^= p[i]; h *= 1099511628211ull; }
    return h;
}
