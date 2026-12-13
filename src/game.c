/* HARRY5 main program (original segment 0000). */
#include "h5vars.h"
#include "engine.h"
#include "gfx.h"
#include "game.h"
#include "menus.h"
#include "quicksave.h"
#include "runahead.h"
#include "snd.h"
#include "units.h"
#include "sys.h"
#include "input.h"
#include "decaf.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

/* s0000_3e35: draw the player (frame at +0Bh of record 0) */
void m_draw_player(void)
{
    uint16_t p = SHOT(0);
    if (player_state >= 0x12 && player_state <= 0x14) B(p + R_11) = 0;
    if (B(p + R_23) == 0)
        g_sprite(player_frame, (int16_t)(player_x - cam_x), (int16_t)(player_y - cam_y), B(p + R_10), B(p + R_11));
    W(p + R_13)++;
}

#define SOLID(dx, dy) e_solid_at((uint16_t)(player_x + (dx)), (uint16_t)(player_y + (dy)))

/* s0000_13b6: player state 0 (standing).  Feet probe at (x+16, y+37). */
void m_state_stand(void)
{
    PL_W(7) = 0; PL_W(9) = 0; player_frame = 6; B(0x0116) = 0;
    if (!SOLID(0x10, 0x25)) { player_state = 7; return; }
    if (in_right && !in_up && !in_down) { player_state = 0x0b; idle_timer = 0; return; }
    if (in_left && !in_up && !in_down) { player_state = 0x0a; idle_timer = 0; return; }
    if ((in_thrust || in_up) && !in_down) {
        if (e_player_touches(0x29)) { player_state = 0x15; B(0x1c24) = B(ACT(touched_actor) + 0x24); }
        else if (e_player_touches(0x2a)) player_state = 0x16;
        else player_state = 0x0f;
        return;
    }
    if (in_down) { player_state = 0x0c; return; }
    if (SOLID(0x10, 0x25) && B(0x19f8) == 0) {
        int edge;
        if (!SOLID(0x18, 0x25) && !SOLID(0x18, 0x2d) && PL_B(R_10) == 0) edge = 1;
        else edge = !SOLID(0, 0x25) && !SOLID(0, 0x2d) && PL_B(R_10) != 0;
        if (edge) { if (!in_fire) player_state = 0x10; return; }
    }
    idle_timer++;
    if (idle_timer > 0x1f4) player_frame = B(0x150 + (uint16_t)(idle_timer - 0x1f4));
    if (idle_timer > 0x209) idle_timer = 0;
}

/* s0000_0be1: player state 11h: respawn/teleport-in animation (frames from table DS:135) */
void m_state_respawn(void)
{
    if (B(0x13f) == 1) e_sound(3, 0x40, 0x0f, 7);
    PL_B(R_11) = 0; PL_B(R_23) = 0; B(0x98aa) = 0; PL_W(0x24) = 0xffff;
    B(0x13f)++;
    player_frame = B(0x135 + B(0x13f));
    if (B(0x13f) > 9) { B(0x13f) = 1; player_state = 7; W(0x9898) = 0x64; }
}

/* s0000_0c3c: player state 0Ch: ducking while Down is held */
void m_state_duck(void)
{
    if (in_down) { PL_W(0x26) = 5; player_frame = 0x0b; }
    else { PL_W(7) = 0; PL_W(9) = 0; player_state = 0; B(0x118) = 0; }
    if (B(0x142) > 0) B(0x142)--;
}

/* push the player out of actors of the given type (22h, 43h: solid objects) */
static void push_out(uint8_t type, int16_t step)
{
    if (e_player_touches(type))
        do { player_x += step; } while (e_player_touches(type));
}

/* s0000_0c75 / s0000_0d21: player states 0Bh / 0Ah: walking right / left */
static void walk(int8_t dx, uint16_t animvar, uint8_t mirror, uint8_t held)
{
    if (!held) { player_state = 0; return; }
    if ((in_thrust || in_up) && !in_down) player_state = 0x0f;
    if (e_walk(((uint32_t)DSEG << 16) | PL, dx) == 1) {
        player_x += dx;
        player_state = 7;
        return;
    }
    push_out(0x22, dx > 0 ? -1 : 1);
    push_out(0x43, dx > 0 ? -1 : 1);
    if (PL_W(R_13) % 2 == 0) {
        if (B(animvar) >= 5) B(animvar) = 0; else B(animvar)++;
    }
    player_frame = B(animvar);
    PL_B(R_10) = mirror;
}
void m_state_walk_right(void) { walk(8, 0x144, 0, in_right); }
void m_state_walk_left(void)  { walk(-8, 0x146, 1, in_left); }

/* s0000_1355: player state 10h: idle fidget (random frames 17h/18h) until any input */
void m_state_fidget(void)
{
    PL_W(0x24) = 0xffff;
    if (in_fire || in_thrust || in_left || in_right || in_up || in_down) { player_state = 0; return; }
    uint16_t r = tp_random(5);
    if (r == 1) player_frame = 0x17;
    else if (r == 2) player_frame = 0x18;
}

#define fall_speed B(0x14d)       /* 0..15 px per frame */
#define fall_drift SB(0x14e)      /* -15..15, horizontal drift (moves drift/2 px) */

/* s0000_10ed: player state 7: falling. */
void m_state_fall(void)
{
    player_frame = 0x18; PL_W(0x24) = 0xffff;
    if (fall_speed < 0x0f) fall_speed++;
    if (in_left) PL_B(R_10) = 1;
    if (in_right) PL_B(R_10) = 0;
    if (in_left) { if (fall_drift > 0) fall_drift = 0; else if (fall_drift > -15) fall_drift--; }
    if (in_right) { if (fall_drift < 0) fall_drift = 0; else if (fall_drift < 15) fall_drift++; }
    if (!in_left && !in_right) {
        if (fall_drift > 0) fall_drift--;
        if (fall_drift < 0) fall_drift++;
    } else if (PL_W(R_13) % 2 == 0) {
        e_spawn_actor(0x1a, player_x, (int16_t)(player_y + 0x0f), 0, 0);   /* jet smoke puff */
    }
    int16_t half = (int16_t)(fall_drift / 2);
    if (in_left) {
        int free_ = 1;
        for (uint8_t i = 0; ; i++) {
            if (e_solid_at((uint16_t)(half + player_x), (uint16_t)(i + player_y))) free_ = 0;
            if (i == 0x20) break;
        }
        if (free_) player_x += half;
    }
    if (in_right) {
        int free_ = 1;
        for (uint8_t i = 0; ; i++) {
            if (e_solid_at((uint16_t)(player_x + 0x20 + half), (uint16_t)(i + player_y))) free_ = 0;
            if (i == 0x20) break;
        }
        if (free_) player_x += half;
    }
    uint8_t n = fall_speed;
    if (n < 1) return;
    for (uint8_t k = 1; ; k++) {
        player_y++;
        if (SOLID(0x10, 0x23)) {
            uint8_t t = e_fg_tile((uint16_t)(player_x + 0x10), (uint16_t)(player_y + 0x25));
            if (t >= 0x76 && t <= 0x77 && B(0xf72b) == 1)
                e_spawn_actor(0x2d, (int16_t)(player_x + 7), (int16_t)(player_y + 0x0f), 0, 0);  /* splash */
            B(0x117) = 0; player_state = 0; fall_drift = 0; fall_speed = 0;
            return;
        }
        if ((in_thrust || in_up) && B(0x0004) == 0) { player_state = 0x0f; fall_speed = 0; return; }
        if (!in_thrust && !in_up && B(0x0004) != 0) B(0x14c) = 1;
        if ((in_thrust || in_up) && !in_down && B(0x14c)) {
            player_state = 0x0f; B(0x0004) = 0; B(0x14c) = 0; fall_speed = 0;
        }
        if (k == n) break;
    }
}

#define fuel       B(0x98a4)
#define jet_lift   B(0x148)        /* 0..15 */
#define jet_drift  SB(0x149)       /* -15..15 */
#define jet_sputter B(0x117)
#define engine_out B(0x0004)

/* s0000_0e13: player state 0Fh: jetpack. */
void m_state_jet(void)
{
    player_frame = 0x0e;
    if (in_left) PL_B(R_10) = 1;
    if (in_right) PL_B(R_10) = 0;
    if (in_left) { if (jet_drift > 0) jet_drift = 0; else if (jet_drift > -15) jet_drift--; }
    if (in_right) { if (jet_drift < 0) jet_drift = 0; else if (jet_drift < 15) jet_drift++; }
    if (!in_left && !in_right) {
        if (jet_drift > 0) jet_drift--;
        if (jet_drift < 0) jet_drift++;
    }
    if (in_thrust || in_up) {
        if (fuel < 0x14 && B(0x14a) == 0 && B(0xf72c) < 5) {
            B(0x14a) = 1;
            e_msg_start(((uint32_t)DSEG << 16) | 0x574, 3);
            tp_strstore(0x98ba, "Your fuel is running out Harry!^You need to find a PowerUp Dispenser.", 0xff);
        }
        if (SOLID(0x10, 0) && !SOLID(0x10, 0x24))
            do { player_y++; } while (SOLID(0x10, 0));
        if (fuel < 5) {
            jet_sputter++;
            if (jet_sputter > (uint16_t)(tp_random(0x1e) + 0x14)) {
                engine_out = 1; jet_sputter = 0; player_state = 0; jet_lift = 0; jet_drift = 0;
                return;
            }
        } else if (PL_W(R_13) % 0x14 == 0) fuel--;
        if (jet_lift < 0x0f) jet_lift++;
        if (PL_W(R_13) % 2 == 0) e_spawn_actor(0x1a, player_x, (int16_t)(player_y + 0x0f), 0, 0);
    } else {
        player_state = 0; jet_lift = 0; jet_drift = 0; jet_sputter = 0;
    }
    int16_t dx = (int16_t)(jet_drift / 3);
    int16_t dy = (int16_t)-(int16_t)(jet_lift / 3);
    int16_t adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    int16_t steps = adx > ady ? adx : ady;
    if (steps < 1) return;
    uint8_t bx = 0, by = 0;
    for (int16_t w = 1; ; w++) {
        if (!bx) {
            if (dx < 0) {
                for (int16_t i = 0; ; i++) { if (SOLID(-1, i)) bx = 1; if (i == 0x20) break; }
                if (!bx) player_x--; else jet_drift = 0;
            } else if (dx > 0) {
                for (int16_t i = 0; ; i++) { if (SOLID(0x1f, i)) bx = 1; if (i == 0x20) break; }
                if (!bx) player_x++; else jet_drift = 0;
            }
        }
        if (!by && dy < 0) {
            if (SOLID(0x10, -1)) by = 1; else player_y--;
        }
        if (w == steps) break;
    }
}

#define on_conveyor B(0x19f8)
#define FGT(dx, dy) e_fg_tile((uint16_t)(player_x + (dx)), (uint16_t)(player_y + (dy)))
#define IN(t, a, b) ((t) >= (a) && (t) <= (b))

/* s0000_1fa1: conveyor belts / moving floor tiles under the player's feet. */
void m_conveyors(void)
{
    on_conveyor = 0;
    if (!SOLID(0x10, 0x25)) return;
    uint8_t m = B(0xf72b);
    if (m == 3) return;
    if (m == 2) {
        uint8_t t = FGT(0x10, 0x25);
        if (IN(t, 0x32, 0x34)) { player_x -= 4; on_conveyor = 1; return; }
        if (IN(t, 0x44, 0x46)) { player_x += 4; on_conveyor = 1; return; }
        if (IN(t, 0x30, 0x31) || IN(t, 0x42, 0x43)) {
            player_x -= 4; on_conveyor = 1;
            do { player_y++; } while (!SOLID(0x10, 0x25));
            return;
        }
        if (IN(t, 0x2e, 0x2f) || IN(t, 0x40, 0x41)) {
            player_x -= 4; on_conveyor = 1;
            do { player_y--; } while (SOLID(0x10, 0x25));
            player_y++;
            return;
        }
        if (IN(t, 0x52, 0x53) || IN(t, 0x64, 0x65)) {
            player_x += 4; on_conveyor = 1;
            do { player_y++; } while (!SOLID(0x10, 0x25));
            return;
        }
        if (IN(t, 0x54, 0x55) || IN(t, 0x66, 0x67)) {
            player_x += 4; on_conveyor = 1;
            do { player_y--; } while (SOLID(0x10, 0x25));
            player_y++;
        }
        return;
    }
    if (m == 1) {
        uint8_t t = FGT(0x10, 0x15);
        int hit = t == 0x34 || t == 0x46 || IN(t, 0x88, 0x89);
        if (!hit) {
            if (tileflags(FGT(0x10, 0x15)) == 0) return;
            t = FGT(0, 0x15);
            hit = t == 0x34 || t == 0x46 || IN(t, 0x88, 0x89);
            if (!hit) return;
        }
        if (!SOLID(0x1f, 0x20)) player_x += 4;
        on_conveyor = 1;
    }
}

/* s0000_1f6f: start the death sequence selected by `dying` (1 -> 14h, 2 -> 13h, 3 -> 12h) */
void m_check_dying(void)
{
    switch (B(0x98aa)) {
    case 1: player_state = 0x14; break;
    case 2: player_state = 0x13; break;
    case 3: player_state = 0x12; break;
    }
}

static int weapon_ready(void)
{
    switch (weapon) {
    case 1: return 1;
    case 2: return B(0x98a1) > 0;
    case 3: return B(0x98a0) > 0;
    case 4: return B(0x98a2) > 0;
    case 5: return B(0x98a3) > 0;
    case 6: return B(0x989f) > 0;
    }
    return 0;
}
/* s0000_21f7: if the current weapon has no ammo, cycle to the next usable one (1..6) and redraw
 * its HUD icon. */
void m_check_weapon(void)
{
    B(0x185c) = (uint8_t)weapon_ready();
    if (B(0x185c)) return;
    B(0x185c) = 0;
    do {
        if (weapon < 6) weapon++; else weapon = 1;
        B(0x185c) = (uint8_t)weapon_ready();
    } while (!B(0x185c));
    g_icon(weapon, 3, 0x93, 0);
    W(0x11a) = 6;
}

/* weapon fire helpers (s0000_19f7, 19dd, 1a26, 1a40, 1983) */
void m_fire_w2(void)
{
    player_frame = in_down ? 0x0d : 0x0c;
    e_spawn_shot(0x33, player_x, player_y, 0, 0, 5);
}
void m_fire_w3(void) { e_spawn_shot(0x08, player_x, player_y, 0, 0, 0); }
void m_fire_w4(void) { e_spawn_shot(0x27, player_x, player_y, 0, 0, 0); }
void m_fire_w5(void) { e_spawn_shot(0x2e, (int16_t)(player_x + 0x12), player_y, 0, 0, 0); }
void m_fire_w6(void)        /* smart bomb: flash, zero the health of every on-screen actor */
{
    g_flash();
    for (W(0x18f0) = 1; ; W(0x18f0)++) {
        uint16_t a = ACT(W(0x18f0));
        if (B(a) != 0 && e_on_screen(((uint32_t)DSEG << 16) | a)) B(a + 0x12) = 0;
        if (W(0x18f0) == ACTOR_MAX) break;
    }
    e_sound(2, 0x40, (uint8_t)-0x0a, 8);
}

/* s0000_0b8f: flamethrower: spawn a flame shot (25h) in front of the player */
void m_fire_flame(void)
{
    PL_W(0x24) = 1;
    int16_t x = (int16_t)(player_x + (PL_B(R_10) ? 8 : 6));
    e_spawn_shot(0x25, x, (int16_t)(player_y + 8 + PL_I(0x26)), 0, 0, 1);
}

#include "files.h"
#define dying     B(0x98aa)
#define lvl_done  B(0x054d)
#define msg_len   B(0x98ba)
#define bgdelay   W(0x011a)     /* frames until the HUD may be redrawn (shop, pickups) */
#define ammo6     B(0x989f)
#define ammo3     B(0x98a0)
#define ammo2     B(0x98a1)
#define ammo4     B(0x98a2)
#define ammo5     B(0x98a3)
#define credits   W(0x989a)
#define demo_play B(0x0fec)

/* s149c_00c6: write HARRY.CFG (53 bytes at DS:F718) and HARRY.TOP (100 bytes at DS:F74E) */
void m_save_cfg(void)
{
    fs_write("HARRY.CFG", LP(DSEG, U.cfg), 0x35);
    fs_write("HARRY.TOP", LP(DSEG, (uint16_t)(U.cfg + 0x36)), 0x64);
}

/* s0000_0000: leave the game module with DOS exit code `code`, carrying the player's state over
 * in HARRY.CFG (ammo, credits, lives, score, rescued count, time). */
void m_exit(uint8_t code)
{
    B(0xf722) = 0x64;
    B(0xf723) = ammo6; B(0xf724) = ammo3; B(0xf725) = ammo2; B(0xf726) = ammo4; B(0xf727) = ammo5;
    W(0xf728) = credits;
    B(0xf72a) = lives;
    DW(0xf731) = DW(0x98a6);
    B(0xf736) = B(0x9894);
    DW(0xf737) = DW(0x9890);
    m_save_cfg();
    tp_halt(code);
}

/* s0000_0ab0: camera follows the player (x exactly, y with 1/5 easing), then derives the layer
 * scroll positions (background at 1/4 speed for parallax maps). */
void m_camera(void)
{
    if (player_state == 0x14) return;
    W(0x055e) = (uint16_t)((player_x - 0x90 + 0x12) & 0xfffe);
    if ((int16_t)(cam_y + 0x34) < player_y) cam_y += (int16_t)((int16_t)(player_y - cam_y - 0x34) / 5);
    if ((int16_t)(cam_y + 0x34) > player_y) cam_y -= (int16_t)((int16_t)(cam_y + 0x34 - player_y) / 5);
    if ((int32_t)W(0x0560) + (int32_t)cam_ylimit > 0) cam_y += cam_ylimit;   /* as in the original */
    else W(0x0560) = 0;
    FGL_SX = W(0x055e); FGL_SY = W(0x0560);
    W(0xf302) = W(0x055e); W(0xf304) = W(0x0560);
    if (map_bgmode) { BGL_SX = FGL_SX; BGL_SY = FGL_SY; }
    else { BGL_SX = (uint16_t)((FGL_SX >> 2) & 0xfffe); BGL_SY = (uint16_t)((FGL_SY >> 2) & 0xfffe); }
}

/* s0000_1a5d: player state 16h: standing in the exit lift until the level ends */
void m_state_lift(void)
{
    PL_W(R_0B) = 0x10; PL_W(0x24) = 0xffff;
    if (lvl_done) player_state = 0;
}

/* s0000_1a9c: player state 15h: at a shop terminal (item DS:1C24, prices DS:1C27..): shows the
 * price on both pages; Fire buys, Up leaves. */
void m_state_shop(void)
{
    uint8_t item = B(0x1c24);
    if (PL_W(R_13) % 10 == 0 && bgdelay == 0 && B(0x552) == 0 && msg_len == 0 && B(0x1d0) == 0) {
        B(0x1d0) = 1;
        for (int page = 0; page < 2; page++) {
            g_vga_bank((uint8_t)page);
            if (item >= 1 && item <= 6) {
                uint8_t s[40];
                char buf[24]; int n = snprintf(buf, sizeof buf, "%u Credits", B(0x1c26 + item));
                s[0] = (uint8_t)n; memcpy(s + 1, buf, (size_t)n);
                memcpy(FP(SCRATCH(0x100)), s, (size_t)n + 1);
                e_show_msg(SCRATCH(0x100));
            }
        }
    }
    if (!in_up) { W(0x1ce) = 0; B(0x1d0) = 0; player_state = 0; return; }
    if (!in_fire && W(0x1ce) > 0) W(0x1ce) = 0;
    PL_W(R_0B) = 0x10;
    if (!in_fire || W(0x1ce) > 0) return;
    W(0x1ce) = 0x0a;
    if (item == 0) fuel_ = 0x64;
    else if (item >= 1 && item <= 6) {
        uint8_t price = B(0x1c26 + item);
        if (price <= credits) {
            static const uint8_t wpn[7] = { 0, 2, 3, 4, 0, 5, 6 };
            if (item != 4) weapon = wpn[item];
            e_sound(2, 0x40, 0, 0x0b);
            credits -= price;
            switch (item) {
            case 1: PL_W(R_0B) = 0x11; ammo2++; break;
            case 2: PL_W(R_0B) = 0x11; ammo3++; break;
            case 3: PL_W(R_0B) = 0x11; ammo4++; break;
            case 4: invuln = 0x1f4; PL_W(R_0B) = 0x11; break;
            case 5: PL_W(R_0B) = 0x11; ammo5++; break;
            case 6: PL_W(R_0B) = 0x11; ammo6++; break;
            }
        } else {
            e_msg_start(((uint32_t)DSEG << 16) | 0x574, 3);
            tp_strstore(0x98ba, "You need more credits!", 0xff);
        }
    }
    g_icon(weapon, 3, 0x93, 0);
    bgdelay = 6;
}

/* sound unit hooks: s133d_09e5 (stop digital sound / release the SB) and s133d_0aab (stop music) */
static void sb_off(void)
{
    if (B(0xf718) >= 2 && B(0xf718) <= 3 && W(0xf644) > 0) { snd_stop(); W(0xf644) = 0; B(0xf622) = 0; }
}
static void music_stop(void) { snd_free(); }

/* lose a life; with none left the game is over (exit code 65h) */
static void lose_life(void)
{
    if (lives > 0) lives--;
    else { sb_off(); music_stop(); m_exit(0x65); }
}

/* back to the last checkpoint (DS:F73B/F73D) */
static void respawn_pos(void)
{
    PL_W(0x24) = 0xffff;
    player_x = I(0xf73b); player_y = I(0xf73d);
    cam_x = (int16_t)(player_x - 0x90); cam_y = (int16_t)(player_y - 0x34);
}

/* in demo playback a death ends the demo (exit code 78h) */
static void demo_death(void)
{
    if (demo_play) { sb_off(); m_exit(0x78); }
}

/* s0000_17c2: player state 12h: killed (health ran out): animation from DS:019C, explosions and
 * the death message, fade, then respawn at the checkpoint. */
void m_state_die_blast(void)
{
    uint8_t ph = B(0x1a8);
    if (ph == 1) {
        PL_B(R_11) = 0;
        if (W(0x1a6) <= 0x0a) {
            if (PL_W(R_13) % 3 != 0) return;
            PL_W(R_0B) = B(0x19b + W(0x1a6));
            if (W(0x1a6) > 0x0b) PL_W(0x24) = 0xffff;
            W(0x1a6)++;
            return;
        }
        if (B(0x1a9) < 5) {
            if (B(0x1a9) == 1) e_msg_start(((uint32_t)DSEG << 16) | 0x1aa, 5);
            int16_t rx = (int16_t)tp_random(0x1e), ry = (int16_t)tp_random(0x1e);
            e_spawn_actor(0x30, (int16_t)(player_x + rx), (int16_t)(player_y + ry), 0, 9);
            rx = (int16_t)tp_random(0x1e); ry = (int16_t)tp_random(0x1e);
            e_spawn_actor(0x3c, (int16_t)(player_x + rx), (int16_t)(player_y + ry), 0, 9);
            PL_B(R_23) = 1; B(6) = 1;
        }
        B(0x1a9)++;
        PL_W(0x24) = 0xffff;
        if (B(0x1a9) < 0x64) return;
        g_fade_out();
        lose_life();
        health = 0x64;
        g_icon(lives > 0 ? 0x1d : 0x1e, 0x127, 0x94, 0);
        W(0x1a6) = 1; PL_B(R_11) = 0; player_y -= 0x16; B(0x1a8) = 2;
        return;
    }
    if (ph != 2) return;
    PL_W(0x24) = 0xffff; PL_B(R_23) = 1;
    player_x = I(0xf73b); player_y = I(0xf73d);
    cam_x = (int16_t)(player_x - 0x90); cam_y = (int16_t)(player_y - 0x34);
    m_camera();
    B(0x1a9) = 0;
    demo_death();
    B(0x1a8) = 1; PL_W(R_0B) = 0x12; player_state = 0x11;
    m_level_intro();
}

/* s0000_154e: player state 13h: killed and dropping to the floor (animation DS:0168), fade,
 * respawn. */
void m_state_die_drop(void)
{
    uint8_t ph = B(0x17e);
    if (ph == 1) {
        PL_B(R_11) = 0;
        if (W(0x17c) > 0x0a && PL_W(R_13) % 3 != 0) return;
        PL_W(R_0B) = B(0x167 + W(0x17c));
        if (W(0x17c) > 0x0b) PL_W(0x24) = 0xffff;
        W(0x17c)++;
        if (W(0x17c) <= 0x14) return;
        if (!e_solid_at((uint16_t)(player_x + 0x12), (uint16_t)(player_y + 0x23))) { player_y++; return; }
        g_fade_out();
        lose_life();
        health = 0x64; PL_B(R_23) = 1;
        g_icon(lives > 0 ? 0x1d : 0x1e, 0x127, 0x94, 0);
        W(0x17c) = 1; PL_B(R_11) = 0; player_y -= 5; B(0x17e) = 2;
        m_frame();
        return;
    }
    if (ph != 2) return;
    respawn_pos();
    demo_death();
    m_level_intro();
    B(0x17e) = 1; player_state = 0x11;
}

/* s0000_1680: player state 14h: killed, jumping off the bottom of the screen (animation DS:0180),
 * fade, respawn. */
void m_state_die_fall(void)
{
    uint8_t ph = B(0x196);
    if (ph == 1) {
        PL_B(R_11) = 0; PL_W(0x24) = 0xffff;
        if (PL_W(R_13) % 3 != 0) return;
        PL_W(R_0B) = B(0x17f + W(0x194));
        W(0x194)++;
        if (W(0x194) > 6) {
            lose_life();
            W(0x194) = 1; PL_B(R_11) = 0; W(0x19a) = (uint16_t)player_y; B(0x196) = 2; W(0x198) = 0;
        }
        return;
    }
    if (ph == 2) {
        PL_W(0x24) = 0xffff;
        if (W(0x198) < 5) player_y -= (int16_t)W(0x198);
        else player_y += (int16_t)(W(0x198) - 5);
        W(0x198)++;
        if ((int16_t)(cam_y + 0x90) < player_y) {
            g_fade_out();
            B(0x196) = 3; health = 0x64;
            g_icon(lives > 0 ? 0x1d : 0x1e, 0x127, 0x94, 0);
        }
        return;
    }
    if (ph != 3) return;
    PL_B(R_23) = 1;
    respawn_pos();
    demo_death();
    m_frame();
    m_level_intro();
    B(0x196) = 1; player_state = 0x11;
}

/* s0000_230d: per-tick player update: weapon check, falling, invulnerability sparkle, conveyors,
 * death trigger, camera, the state machine, and weapon fire. */
void m_player_tick(void)
{
    B(0x18f7) = 0;
    m_check_weapon();
    if (B(6) == 0) PL_B(R_23) = 0;
    if (!e_solid_at((uint16_t)(player_x + 0x10), (uint16_t)(player_y + 0x25)) &&
        (player_state == 0 || player_state == 0x0c || player_state == 0x10)) player_state = 7;
    if (invuln > 0 && dying == 0) {
        invuln--;
        int16_t rx = (int16_t)tp_random(0x20), ry = (int16_t)tp_random(0x24);
        e_spawn_actor(0x28, (int16_t)(player_x + rx), (int16_t)(player_y + ry), 0, 0);
    }
    m_conveyors();
    m_check_dying();
    m_camera();
    if (fuel_ == 1) W(0x18ec) = 0x1ef;
    PL_W(0x2c) = in_up ? 0x64 : 0;
    PL_B(R_11) = 0;
    PL_W(0x24) = weapon == 1 ? 0 : 0xffff;
    if (e_player_touches(0x29) && in_up) PL_W(0x24) = 0xffff;
    int dc = decaf_active();               /* Decaf Mode: its own walking and falling */
    if (dc) decaf_before();
    switch (player_state) {
    case 0x00: m_state_stand(); break;
    case 0x0a: if (dc) decaf_walk(-1, 0x146, 1, in_left); else m_state_walk_left(); break;
    case 0x0b: if (dc) decaf_walk(1, 0x144, 0, in_right); else m_state_walk_right(); break;
    case 0x07: if (dc) decaf_fall(); else m_state_fall(); break;
    case 0x0f: if (dc) decaf_jet_pre(); m_state_jet(); break;
    case 0x0c: m_state_duck(); break;
    case 0x12: m_state_die_blast(); break;
    case 0x13: m_state_die_drop(); break;
    case 0x14: m_state_die_fall(); break;
    case 0x10: m_state_fidget(); break;
    case 0x11: m_state_respawn(); break;
    case 0x15: m_state_shop(); break;
    case 0x16: m_state_lift(); break;
    }
    if (dc) {
        decaf_after();
        if (decaf_walk_now()) {            /* the first step of a walk, in the frame it starts */
            decaf_before();
            if (player_state == 0x0b) decaf_walk(1, 0x144, 0, in_right); else decaf_walk(-1, 0x146, 1, in_left);
            decaf_after();
        }
        else if (decaf_fall_now()) {       /* the fall after the jetpack, in the frame it is let go */
            player_state = 7;
            decaf_before();
            decaf_fall();
            decaf_after();
        }
    }
    if (health <= 0 && dying == 0) dying = 3;
    PL_W(0x2a) = in_fire ? 0x0a : 0;
    if (in_fire && !(player_state >= 0x10 && player_state <= 0x15) &&
        !(e_player_touches(0x23) && B(ACT(touched_actor) + 0x0d) == 1) &&
        !(weapon == 1 && player_state == 7)) {
        switch (weapon) {
        case 1: if (fuel_ > 0) m_fire_flame(); break;
        case 2:
            if (ammo2 > 0 && B(0x1d5) == 0) {
                m_fire_w2(); B(0x1d5) = 2;
                if (B(0x1d2) > 0) B(0x1d2)--; else { ammo2--; B(0x1d2) = 0x0a; }
            } else if (B(0x1d5) > 0) B(0x1d5)--;
            break;
        case 3:
            if (ammo3 > 0 && in_fire != B(0x1d6)) {
                m_fire_w3();
                if (B(0x1d3) > 0) B(0x1d3)--; else { ammo3--; B(0x1d3) = 5; }
            }
            break;
        case 4:
            if (ammo4 > 0 && in_fire != B(0x1d6)) {
                m_fire_w4();
                if (B(0x1d4) > 0) B(0x1d4)--; else { ammo4--; B(0x1d4) = 5; }
            }
            break;
        case 5: if (ammo5 > 0 && in_fire != B(0x1d6)) { m_fire_w5(); ammo5--; } break;
        case 6: if (ammo6 > 0 && in_fire != B(0x1d6)) { m_fire_w6(); ammo6--; } break;
        }
    }
    B(0x1d6) = in_fire;
    if (!in_down) PL_W(0x26) = 0;
    B(0x98ab) = 0;
}

/* not yet ported: s0000_2e00 (level intro / mission banner) and s0000_3e7a (render + wait) */
void m_frame_render(void);
void m_frame(void) { m_frame_render(); }

#include "tpreal.h"
#define svga_mode B(0xf721)

/* Str(v) left-padded with '0' to at least `width` characters, as a Pascal string at SCRATCH(off) */
static uint32_t str_pad(int32_t v, int width, uint16_t off)
{
    char buf[24]; int n = snprintf(buf, sizeof buf, "%ld", (long)v);
    char out[40]; int pad = width > n ? width - n : 0;
    memset(out, '0', (size_t)pad); memcpy(out + pad, buf, (size_t)n);
    uint8_t *d = FP(SCRATCH(off)); d[0] = (uint8_t)(pad + n); memcpy(d + 1, out, (size_t)(pad + n));
    return SCRATCH(off);
}

/* draw a HUD string on the first page, and on the second one too on SVGA (double-buffered) */
static void hud_text2(uint8_t first, uint16_t x, uint16_t y, uint32_t s)
{
    g_vga_bank(first); g_text(x, y, s, 0);
    if (svga_mode != 2) { g_vga_bank((uint8_t)(first ^ 1)); g_text(x, y, s, 0); }
}

/* s0000_0069: remaining-captives counter (2 digits) */
void m_hud_captives(void) { hud_text2(0, 0x87, 0xa6, str_pad(W(0x9896), 2, 0)); }
/* s0000_00f6: "mission.zone" */
void m_hud_zone(void)
{
    char buf[16]; int n = snprintf(buf, sizeof buf, "%u.%u", B(0xf72b), B(0xf72c));
    uint8_t *d = FP(SCRATCH(0)); d[0] = (uint8_t)n; memcpy(d + 1, buf, (size_t)n);
    hud_text2(0, 0x102, 0xb4, SCRATCH(0));
}
/* s0000_019b: score (7 digits) */
void m_hud_score(void) { hud_text2(0, 0x93, 0xb5, str_pad(L(0x98a6), 7, 0)); }
/* s0000_0229: credits (4 digits); page 1 first */
void m_hud_credits(void) { hud_text2(1, 0xc9, 0xa6, str_pad(credits, 4, 0)); }

/* trunc(Round(v / 100 * k)) with Turbo Pascal Real arithmetic (k given as a Real constant) */
static uint8_t real_scale(int32_t v, tpreal k)
{
    tpreal r = tp_real_mul(tp_real_div(tp_real_from_long(v), tp_real_const(0x87, 0, 0x4800)), k);
    return (uint8_t)tp_real_to_long(r, 1, NULL);
}

/* s0000_02bc: HUD bars: weapon fuel/ammo, health and lives (redrawn when changed or `force`),
 * every 10th frame the counters too. */
void m_hud(uint8_t force)
{
    if (weapon == 1) {
        B(0x18f4) = real_scale(fuel_, tp_real_const(0x86, 0, 0x0400));     /* fuel * 33 / 100 */
        if (B(0x18f4) > 0x21) B(0x18f4) = 0x21;
        if (fuel_ == 0) g_vfill(0x73, 0x95, 0x11e, 0x9c, 0);
        if (B(0x18f4) != W(0x11c) || force) {
            g_vfill(0x73, 0x95, 0x11e, 0x9c, 0);
            if (fuel_ > 0) {
                uint16_t n = B(0x18f4);
                for (W(0x18f0) = 0; ; W(0x18f0)++) {
                    uint16_t i = W(0x18f0);
                    g_vfill((uint16_t)(0x73 + i * 5), 0x95, (uint16_t)(0x78 + i * 5), 0x9c, (uint8_t)(0x0f - i / 7));
                    if (i == n) break;
                }
            }
            W(0x11c) = B(0x18f4);
        }
    } else if (weapon >= 2 && weapon <= 6) {
        static const uint16_t am[7] = { 0, 0, 0x98a1, 0x98a0, 0x98a2, 0x98a3, 0x989f };
        B(0x18f4) = B(am[weapon]);
        if (B(0x18f4) > 0x11) B(0x18f4) = 0x11;
        if (B(0x18f4) != W(0x11c) || force) {
            g_vfill(0x73, 0x95, 0x11e, 0x9c, 0);
            if (B(0x18f4) > 0) {
                uint16_t n = (uint8_t)(B(0x18f4) - 1);
                for (W(0x18f0) = 0; ; W(0x18f0)++) {
                    uint16_t i = W(0x18f0);
                    g_vfill((uint16_t)(0x73 + i * 10), 0x95, (uint16_t)(0x78 + i * 10), 0x9c, (uint8_t)(0x0f - i / 7));
                    if (i == n) break;
                }
            }
            W(0x11c) = B(0x18f4);
        }
    }
    if (health < 0) health = 0;
    if (lives > W(0x120)) health = 0x64;
    B(0x18f4) = real_scale(health, tp_real_const(0x86, 0, 0x2000));      /* health * 40 / 100 */
    if (B(0x18f4) != W(0x11e) || lives != W(0x120) || force) {
        g_icon(lives > 0 ? 0x1d : 0x1e, 0x129, 0x94, 0);
        g_vfill(0x127, 0x94, 0x13c, (uint16_t)(0x28 - B(0x18f4) + 0x94), 0);
        if (lives > 5) g_icon(9, 0x12a, 0x9a, 1);
        else if (lives > 0) g_icon((uint16_t)(0x0e - lives), 0x12a, 0x9a, 1);
        else g_icon(0x0e, 0x128, 0x93, 1);
        W(0x11e) = B(0x18f4); W(0x120) = lives;
    }
    if (PL_W(R_13) % 10 == 0) { m_hud_captives(); m_hud_score(); m_hud_credits(); m_hud_zone(); }
    if (force) g_icon(weapon, 3, 0x93, 0);
}

/* move characters of the pending message DS:98BA into the current line DS:1BFA up to a '^' */
static void msg_next_line(void)
{
    while (msg_len > 0 && B(0x98bb) != '^') {
        uint8_t n = B(0x1bfa);
        if (n < 0x28) { B(0x1bfb + n) = B(0x98bb); B(0x1bfa) = (uint8_t)(n + 1); }
        memmove(LP(DSEG, 0x98bb), LP(DSEG, 0x98bc), (size_t)msg_len - 1); msg_len--;
    }
    if (B(0x98bb) == '^') { memmove(LP(DSEG, 0x98bb), LP(DSEG, 0x98bc), (size_t)(msg_len ? msg_len - 1 : 0)); if (msg_len) msg_len--; }
}

static void msg_show_line(void)
{
    if (svga_mode != 2) { g_vga_bank(0); e_show_msg(((uint32_t)DSEG << 16) | 0x1bfa); }
    g_vga_bank(1); e_show_msg(((uint32_t)DSEG << 16) | 0x1bfa);
}

/* s0000_05ca: radio message: the face icon opens its mouth, the message DS:98BA is shown line by
 * line ('^' separates lines) with a talking animation, then the face closes. */
void m_hud_message(void)
{
    if (bgdelay > 0) { B(0x134) = 1; return; }
    uint8_t st = B(0x552);
    if (st == 0) {
        B(0x1bfa) = 0;
        msg_next_line();
        B(0x552) = 2;
    } else if (st == 2) {
        g_icon((uint16_t)(B(0x135) % 2 + 0x10), 2, 0x92, 0);
        B(0x135)++; B(0x133) = 0x15;
        if (B(0x135) > 0x0a) { B(0x552) = 3; B(0x135) = 0; B(0x134) = 1; }
    } else if (st == 3) {
        if (PL_W(R_13) % 2 != 0) return;
        if (B(0x134)) { g_icon(0x0f, 2, 0x92, 0); B(0x134) = 0; msg_show_line(); }
        uint16_t r = tp_random(0x32);
        if (r == 1) g_icon(0x14, 0x1e, 0xa3, 1);
        else if (r == 2) g_icon(0x18, 0x1e, 0xa3, 1);
        else if (r == 3) g_icon(0x19, 0x1e, 0xa3, 1);
        else if (r == 4) g_icon(0x1a, 0x1e, 0xa3, 1);
        else if (r == 5) {
            uint16_t ic = (uint16_t)(tp_random(2) + 0x1b);
            uint16_t y = (uint16_t)(tp_random(0x19) + 0x92);
            g_icon(ic, 2, y, 1); B(0x134) = 1;
        } else g_icon((uint16_t)(tp_random(3) + 0x15), 0x1e, 0xa3, 1);
        B(0x135)++;
        if (B(0x135) > B(0x1bfa)) {
            B(0x135) = 0; B(0x1bfa) = 0;
            msg_next_line();
            if (B(0x1bfa) == 0) B(0x552) = 4;
            else msg_show_line();
        }
    } else if (st == 4) {
        g_icon((uint16_t)(B(0x135) % 2 + 0x10), 2, 0x92, 0);
        B(0x135)++;
        if (B(0x135) > 0x0a) { B(0x552) = 5; B(0x135) = 0; }
    } else if (st == 5) {
        g_icon(weapon, 3, 0x93, 0);
        msg_len = 0; B(0x552) = 0;
    }
}

/* s0000_08e3: captive radar (toggled with R when captives remain): plots every captive
 * (types 1Bh, 1Ch, 4Bh; slots listed at DS:9816 + 6i) relative to the player, scaled by DS:0008,
 * as a dot in the 74x40 panel at VRAM D229h. */
void m_radar(void)
{
    g_icon(0x21, 3, 0x93, 1);
    for (int i = 1; i <= 0x14; i++) {
        uint16_t e = (uint16_t)(0x9812 + i * 6);
        uint16_t t = ACT(W(e + 4));
        uint8_t ty = B(t);
        if (ty == 0x1b || ty == 0x1c || ty == 0x4b) { W(e) = W(t + R_X); W(e + 2) = W(t + R_Y); }
        else W(e) = 0;
    }
    g_vga_bank(0);
    for (W(0x18f0) = 1; ; W(0x18f0)++) {
        uint16_t e = (uint16_t)(0x9812 + W(0x18f0) * 6);
        if (W(e) != 0) {
            int32_t sc = W(0x0008);
            int32_t dx = ((int32_t)W(e) - player_x) / sc, dy = ((int32_t)W(e + 2) - player_y) / sc;
            if (dx > -0x25 && dx < 0x25 && dy > -0x14 && dy < 0x14)
                *LP(0xa000, (uint16_t)(0xd229 + dy * 320 + dx)) = 0x80;
        }
        if (W(0x18f0) == 0x14) break;
    }
}

/* --- keyboard handling while the game waits for a key (s14b1_014e / s14b1_012a) --- */
void (*m_kb_bios_hook)(int on);
/* s14b1_014e: give INT 9 back to the BIOS (so ReadKey works) */
static void kb_bios_on(void) { if (m_kb_bios_hook) m_kb_bios_hook(1); }
/* s14b1_012a: s14b1_00d1 (clear the key table, flush the BIOS buffer, clear lock/shift bits at
 * 0040:0017, keys_held = 0) and reinstall the game's keyboard handler */
static void kb_bios_off(void)
{
    memset(LP(DSEG, 0xf832), 0, 0x80);
    while (tp_keypressed()) tp_readkey();
    *LP(0, 0x417) &= 0xf0; *LP(0, 0x417) &= 0xf8;   /* BIOS shift/lock flags */
    B(0xf934) = 0;
    if (m_kb_bios_hook) m_kb_bios_hook(0);
}
void (*m_joy_calibrate_hook)(void);      /* s104b_0000 */

#define keysnap(k) B(0xac62 + (k))
#define keys_held  B(0xf934)

/* centred notice box used by the in-game keys */
static void notice(uint16_t x, uint16_t y, const char *text)
{
    g_vga_bank(0); g_icon(7, 0x0f, 0x41, 1);
    g_vga_bank(0); g_vga_page(0);
    uint8_t *d = FP(SCRATCH(0)); size_t n = strlen(text); d[0] = (uint8_t)n; memcpy(d + 1, text, n);
    g_text(x, y, SCRATCH(0), 1);
}

/* Y/N/Esc prompt; returns the upper-cased answer */
static uint8_t ask_yn(void)
{
    B(0x054c) = 1;
    kb_bios_on();
    uint8_t c;
    do { c = (uint8_t)toupper(tp_readkey()); B(0x1c25) = c; } while (c != 0x1b && c != 'N' && c != 'Y');
    return c;
}
/* Fix (m_fix_prompts, on in both modes of the player build; off in the differential tests): the key that opened a Y/N prompt (Esc, F10) stays down in the
 * key snapshot, because the timer does not poll the keys while the prompt is up and the ticks
 * it counts meanwhile let the next frame skip its wait (and with it the poll): answering N
 * reopened the prompt at once, for ever.  The original does the same (s0000_42c1 / s14b1_012a /
 * s0463_bccd); the fix takes the snapshot the next poll would have taken. */
int m_fix_prompts;
static void ask_done(void)
{
    kb_bios_off(); B(0x054c) = 0;
    if (m_fix_prompts) memmove(LP(DSEG, 0xac62), LP(DSEG, 0xf832), 0x100);
}

static void weapon_icon(void) { g_icon(weapon, 3, 0x93, 0); bgdelay = 6; }

void m_help(void); void m_save_menu(void); void m_ingame_options(void);

/* s0000_37b2: in-game keys: F1 help, F2 save/load, PgUp/PgDn (or Up/Down + look key) look
 * up/down (DS:0002, +-20 px), F10 restart level, Ctrl+Alt+RShift+F12 debug coordinates, B+I+G
 * cheat (only with the SHWR parameter), 1-7 weapon select, T turbo, J joystick calibration,
 * R captive radar, M music, Space / weapon key: next weapon with ammo. */
void m_keys(void)
{
    uint8_t up = 0, down = 0;
    if (keysnap(0x3b)) m_help();
    if (keysnap(0x3c)) m_save_menu();
    if ((m_options_request || keysnap(0x3d)) && m_options_hook) m_ingame_options();   /* Enhanced */
    qs_service(ra_predicting());                                                    /* Enhanced */
    m_options_request = 0;
    if (keysnap(0x49)) up = 1;
    if (in_up && B(0xac61)) up = 1;
    if (keysnap(0x51)) down = 1;
    if (in_down && B(0xac61)) down = 1;
    if (up && cam_ylimit > -0x14 && (int16_t)(cam_y + cam_ylimit - 5) > 0) cam_ylimit -= 5;
    if (down && cam_ylimit < 0x14) cam_ylimit += 5;
    if (!up && !down) { if (cam_ylimit > 0) cam_ylimit -= 5; else if (cam_ylimit < 0) cam_ylimit += 5; }
    if (keysnap(0x44)) {
        notice(0x3c, 0x53, "Restart this level (Y/N)?");
        if (ask_yn() == 'Y') { sb_off(); tp_halt(0x6f); }
        ask_done();
    }
    if (keysnap(0x1d) && keysnap(0x38) && keysnap(0x36) && keysnap(0x58) && keys_held == 4) {
        B(5) = B(5) == 0;
        while (keys_held != 0) tp_idle();
    }
    if (keysnap(0x30) && keysnap(0x17) && keysnap(0x22) && keys_held == 3 && tp_has_param("SHWR")) {
        fuel_ = 0x64; health = 0x64; L(0x98a6) = 0;
    }
    if (keysnap(2)) { weapon = 1; weapon_icon(); }
    if (keysnap(3) && ammo2 > 0) { weapon = 2; weapon_icon(); }
    if (keysnap(4) && ammo3 > 0) { weapon = 3; weapon_icon(); }
    if (keysnap(5) && ammo4 > 0) { weapon = 4; weapon_icon(); }
    if (keysnap(6) && ammo5 > 0) { weapon = 5; weapon_icon(); }
    if (keysnap(7) && ammo6 > 0) { weapon = 6; weapon_icon(); }
    if (keysnap(0x14)) {
        B(0xf74b) = B(0xf74b) == 0;
        notice(0x4b, 0x53, B(0xf74b) ? "Turbo play now ON" : "Turbo play now OFF");
        tp_delay(1000);
        while (keysnap(0x14)) tp_idle();
    }
    if (keysnap(0x24) && B(0xf719) == 1) {
        g_vga_bank(0); g_icon(7, 0x0f, 0x41, 1); g_vga_bank(0); g_vga_page(0);
        static const char *l1 = "Center your joystick", *l2 = "and then press <ENTER>.";
        uint8_t *d = FP(SCRATCH(0)); d[0] = (uint8_t)strlen(l1); memcpy(d + 1, l1, d[0]); g_text(0x41, 0x4e, SCRATCH(0), 1);
        d[0] = (uint8_t)strlen(l2); memcpy(d + 1, l2, d[0]); g_text(0x41, 0x5a, SCRATCH(0), 1);
        while (*FP(DW(0xad66)) != 0) tp_idle();
        while (*FP(DW(0xad62)) != 0x1c) tp_idle();
        if (m_joy_calibrate_hook) m_joy_calibrate_hook();
    }
    if (keysnap(0x13) && W(0x9896) > 0 && bgdelay == 0) {
        B(0xf74c) = B(0xf74c) == 0;
        bgdelay = 5;
        if (B(0xf74c) == 0) g_icon(weapon, 3, 0x93, 0); else g_icon(0x21, 3, 0x93, 1);
    }
    if (keysnap(0x32) && B(0xf718) == 2) {
        if (B(0xf71b) == 1 && B(0xf718) >= 2 && B(0xf718) <= 3) {
            B(0xf71b) = 0; snd_mute(0, 0); snd_mute(1, 0);
        } else {
            B(0xf71b) = 1; snd_mute(0, 1); snd_mute(1, 1);
        }
        notice(0x5f, 0x53, B(0xf71b) == 0 ? "Music is now ON" : "Music is now OFF");
        tp_delay(1000);
        while (keysnap(0x32)) tp_idle();
    }
    if ((keysnap(0x39) || B(0xac60)) && bgdelay == 0) {
        B(0x185c) = 0;
        while (!B(0x185c)) {
            if (weapon < 6) weapon++; else weapon = 1;
            switch (weapon) {
            case 1: B(0x185c) = 1; break;
            case 2: if (ammo2 > 0) B(0x185c) = 1; break;
            case 3: if (ammo3 > 0) B(0x185c) = 1; break;
            case 4: if (ammo4 > 0) B(0x185c) = 1; break;
            case 5: if (ammo5 > 0) B(0x185c) = 1; break;
            case 6: if (ammo6 > 0) B(0x185c) = 1; break;
            }
        }
        weapon_icon();
    }
}

/* s0000_3cd9: clear one 20x20-pixel cell column pattern: 16 x 10 cells of the grid at (x0, y0) */
static void wipe_cell(uint16_t x0, uint16_t y0)
{
    for (uint16_t i = 0; i <= 0x0f; i++)
        for (uint16_t j = 0; j <= 9; j++)
            *LP(0xa000, (uint16_t)((uint16_t)((uint16_t)(j * 0x14 + y0) * 0x140) + i * 0x14 + x0)) = 0;
}

/* s0000_3d22: screen wipe: 440 steps through the offset table DS:01DA, fading the music */
void m_wipe(void)
{
    g_vga_bank(0); g_vga_page(0);
    for (uint16_t k = 1; ; k++) {
        uint16_t v = W(0x1d8 + k * 2);
        wipe_cell((uint16_t)(v % 0x140), (uint16_t)(v / 0x140));
        if (B(0xf610) > 0) B(0xf610)--;
        tp_delay(2);
        if (k == 0x1b8) break;
    }
}

/* s0000_3e0f: level finished: next zone (after zone 5: the mission is complete, exit 7Bh),
 * wipe, save, exit 98h (CARNAGE runs the next zone). */
void m_level_done(void)
{
    B(0xf72c)++;                                   /* s0000_3d8d */
    if (B(0xf72c) == 6) { m_wipe(); sb_off(); music_stop(); m_exit(0x7b); }
    m_wipe();
    sb_off(); music_stop();
    m_save_cfg();
    m_exit(0x98);
}

/* s0000_3e7a: one rendered frame: page flip, level clock, in-game keys, draw all layers, boss
 * health bar (zone 5), present, optional debug coordinates and radar, wait for the second timer
 * tick (27 Hz), HUD updates. */
void (*m_frame_sync_hook)(void);   /* instrumentation: just before the tick counter reset */
/* Enhanced frame interpolation (interp.c): 0 = about to draw, 1 = drawn and presented, waiting
 * for the tick; 2 = wait over */
void (*m_interp_hook)(int phase);

/* the scene part of s0000_3e7a: map layers, actors, player, shots, front layer and actors, boss
 * health bar (zone 5) into screen_buf0 */
int m_scene_no_boss_bar;    /* Enhanced wide views draw the bar themselves (m_boss_bar_end) */
int m_in_session;           /* the 27 Hz play loop is running (for the Enhanced views) */

/* the boss health bar's last x (it spans view x 5..end, y 5..8, colour 0Fh - x / 16), or 0 */
int m_boss_bar_end(void)
{
    if (B(0xf72c) != 5) return 0;
    for (int i = 1; i <= 0x6e; i++) {
        uint16_t t = ACT(i); uint8_t ty = B(t);
        if (ty == 0x3a || ty == 0x3d || ty == 0x46 || ty == 0x48) return SB(t + 0x12) > 0 ? SB(t + 0x12) + 5 : 0;
    }
    return 0;
}

void m_draw_scene(void)
{
    g_draw_layer(0xf2ea, 0);
    e_draw_actors();
    m_draw_player();
    e_draw_shots();
    g_draw_layer(0xf2f4, 1);
    e_draw_front();
    if (B(0xf72c) == 5 && !m_scene_no_boss_bar) {
        for (W(0x18f0) = 1; ; W(0x18f0)++) {
            uint16_t t = ACT(W(0x18f0));
            uint8_t ty = B(t);
            if (ty == 0x3a || ty == 0x3d || ty == 0x46 || ty == 0x48) {
                fuel_ = 0x64;
                if (SB(t + 0x12) > 0) {
                    uint16_t end = (uint16_t)(SB(t + 0x12) + 5);
                    if (end >= 5)
                        for (W(0x18de) = 5; ; W(0x18de)++) {
                            uint16_t x = W(0x18de);
                            g_rect(screen_buf0, x, 5, x, 8, 0x198, (uint8_t)(0x0f - (x >> 4)));
                            if (x == end) break;
                        }
                }
                break;
            }
            if (W(0x18f0) == 0x6e) break;
        }
    }
}

void m_frame_render(void)
{
    W(0x054a)++;
    if (B(0xf74b) == 0) {
        if (W(0x054a) % 2 == 0) { g_vga_bank(0); g_vga_page(1); }
        else { g_vga_bank(1); g_vga_page(0); }
    }
    if (W(0x054a) % 0x1e == 0 && L(0x9890) > 0) L(0x9890)--;
    if (lvl_done) m_level_done();
    m_keys();
    if (m_interp_hook) m_interp_hook(0);
    m_draw_scene();
    g_present();
    if (B(5)) {
        char buf[32]; int n = snprintf(buf, sizeof buf, "%ld,%ld", (long)(cam_x / 16), (long)(cam_y / 16));
        uint8_t *d = FP(SCRATCH(0)); d[0] = (uint8_t)n; memcpy(d + 1, buf, (size_t)n);
        g_text(0x14, 0, SCRATCH(0), 0);
    }
    if (B(0xf74c) && W(0x9896) > 0 && PL_W(R_13) % 10 == 0 && bgdelay == 0 && B(0x552) == 0 && msg_len == 0)
        m_radar();
    if (m_interp_hook) m_interp_hook(1);
    while (W(0x0ec4) < 2) tp_idle();
    if (m_interp_hook) m_interp_hook(2);
    if (m_frame_sync_hook) m_frame_sync_hook();
    W(0x0ec4) = 0;
    if (W(0x054a) % 5 == 0) m_hud(0);
    e_msg_line_tick();
    if (B(0x552) > 0 || msg_len != 0) m_hud_message();
}


static uint32_t pstr_tmp(uint16_t off, const char *a, const uint8_t *pas)
{
    uint8_t *d = FP(SCRATCH(off)); size_t n = strlen(a); memcpy(d + 1, a, n);
    if (pas) { memcpy(d + 1 + n, pas + 1, pas[0]); n += pas[0]; }
    d[0] = (uint8_t)n; return SCRATCH(off);
}

static int any_go_key(void)
{
    return in_fire || in_thrust || keysnap(0x1c) || keysnap(0x1d) || keysnap(0x39);
}

/* Enhanced, a controller in use (the platform keeps these): button hints instead of keys, and
 * the pad's Y as F2 on the "<F2> Save" screen */
int m_pad_active, m_prelevel_wait, m_pad_save;

/* "<F2> Save" / "Ready" blink: 500 ticks of 1 ms each unless a start key is held; F2 opens
 * save/load.  Returns 1 when the player is ready. */
static int ready_wait(void)
{
    for (W(0x36a6) = 1; ; W(0x36a6)++) {
        if (keysnap(0x3c) || m_pad_save) { m_pad_save = 0; m_prelevel_wait = 0; m_save_menu(); return 1; }
        if (!any_go_key()) tp_delay(1);
        if (W(0x36a6) == 0x1f4) return 0;
    }
}

/* the map palette with the radar colours (entries 223..254 black, 223..230 green ramp) when
 * captives remain, made current */
static void map_palette(void)
{
    if (W(0x9896) > 0) {
        memset(LP(DSEG, 0x3641), 0, 0x60);
        for (W(0x36a4) = 0; ; W(0x36a4)++) {
            B(0x33a4 + 0x29d + W(0x36a4) * 3 + 1) = (uint8_t)(W(0x36a4) * 2);
            if (W(0x36a4) == 7) break;
        }
    }
    memmove(LP(DSEG, 0xbd96), LP(DSEG, 0x33a4), 0x300);
    memmove(LP(DSEG, 0xc096), LP(DSEG, 0x33a4), 0x300);
    g_dac_write(0, 0x300, LP(DSEG, 0x33a4));
}

/* s0000_2e00: (re)start of a level or respawn: mission picture with "ZONE n" (not the first
 * time: s10c7_0128 already showed it), "<F2> Save" / "Ready" until a start key, then the map
 * palette, clean HUD, difficulty and shop prices. */
void m_level_intro(void)
{
    B(0xf2d6) = 0;
    if (B(0x1d8) > 0) {
        g_screen(0);
        g_vga_bank(0); g_vga_page(0);
        if (!demo_play) {
            uint32_t nm = pstr_tmp(0x200, "mission", LP(DSEG, 0xb9aa));
            uint8_t *d = FP(nm); memcpy(d + 1 + d[0], ".pcx", 4); d[0] = (uint8_t)(d[0] + 4);
            g_load_pcx(nm);
        }
        else memset(LP(0xa000, 0), 0, 0xfa00);
        g_screen(1);
        static const uint8_t blues[6] = { 0, 0, 0x1e, 0, 0, 0x32 };
        g_dac_write(0xfd, 6, blues);
        if (!demo_play) {
            if (B(0xb994) == 1 && B(0xb995) == '5') g_bigtext(0x74, 0x96, pstr_tmp(0x200, "BOSS ZONE", NULL));
            else g_bigtext(0x7e, 0x96, pstr_tmp(0x200, "ZONE ", LP(DSEG, 0xb994)));
        }
    } else B(0x1d8)++;
    g_vga_bank(0); memset(LP(0xa000, 0xe100), 0, 0x17c0);
    g_vga_bank(1); memset(LP(0xa000, 0xe100), 0, 0x17c0);
    g_vga_bank(0);
    B(0xf610) = 0xff;
    if (!demo_play) {
        m_prelevel_wait = 1; m_pad_save = 0;
        for (;;) {
            g_vga_bank(0); g_vga_page(0);
            if (m_pad_active) {                   /* (the same width: no leftovers when it changes) */
                memset(LP(0xa000, 0xa7 * 320), 0, 320 * 13);
                g_bigtext(0x7a, 0xa7, pstr_tmp(0x200, "<Y> Save", NULL));
            }
            else g_bigtext(0x76, 0xa7, pstr_tmp(0x200, "<F2> Save", NULL));
            g_bigtext(0x80, 0xb4, pstr_tmp(0x200, "Ready", NULL));
            if (ready_wait()) break;
            g_vga_bank(0); g_vga_page(0);
            memset(LP(0xa000, 0xd0c0), 0, 0xf00);
            if (ready_wait()) break;
            if (any_go_key()) break;
        }
        m_prelevel_wait = 0;
        B(6) = 0; health = 0x64; dying = 0;
    }
    g_screen(0);
    map_palette();
    g_vga_bank(0); memset(LP(0xa000, 0), 0, 0xfa00);
    g_vga_bank(1); memset(LP(0xa000, 0), 0, 0xfa00);
    g_vga_bank(0); g_vga_page(0); memset(LP(0xa000, 0), 0, 0xfa00);
    g_icon(0, 0, 0x90, 0);
    g_icon(1, 3, 0x93, 1);
    g_icon(0x1d, 0x128, 0x94, 1);
    m_hud(1);
    g_screen(1);
    B(0xf2d6) = 1;
    health = 0x64; fuel_ = 0x64; in_fire = 0;
    B(0x055c) = demo_play ? 0 : B(0xf741);
    if (tp_argc > 1 && (!strcmp(tp_argv[1], "*DEMOSAVE*") || !strcmp(tp_argv[1], "*DEMOMODE*"))) B(0x054c) = 1;
    static const uint8_t prices[3][7] = { { 5, 5, 5, 10, 5, 10, 10 }, { 5, 10, 10, 15, 10, 15, 15 }, { 5, 15, 15, 20, 15, 20, 20 } };
    int pi = B(0xf741) == 0xce ? 0 : B(0xf741) == 0 ? 1 : B(0xf741) == 0x32 ? 2 : -1;
    if (pi >= 0) memcpy(LP(DSEG, 0x1c26), prices[pi], 7);
}

#include "vf.h"
static void set_bank(const char *b)
{
    size_t n = strlen(b); B(0xf9de) = (uint8_t)n; memcpy(LP(DSEG, 0xf9df), b, n);
}

/* s0000_3253: tiles "mission<m>.chr" into screen_buf1 */
static void load_tiles(void)
{
    uint32_t nm = pstr_tmp(0x200, "mission", LP(DSEG, 0xb9aa));
    uint8_t *d = FP(nm); memcpy(d + 1 + d[0], ".chr", 4); d[0] = (uint8_t)(d[0] + 4);
    g_load_tiles(nm);
    DW(0x3c46) = screen_buf1;
}

/* s0000_32a8: set up a level: clear actors/shots, player stats from HARRY.CFG, tiles, then the
 * map "m<m>z<z>.gmf" from MAPS.-0 (start position, palette, tile flags, palette-cycling ranges,
 * actors, background and foreground layers), spawn the flame nozzle helper (type 6) and list
 * the captives for the radar. */
void m_load_map(void)
{
    B(0xf2d6) = 0;
    for (int i = 1; i <= 0x6e; i++) B(ACT(i)) = 0;
    for (int i = 1; i <= 0x19; i++) B(SHOT(i)) = 0;
    player_x = 0xc8; player_y = 0x113; PL_W(R_0B) = 1; B(PL) = 1;
    B(0x18e6) = 0; B(0x18e7) = 0; B(0x7353) = 0; B(0x7354) = 0;
    cam_x = (int16_t)(player_x - 0x90); cam_y = (int16_t)(player_y - 0x34);
    credits = W(0xf728);
    ammo6 = B(0xf723); ammo3 = B(0xf724); ammo2 = B(0xf725); ammo4 = B(0xf726); ammo5 = B(0xf727);
    lives = B(0xf72a);
    health = 0x64;
    DW(0x98a6) = DW(0xf731);
    load_tiles();
    set_bank("maps.-0");
    {
        uint32_t nm = pstr_tmp(0x200, "", LP(DSEG, 0xb9c0));
        uint8_t *d = FP(nm); memcpy(d + 1 + d[0], ".gmf", 4); d[0] = (uint8_t)(d[0] + 4);
        vf_open(nm);
    }
    uint32_t ds = (uint32_t)DSEG << 16;
    vf_seek(0x16);
    vf_read(ds | 0x734f, 2); vf_read(ds | 0x7351, 2);
    player_x = (int16_t)(player_x << 4); player_y = (int16_t)(player_y << 4);
    cam_x = (int16_t)(player_x - 0x90); cam_y = (int16_t)(player_y - 0x34);
    W(0xf73b) = (uint16_t)player_x; W(0xf73d) = (uint16_t)(player_y - 5);
    vf_read(ds | 0x9890, 2);
    W(0x9890) = 0x258; W(0x9892) = 0;
    vf_read(ds | 0x0112, 1);
    vf_read(ds | 0x33a4, 0x300);
    vf_read(ds | 0x8050, 0x100);
    vf_read(ds | 0xf2cc, 0x0a);
    vf_read(SCRATCH(0), 2);
    uint16_t n = *(uint16_t *)FP(SCRATCH(0));
    vf_read(ds | 0x3c4e, (uint16_t)(n << 7));
    vf_read(ds | 0x8152, 2); vf_read(ds | 0x8154, 2);
    BGL_W = W(0x8152); BGL_H = W(0x8154); FGL_W = W(0x8152); FGL_H = W(0x8154);
    uint16_t sz = (uint16_t)(W(0x8152) * W(0x8154));
    g_alloc_para(ds | 0xf2f2, sz);
    vf_read((uint32_t)W(0xf2f2) << 16, sz);
    g_alloc_para(ds | 0xf2fc, sz);
    vf_read((uint32_t)W(0xf2fc) << 16, sz);
    DW(0x3c42) = (uint32_t)W(0xf2fc) << 16;
    vf_close();
    player_state = 0x11; fuel_ = 0x64; invuln = 0x64; W(0x9894) = 0; weapon = 1;
    e_spawn_actor(6, 0, 0, 0, 0);
    for (int i = 1; i <= 0x6e; i++) {
        uint8_t t = B(ACT(i));
        if (t == 0x1b || t == 0x1c || t == 0x4b) {
            W(0x9896)++;
            uint16_t e = (uint16_t)(0x9812 + W(0x9896) * 6);
            W(e) = W(ACT(i) + R_X); W(e + 2) = W(ACT(i) + R_Y); W(e + 4) = (uint16_t)i;
        }
    }
    set_bank("harry.-0");
}

/* ---------------- demo playback / recording ---------------- */
static FILE *demo_rec;

/* s0000_41ac: next 5-byte demo record (input bits, player x, player y) from DS:1C2E; at the end
 * of the recording fade out and leave with code 78h. */
void m_demo_play(void)
{
    in_poll();
    uint16_t i = W(0x33a0);
    uint8_t bits = B(0x1c2e + i);
    W(0x33a0)++;
    i = W(0x33a0);
    player_x = (int16_t)(B(0x1c2e + i) | B(0x1c2e + (uint16_t)(i + 1)) << 8);
    W(0x33a0) += 2; i = W(0x33a0);
    player_y = (int16_t)(B(0x1c2e + i) | B(0x1c2e + (uint16_t)(i + 1)) << 8);
    W(0x33a0) += 2;
    if (W(0x33a0) >= W(0x33a2)) { g_fade_out(); sb_off(); m_exit(0x78); }
    in_left = (bits & 1) != 0; in_right = (bits & 2) != 0; in_up = (bits & 4) != 0;
    in_down = (bits & 8) != 0; in_fire = (bits & 0x10) != 0; in_thrust = (bits & 0x20) != 0;
}

/* s0000_40f8: (*DEMOSAVE*) append this frame's input bits and player position to the demo
 * file; Esc ends the session. */
void m_demo_record(void)
{
    in_poll();
    uint8_t r[5] = { 0 };
    if (in_left) r[0] |= 1;
    if (in_right) r[0] |= 2;
    if (in_up) r[0] |= 4;
    if (in_down) r[0] |= 8;
    if (in_fire) r[0] |= 0x10;
    if (in_thrust) r[0] |= 0x20;
    r[1] = B(0x734f); r[2] = B(0x7350); r[3] = B(0x7351); r[4] = B(0x7352);
    if (demo_rec) fwrite(r, 1, 5, demo_rec);
    if (keysnap(1)) B(0x1c23) = 1;
}

/* s0000_4493 (start of s0000 main after unit init): demo file setup.  *DEMOSAVE* creates
 * "DT.<mission>"; demo playback loads it into DS:1C2E (length DS:33A2).  Both start with the
 * standard inventory (100 lives field, no ammo). */
void m_demo_setup(void)
{
    char name[32]; uint8_t n = B(0xb9aa);
    memcpy(name, "DT.", 3); memcpy(name + 3, LP(DSEG, 0xb9ab), n); name[3 + n] = 0;
    int save = tp_argc > 1 && !strcmp(tp_argv[1], "*DEMOSAVE*");
    if (save) {
        demo_rec = fs_open(name, "wb");
        W(0xf728) = 0; B(0xf722) = 0x64; B(0xf725) = 0; B(0xf726) = 0; B(0xf724) = 0; B(0xf727) = 0; B(0xf723) = 0;
    }
    if (demo_play) {
        FILE *f = fs_open(name, "rb");
        long len = 0;
        if (f) { fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET); }
        W(0x33a2) = (uint16_t)len; W(0x33a0) = 0;
        if (f) { size_t r = fread(LP(DSEG, 0x1c2e), 1, (size_t)(uint16_t)len, f); (void)r; fclose(f); }
        W(0xf728) = 0; B(0xf722) = 0x64; B(0xf725) = 0; B(0xf726) = 0; B(0xf724) = 0; B(0xf727) = 0; B(0xf723) = 0;
    }
    DW(0x1848) = 0;                          /* RandSeed := 0: demos replay deterministically */
}

/* s0000_408c: P pauses (notice box) until P or Esc is pressed and released */
void m_pause(void)
{
    g_vga_bank(0); g_vga_page(0);
    if (!keysnap(0x19)) return;
    notice(0x73, 0x53, "- Paused -");
    while (keysnap(0x19) || keysnap(1)) tp_idle();
    while (!keysnap(0x19) && !keysnap(1)) tp_idle();
    while (keysnap(0x19) || keysnap(1)) tp_idle();
}

/* s0000_42c1: Esc: "QUIT this game (Y/N)?" (in a demo: quit at once) */
void m_quit_prompt(void)
{
    if (demo_play) { B(0x1c23) = 1; return; }
    if (m_pad_active) {                       /* Enhanced, a controller in use: its buttons too */
        notice(0x46, 0x4c, "QUIT this game (Y/N)?");
        uint8_t *d = FP(SCRATCH(0)); const char *t = "A = Yes    B = No"; size_t n = strlen(t);
        d[0] = (uint8_t)n; memcpy(d + 1, t, n);
        g_text(0x58, 0x5c, SCRATCH(0), 1);
    }
    else notice(0x46, 0x53, "QUIT this game (Y/N)?");
    if (ask_yn() == 'Y') B(0x1c23) = 1;
    ask_done();
}

/* ---------------- F2 save menu ---------------- */
/* s0000_25ed: rectangle outline (x1,y1)-(x2,y2) in a buffer */
void m_outline(uint32_t buf, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t stride, uint8_t c)
{
    if (x2 < x1 || y2 < y1) return;
    uint16_t w = (uint16_t)(x2 - x1 + 1), h = (uint16_t)(y2 - y1 + 1);
    uint16_t s = (uint16_t)(buf >> 16), di = (uint16_t)((uint16_t)buf + (uint16_t)(y1 * stride) + x1);
    for (uint16_t k = 0; k < w; k++) *LP(s, di++) = c;
    di = (uint16_t)(di + stride - w);
    uint16_t dx = (uint16_t)(h - 2), bx = (uint16_t)(w - 1);
    do { *LP(s, di) = c; *LP(s, (uint16_t)(di + bx)) = c; di = (uint16_t)(di + stride); } while (--dx);
    for (uint16_t k = 0; k < w; k++) *LP(s, di++) = c;
}

static void text_c(uint16_t x, uint16_t y, const uint8_t *pas, const char *suffix)
{
    uint8_t *d = FP(SCRATCH(0x300)); uint8_t n = pas ? pas[0] : 0;
    if (pas) memcpy(d + 1, pas + 1, n);
    size_t k = strlen(suffix); memcpy(d + 1 + n, suffix, k); d[0] = (uint8_t)(n + k);
    g_text(x, y, SCRATCH(0x300), 0);
}

/* Enhanced: a name with its last letter in yellow (lit) or as the font draws it */
static void name_lit(uint16_t x, uint16_t y, const uint8_t *s, int lit)
{
    text_c(x, y, s, " ");
    if (!lit || !s[0]) return;
    static int yellow = -1;                  /* the palette's nearest to bright yellow */
    if (yellow < 0) {
        int best = 1 << 30;
        for (int i = 1; i < 256; i++) {
            int r = g_dac[i * 3] - 63, g = g_dac[i * 3 + 1] - 58, b = g_dac[i * 3 + 2];
            int d = r * r + g * g + b * b;
            if (d < best) { best = d; yellow = i; }
        }
    }
    uint16_t cx = (uint16_t)(x + (s[0] - 1) * (8 + g_text_gap));
    uint16_t fseg = W(U.font), gl = (uint16_t)((uint8_t)(s[s[0]] - 0x20) << 6);
    for (int r = 0; r < 8; r++)
        for (int k = 0; k < 8; k++)
            if (*LP(fseg, (uint16_t)(gl + r * 8 + k))) *LP(0xa000, (uint16_t)(320 * (y + r) + cx + k)) = (uint8_t)yellow;
}

/* s0000_2665: line input at (x, y) with a blinking '*' cursor; Esc gives "<cancel>" */
static void input_line(uint8_t *dst, uint16_t x, uint16_t y, uint8_t maxlen)
{
    B(0x054c) = 1;
    kb_bios_on();
    uint8_t s[256]; s[0] = 0;
    /* Enhanced: a controller writes the name (the platform turns its buttons into keys on
       mn_text_buf): the slot starts with an A and the letter being chosen flashes */
    mn_text_buf = s; mn_text_max = maxlen; mn_text_set = 0;
    if (m_pad_active) { s[0] = 1; s[1] = 'A'; }
    mn_save_note(1);
    for (;;) {
        if (mn_enabled) {
            /* Enhanced: written by a controller, the letter being chosen blinks yellow (by
               keyboard, the '*' cursor as before); a change by the controller draws at once */
            int lit = 1;
            for (;;) {
                if (m_pad_active && s[0]) name_lit(x, y, s, lit);
                else text_c(x, y, s, lit ? "* " : " ");
                for (int t = 0; t < 5 && !tp_keypressed() && !mn_text_dirty; t++) tp_delay(10);
                if (tp_keypressed() || mn_text_dirty) break;
                lit = !lit;
            }
            if (mn_text_dirty) { mn_text_dirty = 0; continue; }
        }
        else do {
            text_c(x, y, s, "* "); tp_delay(0x32);
            text_c(x, y, s, " "); tp_delay(0x32);
        } while (!tp_keypressed());
        uint8_t c = (uint8_t)toupper(tp_readkey());
        if (c == 0x1b) { dst[0] = 8; memcpy(dst + 1, "<cancel>", 8); break; }
        if (c == 8) { if (s[0]) s[0]--; }
        else if (c >= 0x20 && c <= 0x7a && s[0] < maxlen) s[++s[0]] = c;
        if (c == 0x0d) { memcpy(dst, s, (size_t)s[0] + 1); break; }
    }
    text_c(x, y, s, " ");
    mn_text_buf = NULL; mn_save_note(0);
    kb_bios_off(); B(0x054c) = 0;
}

static int menu_key(void)
{
    return keysnap(0x48) || keysnap(0x50) || in_up || in_down || in_fire || in_thrust || keysnap(0x1c) || keysnap(1);
}

/* s0000_27e8: F2 "save game": five slots ("slot.1".."slot.5", 74 bytes XOR 29h: name[21] +
 * the 53-byte CFG snapshot taken at level start, DS:B9D6).  The screen is kept in harry.$$$
 * in the original; the port keeps it in memory. */
void m_save_menu(void)
{
    static uint8_t saved[0xfa00];
    uint8_t rec[6][0x4a];
    B(0xf2d6) = 0;
    memcpy(saved, LP(0xa000, 0), 0xfa00);
    for (int i = 1; i <= 5; i++) {
        char fn[16]; snprintf(fn, sizeof fn, "slot.%d", i);
        FILE *f = fs_open(fn, "rb");
        memset(rec[i], 0, 0x4a);
        if (f) {
            size_t r = fread(rec[i], 1, 0x4a, f); (void)r; fclose(f);
            for (int k = 0; k < 0x4a; k++) rec[i][k] ^= 0x29;
        } else { rec[i][0] = 7; memcpy(rec[i] + 1, "<blank>", 7); }
    }
    g_screen(0);
    g_vga_bank(0);
    g_load_pcx(pstr_tmp(0x200, "save1.pcx", NULL));
    g_text_gap = mn_enabled;                /* Enhanced: a pixel between the letters */
    for (int i = 1; i <= 5; i++) {
        uint16_t y = (uint16_t)(i * 10 + 0x37);
        g_vga_bank(0);
        if (rec[i][0] == 7 && !memcmp(rec[i] + 1, "<blank>", 7)) text_c(0x32, y, NULL, " <blank>");
        else {
            text_c(0x32, y, rec[i], "");
            g_vga_bank(0);
            char b[16]; int n = snprintf(b, sizeof b, "%u.%u", rec[i][0x28], rec[i][0x29]);
            uint8_t p[16]; p[0] = (uint8_t)n; memcpy(p + 1, b, (size_t)n);
            text_c(0xfa, y, p, "");
        }
    }
    g_vga_bank(0);
    g_screen(1);
    uint8_t sel = 1, go;
    for (;;) {
        m_outline(0xa0000000u, 0x2f, (uint16_t)(sel * 10 + 0x35), 0x113, (uint16_t)(sel * 10 + 0x3f), 0x140, 0xff);
        while (menu_key()) tp_idle();
        while (!menu_key()) tp_idle();
        m_outline(0xa0000000u, 0x2f, (uint16_t)(sel * 10 + 0x35), 0x113, (uint16_t)(sel * 10 + 0x3f), 0x140, 0);
        if ((keysnap(0x48) || in_up) && sel > 1) sel--;
        if ((keysnap(0x50) || in_down) && sel < 5) sel++;
        go = in_fire || in_thrust || keysnap(0x1c);
        if (go || keysnap(1)) break;
    }
    if (go) {
        g_rect(0xa0000000u, 0x2f, (uint16_t)(sel * 10 + 0x35), 0x113, (uint16_t)(sel * 10 + 0x3f), 0x140, 0);
        uint8_t nm[256];
        input_line(nm, 0x32, (uint16_t)(sel * 10 + 0x37), 0x14);
        uint8_t n = nm[0] > 0x14 ? 0x14 : nm[0];
        rec[sel][0] = n; memcpy(rec[sel] + 1, nm + 1, n);
        if (!(n == 8 && !memcmp(rec[sel] + 1, "<cancel>", 8))) {
            if (rec[sel][0] == 0) { rec[sel][0] = 15; memcpy(rec[sel] + 1, "Halloween Harry", 15); }
            memcpy(rec[sel] + 0x15, LP(DSEG, 0xb9d6), 0x35);
            for (int k = 0; k < 0x4a; k++) rec[sel][k] ^= 0x29;
            char fn[16]; snprintf(fn, sizeof fn, "slot.%d", sel);
            fs_write(fn, rec[sel], 0x4a);
        }
    } else {
        while (keysnap(1)) tp_idle();
    }
    g_text_gap = 0;
    g_screen(0);
    memcpy(LP(0xa000, 0), saved, 0xfa00);
    map_palette();
    g_screen(1);
    B(0xf2d6) = 1;
}

/* s0000_35bb: F1 help: keep the screen, show gover.pcx then helpscr.pcx until a key is pressed
 * and released, restore the screen and the map palette. */
void m_help(void)
{
    static uint8_t saved[0xfa00];
    B(0xf2d6) = 0;
    memcpy(saved, LP(0xa000, 0), 0xfa00);
    g_screen(0);
    g_load_pcx(pstr_tmp(0x200, "gover.pcx", NULL));
    g_load_pcx(pstr_tmp(0x200, "helpscr.pcx", NULL));
    g_screen(1);
    while (keys_held != 0) tp_idle();
    while (keys_held == 0) tp_idle();
    while (keys_held != 0) tp_idle();
    g_screen(0);
    memcpy(LP(0xa000, 0), saved, 0xfa00);
    map_palette();
    g_screen(1);
    B(0xf2d6) = 1;
}

/* Enhanced: Game Options during play (the pad's Start, or F3): like F1 help, the screen is kept
 * and given back afterwards; the options pages run with the BIOS keyboard (as the save menu) */
int m_options_request;
void (*m_options_hook)(void);
void m_ingame_options(void)
{
    static uint8_t saved[0xfa00];
    B(0xf2d6) = 0;
    memcpy(saved, LP(0xa000, 0), 0xfa00);
    g_screen(0);                          /* (a run-ahead prediction stops here: the request stays) */
    m_options_request = 0;
    g_load_pcx(pstr_tmp(0x200, "config2.pcx", NULL));
    kb_bios_on();
    m_options_hook();
    kb_bios_off(); B(0x054c) = 0;
    g_screen(0);
    memcpy(LP(0xa000, 0), saved, 0xfa00);
    map_palette();
    g_screen(1);
    B(0xf2d6) = 1;
}

/* ---------------- module start-up and the play session ---------------- */
void (*m_sound_init_hook)(void);                         /* s133d_0add (SB driver)          */
void (*m_set_mode_hook)(void);                           /* s10f8_00d3: mode 13h            */

/* s149c_0014: HARRY.CFG -> DS:F718 (53 bytes; DS:F74D = 1 if missing), HARRY.TOP -> DS:F74E */
void (*m_cfg_loaded_hook)(void);   /* platform: defaults / command-line overrides */
void m_load_cfg(void)
{
    FILE *f = fs_open("HARRY.CFG", "rb");
    if (!f) B((uint16_t)(U.cfg + 0x35)) = 1;
    else {
        B((uint16_t)(U.cfg + 0x35)) = fread(LP(DSEG, U.cfg), 1, 0x35, f) == 0x35 ? 0 : 1;
        fclose(f);
        f = fs_open("HARRY.TOP", "rb");
        if (f) { size_t r = fread(LP(DSEG, (uint16_t)(U.cfg + 0x36)), 1, 0x64, f); (void)r; fclose(f); }
    }
    if (m_cfg_loaded_hook) m_cfg_loaded_hook();
}

/* s10c7_0128: before the level: mode 13h, "m<m>z<z>" names (DS:B9AA mission, DS:B994 zone,
 * DS:B9C0 map), the big font, the mission picture with "ZONE n" / "Loading level..." and the
 * start-of-level inventory rules; the CFG is snapshotted to DS:B9D6 for the save menu. */
void m_prelevel(void)
{
    if (!tp_has_param("-RUN")) tp_halt(0xff);
    g_video_mode = 0x13;
    if (m_set_mode_hook) m_set_mode_hook();
    g_vga_bank(0); memset(LP(0xa000, 0), 0, 0xfa00);
    g_vga_bank(1); memset(LP(0xa000, 0), 0, 0xfa00);
    g_vga_bank(0); g_vga_page(0);
    g_vga_bank(0); memset(LP(0xa000, 0), 0, 0xfa00);
    g_vga_bank(1); memset(LP(0xa000, 0), 0, 0xfa00);
    g_vga_bank(0); g_vga_page(0);
    char b[24]; int n;
    n = snprintf(b, sizeof b, "%u", B(0xf72b)); B(0xb9aa) = (uint8_t)n; memcpy(LP(DSEG, 0xb9ab), b, (size_t)n);
    n = snprintf(b, sizeof b, "%u", B(0xf72c)); B(0xb994) = (uint8_t)n; memcpy(LP(DSEG, 0xb995), b, (size_t)n);
    n = snprintf(b, sizeof b, "m%.*sz%.*s", B(0xb9aa), (char *)LP(DSEG, 0xb9ab), B(0xb994), (char *)LP(DSEG, 0xb995));
    if (n > 0x14) n = 0x14;
    B(0xb9c0) = (uint8_t)n; memcpy(LP(DSEG, 0xb9c1), b, (size_t)n);
    g_load_bigfont(pstr_tmp(0x200, "harry1.jft", NULL));
    if (tp_has_param("*DEMOMODE*")) demo_play = 1;
    if (!demo_play) {
        g_screen(0);
        uint32_t nm = pstr_tmp(0x200, "mission", LP(DSEG, 0xb9aa));
        uint8_t *d = FP(nm); memcpy(d + 1 + d[0], ".pcx", 4); d[0] = (uint8_t)(d[0] + 4);
        g_load_pcx(nm);
    }
    static const uint8_t blues[6] = { 0, 0, 0x1e, 0, 0, 0x32 };
    g_dac_write(0xfd, 6, blues);
    if (!demo_play) {
        if (B(0xb994) == 1 && B(0xb995) == '5') g_bigtext(0x74, 0x96, pstr_tmp(0x200, "BOSS ZONE", NULL));
        else g_bigtext(0x7e, 0x96, pstr_tmp(0x200, "ZONE ", LP(DSEG, 0xb994)));
        g_bigtext(0x64, 0xb4, pstr_tmp(0x200, "Loading level...", NULL));
    } else g_bigtext(0x64, 0xb4, pstr_tmp(0x200, "Loading demo...", NULL));
    g_screen(1);
    if (B(0xf72c) == 5) { B(0xf723) = 0; B(0xf724) = 0; B(0xf725) = 0; B(0xf726) = 0; B(0xf727) = 0; }
    if (B(0xf72b) == 1 && B(0xf72c) == 1) B(0xf726) = 2;
    B(0xf722) = 0x64;
    memmove(LP(DSEG, 0xb9d6), LP(DSEG, 0xf718), 0x35);
}

/* s0463_bbe3: with a Sound Blaster (CFG 2/3) load the 15 digital effects ("<name>.4bt" from
 * SFX.-0, names at DS:0ACC + 13*i); handles go to DS:99BA + 4*i. */
void m_load_sfx(void)
{
    uint8_t keep[256]; memcpy(keep, LP(DSEG, 0xf9de), 256);
    set_bank("sfx.-0");
    if (B(0xf718) == 2 || B(0xf718) == 3) {
        for (int i = 1; i <= 0x0f; i++) {
            uint16_t e = (uint16_t)(0xabf + i * 13);
            char nm[32]; uint8_t n = B(e); memcpy(nm, LP(DSEG, (uint16_t)(e + 1)), n); memcpy(nm + n, ".4bt", 5);
            DW((uint16_t)(0x99ba + i * 4)) = snd_sfx_load(i, 0xf9de, nm) ? (uint32_t)(i + 1) : 0;   /* (a handle) */
        }
    }
    memcpy(LP(DSEG, 0xf9de), keep, 256);
}

/* s0000_4455: sprite and icon banks, HUD font, sound effects */
void m_load_assets(void)
{
    g_load_frames(pstr_tmp(0x200, "harry.hsb", NULL));
    g_load_font(pstr_tmp(0x200, "font-d.fnt", NULL));
    g_load_icons(pstr_tmp(0x200, "alien.ICO", NULL));
    if (B(0xf71c) == 0) m_load_sfx();
}

/* s0000_4345: the play session: map, level music, intro, then the 27 Hz loop (demo record /
 * playback, player tick, actor pass (twice in turbo), render, pause, Esc). */
void m_session(void)
{
    m_load_map();
    DW(0x18e2) = tp_maxavail();
    uint16_t idx = (uint16_t)((B(0xf72b) - 1) * 5 + B(0xf72c));
    uint16_t e = (uint16_t)(idx * 13 - 3);
    char nm[32]; uint8_t n = B(e) > 31 ? 31 : B(e); memcpy(nm, LP(DSEG, (uint16_t)(e + 1)), n); nm[n] = 0;
    if (B(0xf718) == 2 || B(0xf718) == 3) {           /* s13ee_04af (halved samples) */
        size_t l = strlen(nm);
        if (l > 3) { memcpy(nm + l - 3, "4md", 4); snd_music_load(0xf9de, nm, 1); }
    }
    snd_start(B(0xf718), 0xf610);                      /* s133d_0808 */
    if (B(0xf718) == 2 || B(0xf718) == 3) {
        uint32_t k = B(0xf718) == 2 ? 0x10 : 8;
        B(0xf622) = (uint8_t)k; W(0xf644) = (uint16_t)(1000000u / (1000000u / (k << 10)));
    }
    snd_play(B(0xf71b));                               /* s133d_0a53 */
    B(0xf610) = 0xff;
    for (int c = 0; c < 4; c++) snd_mute(c, 0);       /* s133d_04ec */
    if (B(0xf71b) == 1) { snd_mute(0, 1); snd_mute(1, 1); }
    m_level_intro();
    B(0x1c23) = 0;
    int rec = tp_argc > 1 && !strcmp(tp_argv[1], "*DEMOSAVE*");
    m_in_session = 1;
    do {
        if (rec) m_demo_record();
        if (demo_play) m_demo_play();
        m_player_tick(); e_update_actors();
        if (B(0xf74b)) { m_player_tick(); e_update_actors(); }
        m_frame_render();
        m_pause();
        if (bgdelay > 0) bgdelay--;
        if (keysnap(1)) m_quit_prompt();
        if (demo_play && keys_held > 0) m_quit_prompt();
    } while (!B(0x1c23));
    m_in_session = 0;
}

/* Enhanced run-ahead (runahead.c): called from inside the tick wait of m_frame_render (frame n
 * drawn), it does what the game does next -- the rest of that wait (its timer ticks), the end of
 * m_frame_render, the bottom and top of the m_session loop and the next m_frame_render -- until
 * frame n+1 has been drawn, where runahead.c's hook takes over.  Returning means the next step
 * would stop for something (pause, quit prompt, end of the session): no prediction then.
 * Must stay in step with m_frame_render and m_session (HH_RACHECK checks it every frame). */
void m_spec_frame(void)
{
    while (W(0x0ec4) < 2) e_timer_tick();
    W(0x0ec4) = 0;
    if (W(0x054a) % 5 == 0) m_hud(0);
    e_msg_line_tick();
    if (B(0x552) > 0 || msg_len != 0) m_hud_message();
    m_pause();
    if (bgdelay > 0) bgdelay--;
    if (keysnap(1)) return;
    if (demo_play && keys_held > 0) return;
    if (B(0x1c23)) return;
    if (demo_play) m_demo_play();
    m_player_tick(); e_update_actors();
    if (B(0xf74b)) { m_player_tick(); e_update_actors(); }
    m_frame_render();
}

/* s10f8_2340: graphics unit start: the two 64K buffers and the 20000-byte icon buffer on the
 * heap, cleared tables, and the SVGA bank/page procedures for CFG F721. */
void g_gfx_init(void)
{
    W(0xba0c) = W(0x1824); W(0xba0e) = W(0x1826);           /* Mark(HeapPtr) */
    screen_buf0 = tp_getmem(0xffff);
    screen_buf1 = tp_getmem(0xffff);
    DW(0xf1c6) = tp_getmem(0x4e20);
    memset(FP(DW(0xf1c6)), 0, 0x4e20);
    memset(LP(DSEG, 0xf2ea), 0, 0x0a); memset(LP(DSEG, 0xf2f4), 0, 0x0a);
    memset(LP(DSEG, 0xc396), 0, 0x2a00); memset(LP(DSEG, 0xbb12), 0, 0x200);
    W(0xbd14) = 0; W(0xbd12) = 0;
}

/* s0463_bdd5: engine start: Mark, clear actors and shots, timer ISR at 54.6 Hz (platform),
 * joystick detection (axis readings above 2500 = none). */
void e_engine_init(void)
{
    W(0xac52) = W(0x1824); W(0xac54) = W(0x1826);
    e_fill(((uint32_t)DSEG << 16) | 0x3c4e, 0x3700, 0);
    e_fill(((uint32_t)DSEG << 16) | 0x73ce, 0x0c80, 0);
    if (e_joy_read_hook) e_joy_read_hook();
    if (W(0xb984) > 0x9c4 || W(0xb986) > 0x9c4) { B(0x3908) = 0; B(0xf719) = 0; }
    else { B(0x3908) = 1; B(0xf719) = 1; tp_delay(100); if (m_joy_calibrate_hook) m_joy_calibrate_hook(); }
}

/* s0000_45aa: HARRY5 main program */
int m_game_running;                       /* HARRY5 is the program running (cleared by mod_exec) */
void m_main(void)
{
    m_game_running = 1;
    set_bank("harry.-0");                                   /* s14dc_052d */
    m_load_cfg();                                           /* s149c_013f */
    W(0x0fe8) = W(0xf71e);                                  /* s148a_00a7: SB ports */
    W(0xf710) = (uint16_t)(W(0x0fe8) + 6); W(0xf712) = (uint16_t)(W(0x0fe8) + 0x0a);
    W(0xf714) = (uint16_t)(W(0x0fe8) + 0x0c); W(0xf716) = (uint16_t)(W(0x0fe8) + 0x0e);
    B(0x0fea) = B(0xf720);
    if (m_sound_init_hook) m_sound_init_hook();             /* s133d_0add */
    g_gfx_init();                                           /* s10f8_2340 */
    m_prelevel();                                           /* s10c7_0128 */
    memset(LP(DSEG, 0xb988), 0, 6);                         /* s10b2_0126 */
    /* s1067_044b: mouse driver (unused by the game) */
    kb_bios_off(); in_poll();                               /* s104b_0173 */
    DW(0xad62) = ((uint32_t)DSEG << 16) | 0xf933; DW(0xad66) = ((uint32_t)DSEG << 16) | 0xf934;
    e_engine_init();                                        /* s0463_bdd5 */
    memset(LP(DSEG, 0x3770), 0, 0x194);                     /* s0461_0000 */
    m_demo_setup();                                         /* s0000_4493 */
    m_load_assets();                                        /* s0000_4455 */
    m_session();                                            /* s0000_4345 */
    sb_off(); music_stop();
    m_exit(0x96);
}
