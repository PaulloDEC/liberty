/* Decaf Mode (Phase 6, first pass): gentler player movement, its own code paths.
 *
 * Goals (Paul's decaf_mode.txt):
 *   1. a smaller minimum step: a quarter tile (4 px) instead of half a tile (8 px);
 *   2. a tunable running speed;
 *   3. a brief tap moves Harry (the DOS game spends the first frame changing state, so a tap
 *      shorter than about two frames does nothing, and a slightly longer one moves 16 px);
 *   4. starting the jetpack keeps the running momentum and lifts off at once;
 *   5. letting go of the jetpack eases into the fall (the climb carries on and slows) instead of
 *      stopping dead and dropping ever faster to 15 px a frame.
 * How:
 *   - walking (states 0Ah/0Bh): a step of min_step, step_pause frames standing still, a second
 *     step, then run_speed; a walk that starts from standing makes its first step in the same
 *     frame (3), and a tap of up to 1 + step_pause frames is exactly one step (1, 3);
 *   - the platform holds a key that was pressed and released between two game frames until a
 *     frame has seen it (3; sdl_main.c, decaf_tap_latch);
 *   - state changes are watched around the player's state machine: into the jetpack from
 *     walking / falling / standing sets its drift from the momentum and a starting lift (4); out
 *     of it into falling, and walking off a ledge, give the fall the same momentum (5);
 *   - falling (state 7) is decaf_fall: vertical speed in 1/16 px with gravity and a lower top
 *     speed, starting upwards when the jetpack was climbing, and starting in the frame the
 *     jetpack is let go (5);
 *   - the jetpack's wall test no longer kills the drift on a slope's surface (decaf_jet_pre).
 * Never during a demo (playing or recording), so the attract demos stay as recorded.  The
 * state below lives outside the game's memory: run-ahead saves and restores it (decaf_save).
 * Tunables: harryport.ini decaf_* (see settings.c). */
#include <string.h>
#include "h5vars.h"
#include "engine.h"
#include "game.h"
#include "input.h"
#include "sys.h"
#include "decaf.h"

decaf_tune decaf_cfg = { 6, 4, 10, 10, 1, 1, 1 };
int decaf_on;

static struct {
    int run_frames;              /* frames walked so far in this walk */
    int vy, suby;                /* fall speed and position fraction, 1/16 px */
    int prev_state;
    int jl, jd;                  /* the jetpack's values before this frame's state code */
    int walk_dir;                /* -1 / 1: the direction of the last walk */
    int last;                    /* the state after the last frame */
    int jet_fall;                /* the jetpack just let go (its fall momentum is set) */
} st;

typedef char decaf_state_fits[sizeof st <= 256 ? 1 : -1];   /* run-ahead keeps 256 bytes */
void decaf_save(void *buf) { memcpy(buf, &st, sizeof st); }
void decaf_restore(const void *buf) { memcpy(&st, buf, sizeof st); }
int decaf_state_size(void) { return (int)sizeof st; }

#define demo_play B(0x0fec)
int decaf_active(void) { return decaf_on && !demo_play && !(tp_argc > 1 && !strcmp(tp_argv[1], "*DEMOSAVE*")); }

#define SOLID(dx, dy) e_solid_at((uint16_t)(player_x + (dx)), (uint16_t)(player_y + (dy)))
#define fall_speed B(0x14d)
#define fall_drift SB(0x14e)
#define jet_lift   B(0x148)
#define jet_drift  SB(0x149)
#define engine_out B(0x0004)

/* walking, in place of walk() (s0000_0c75 / s0000_0d21) */
void decaf_walk(int8_t dir, uint16_t animvar, uint8_t mirror, uint8_t held)
{
    if (!held) { player_state = 0; st.run_frames = 0; return; }
    if ((in_thrust || in_up) && !in_down) player_state = 0x0f;
    /* first step, a pause (so a tap of a frame or two is exactly one step), a second step, then
     * running */
    int f = st.run_frames, p = decaf_cfg.step_pause;
    int step = f == 0 ? decaf_cfg.min_step : f <= p ? 0 : f == p + 1 ? decaf_cfg.min_step : decaf_cfg.run_speed;
    int8_t dx = (int8_t)(dir * step);
    st.run_frames++; st.walk_dir = dir;
    if (dx && e_walk(((uint32_t)DSEG << 16) | PL, dx) == 1) {     /* off a ledge */
        player_x += dx;
        player_state = 7;
        return;
    }
    if (e_player_touches(0x22)) do { player_x -= dir; } while (e_player_touches(0x22));
    if (e_player_touches(0x43)) do { player_x -= dir; } while (e_player_touches(0x43));
    if (PL_W(R_13) % 2 == 0) {
        if (B(animvar) >= 5) B(animvar) = 0; else B(animvar)++;
    }
    player_frame = B(animvar);
    PL_B(R_10) = mirror;
}

/* falling, in place of m_state_fall (s0000_10ed) */
void decaf_fall(void)
{
    player_frame = 0x18; PL_W(0x24) = 0xffff;
    if (in_left) PL_B(R_10) = 1;
    if (in_right) PL_B(R_10) = 0;
    if (in_left) { if (fall_drift > 0) fall_drift = 0; else if (fall_drift > -15) fall_drift--; }
    if (in_right) { if (fall_drift < 0) fall_drift = 0; else if (fall_drift < 15) fall_drift++; }
    if (!in_left && !in_right) {
        if (fall_drift > 0) fall_drift--;
        if (fall_drift < 0) fall_drift++;
    } else if (PL_W(R_13) % 2 == 0) {
        e_spawn_actor(0x1a, player_x, (int16_t)(player_y + 0x0f), 0, 0);
    }
    /* sideways: the drift carries on even without a key (it is the momentum), walls stop it */
    int16_t half = (int16_t)(fall_drift / 2);
    if (half) {
        int free_ = 1;
        int16_t edge = half < 0 ? half : (int16_t)(0x20 + half);
        for (int i = 0; i <= 0x20; i++) if (SOLID(edge, i)) { free_ = 0; break; }
        if (free_) player_x += half; else fall_drift = 0;
    }
    /* down (or still up): gravity in 1/16 px */
    st.vy += decaf_cfg.gravity;
    if (st.vy > decaf_cfg.fall_max * 16) st.vy = decaf_cfg.fall_max * 16;
    st.suby += st.vy;
    int n = st.suby / 16; st.suby -= n * 16;
    fall_speed = (uint8_t)(st.vy > 0 ? (st.vy / 16 > 15 ? 15 : st.vy / 16) : 0);
    for (; n < 0; n++) {                       /* rising */
        if (SOLID(0x10, -1)) { st.vy = 0; st.suby = 0; break; }
        player_y--;
    }
    for (int k = 0; k < n; k++) {
        player_y++;
        if (SOLID(0x10, 0x23)) {
            uint8_t t = e_fg_tile((uint16_t)(player_x + 0x10), (uint16_t)(player_y + 0x25));
            if (t >= 0x76 && t <= 0x77 && B(0xf72b) == 1)
                e_spawn_actor(0x2d, (int16_t)(player_x + 7), (int16_t)(player_y + 0x0f), 0, 0);
            B(0x117) = 0; player_state = 0; fall_drift = 0; fall_speed = 0; st.vy = 0; st.suby = 0;
            st.run_frames = 0;
            return;
        }
    }
    if ((in_thrust || in_up) && engine_out == 0) { player_state = 0x0f; fall_speed = 0; return; }
    if (!in_thrust && !in_up && engine_out != 0) B(0x14c) = 1;
    if ((in_thrust || in_up) && !in_down && B(0x14c)) {
        player_state = 0x0f; engine_out = 0; B(0x14c) = 0; fall_speed = 0;
    }
}

static int clamp15(int v) { return v > 15 ? 15 : v < -15 ? -15 : v; }

/* before the state code runs */
void decaf_before(void)
{
    /* a fall that began at the top of the tick (standing with no floor) starts from rest, unless
     * it is the jetpack's let-go fall */
    if (player_state == 7 && st.last != 7 && !st.jet_fall) { st.vy = 0; st.suby = 0; }
    st.jet_fall = 0;
    st.prev_state = player_state;
    st.jl = jet_lift; st.jd = jet_drift;
}

/* after it: carry momentum across the state change */
void decaf_after(void)
{
    int from = st.prev_state, to = player_state;
    st.last = to;
    if (from == to) return;
    int walking = from == 0x0a || from == 0x0b;
    if (to == 0x0f) {                           /* into the jetpack */
        if (walking) jet_drift = (int8_t)clamp15(st.walk_dir * decaf_cfg.run_speed * 3);
        else if (from == 7) jet_drift = (int8_t)clamp15(fall_drift * 3 / 2);
        if (jet_lift < decaf_cfg.launch_lift) jet_lift = (uint8_t)decaf_cfg.launch_lift;
        st.vy = 0; st.suby = 0; st.run_frames = 0;
    } else if (to == 7 || (to == 0 && from == 0x0f)) {   /* into a fall (the jet goes via state 0) */
        if (from == 0x0f) {
            fall_drift = (int8_t)clamp15(st.jd * 2 / 3);
            st.vy = -(st.jl / 3) * 16; st.suby = 0; st.jet_fall = 1;
        } else if (walking) {
            fall_drift = (int8_t)clamp15(st.walk_dir * decaf_cfg.run_speed * 2);
            st.vy = 0; st.suby = 0;
        } else if (from != 7) { st.vy = 0; st.suby = 0; }
        st.run_frames = 0;
    } else if ((to == 0x0a || to == 0x0b) && from == 0) {
        st.run_frames = 0;
    }
}

/* the jetpack let go in mid-air: the DOS game spends that frame in state 0 without moving (the
 * jet code zeroes lift and drift first) and starts falling the next; Decaf falls at once, so
 * the arc has no stop in it */
int decaf_fall_now(void)
{
    return st.prev_state == 0x0f && player_state == 0 && st.jet_fall &&
           !e_solid_at((uint16_t)(player_x + 0x10), (uint16_t)(player_y + 0x25));
}

/* before the jetpack's own step: its sideways wall test covers the body down to the feet, so
 * flying (or taking off) up a slope stops the drift dead (and it builds up again from 0).  When
 * only the lowest rows are blocked -- the slope's surface -- lift Harry over it instead, as
 * walking up a slope does. */
void decaf_jet_pre(void)
{
    int dx = jet_drift / 3;
    if (!dx) return;
    int dir = dx < 0 ? -1 : 1, n = dx < 0 ? -dx : dx;
    int side = dx < 0 ? -1 : 0x1f;
    /* the columns the body's leading edge will cross this frame */
    int low = 0, high = 0;
    for (int c = 0; c < n; c++)
        for (int i = 0; i <= 0x20; i++)
            if (SOLID(side + dir * c, i)) { if (i >= 0x18) low = 1; else high = 1; }
    if (!low || high) return;
    for (int k = 1; k <= 8; k++) {
        if (SOLID(0x10, -k)) return;
        int clear = 1;
        for (int c = 0; c < n && clear; c++)
            for (int i = 0; i <= 0x20; i++) if (SOLID(side + dir * c, i - k)) { clear = 0; break; }
        if (clear) { player_y -= k; return; }
    }
}

/* a walk that starts from standing takes its first step at once */
int decaf_walk_now(void)
{
    return st.prev_state == 0 && (player_state == 0x0a || player_state == 0x0b);
}
