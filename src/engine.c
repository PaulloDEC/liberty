/* HARRY5 engine unit (original segment 0463). */
#include "h5vars.h"
#include "engine.h"
#include "snd.h"
#include "input.h"
#include "sys.h"

/* s0463_b18f: FillChar-like (word stores then odd byte), used to clear 128-byte records */
void e_fill(uint32_t dst, uint16_t count, uint8_t value)
{
    memset(FP(dst), value, count);
}

/* s0463_b915: spawn an actor in the first free slot whose index is > minslot. */
void e_spawn_actor(uint8_t type, int16_t x, int16_t y, uint8_t b0d, uint16_t minslot)
{
    for (uint16_t i = 1; ; i++) {
        uint16_t a = ACT(i);
        if (B(a + R_TYPE) == 0 && i > minslot) {
            memset(DSP(a), 0, REC_SIZE);
            B(a + R_TYPE) = type;
            I(a + R_X) = x;
            I(a + R_Y) = y;
            B(a + R_0D) = b0d;
            W(a + R_0E) = minslot;
            last_spawn = (uint8_t)i;
            return;
        }
        if (i == ACTOR_MAX) return;
    }
}

/* s0463_b98f: spawn a shot/effect in the first free slot (1..25) with index > minslot. */
void e_spawn_shot(uint8_t type, int16_t x, int16_t y, uint8_t b0d, uint16_t minslot, uint8_t b2e)
{
    for (uint16_t i = 1; ; i++) {
        uint16_t a = SHOT(i);
        if (B(a + R_TYPE) == 0 && i > minslot) {
            memset(DSP(a), 0, REC_SIZE);
            B(a + R_TYPE) = type;
            I(a + R_X) = x;
            I(a + R_Y) = y;
            B(a + R_0D) = b0d;
            W(a + R_0E) = minslot;
            last_spawn = (uint8_t)i;
            B(a + R_2E) = b2e;
            return;
        }
        if (i == SHOT_MAX) return;
    }
}

/* s0463_bac4: foreground tile id at pixel (x, y). */
uint8_t e_fg_tile(uint16_t x, uint16_t y)
{
    uint16_t idx = (uint16_t)((y >> 4) * FGL_W) + (x >> 4);
    return *LP(FGL_SEG, idx);
}

/* s0463_ba10: is pixel (x, y) solid?  Passable tiles (tileflags != 0, or tile FEh) -> 0;
 * tile FDh -> always solid; otherwise the tile graphic's pixel decides (0 = empty). */
uint8_t e_solid_at(uint16_t x, uint16_t y)
{
    uint16_t idx = (uint16_t)((y >> 4) * FGL_W) + (x >> 4);
    uint8_t t = *LP(FGL_SEG, idx);
    if (tileflags(t) != 0 || t == 0xfe) return 0;
    if (t == 0xfd) return 1;
    uint16_t off = (uint16_t)((uint16_t)screen_buf1 + (t << 8) + (y % 16) * 16 + (x % 16));
    return *LP((uint16_t)(screen_buf1 >> 16), off) != 0;
}

/* s0463_077c: does the player's bounding box overlap an actor of `type`?  Actors of type 32h are
 * rectangular trigger zones (x, y, +1Fh width, +21h height) and match any `type`.  Sets
 * touched_actor to the slot found.  All comparisons unsigned, as in the original. */
uint8_t e_player_touches(uint8_t type)
{
    for (uint16_t i = 1; ; i++) {
        uint16_t a = ACT(i);
        uint16_t l, t, r, b;
        int test = 0;
        if (B(a + R_TYPE) == 0x32) {
            l = W(a + R_X); t = W(a + R_Y);
            r = (uint16_t)(W(a + R_X) + W(a + R_1F));
            b = (uint16_t)(W(a + R_Y) + W(a + R_21));
            test = 1;
        } else if (B(a + R_TYPE) == type && B(a + R_23) != 1) {
            uint16_t f = W(a + R_0B);
            l = (uint16_t)(FRAME_BX1(f) + W(a + R_X));
            t = (uint16_t)(FRAME_BY1(f) + W(a + R_Y));
            r = (uint16_t)(FRAME_BX2(f) + W(a + R_X));
            b = (uint16_t)(FRAME_BY2(f) + W(a + R_Y));
            test = 1;
        }
        if (test) {
            uint16_t pf = player_frame;
            uint16_t pl = (uint16_t)(FRAME_BX1(pf) + W(0x734f));
            uint16_t pt = (uint16_t)(FRAME_BY1(pf) + W(0x7351));
            uint16_t pr = (uint16_t)(FRAME_BX2(pf) + W(0x734f));
            uint16_t pb = (uint16_t)(FRAME_BY2(pf) + W(0x7351));
            if (!(pt > b || t > pb) && !(pl > r || l > pr)) {
                touched_actor = i;
                return 1;
            }
        }
        if (i == ACTOR_MAX) return 0;
    }
}

/* s0463_04ad: move a record horizontally by dx and follow the floor.
 * Probe point is the bottom-centre of the sprite frame.
 * Returns 0 = moved, 1 = blocked by a drop deeper than 15 px (x restored), 2 = blocked by a wall
 * taller than 16 px (x restored).  Small steps up/down are climbed by adjusting y. */
uint8_t e_walk(uint32_t recp, int8_t dx)
{
    uint8_t *r = FP(recp);
    int16_t *rx = (int16_t *)(r + 1), *ry = (int16_t *)(r + 3);
    uint16_t f = *(uint16_t *)(r + 0x0b);
    int16_t old_x = *rx;
    *rx += dx;
#define PX() ((uint16_t)(*rx + (FRAME_W(f) >> 1)))
#define PY() ((uint16_t)(*ry + FRAME_H(f)))
    if (!e_solid_at(PX(), PY())) {
        int found = 0;
        for (uint16_t i = 0; ; i++) {
            if (e_solid_at(PX(), (uint16_t)(PY() + i))) { found = 1; break; }
            if (i == 0xf) break;
        }
        if (!found) { *rx = old_x; return 1; }
        do { (*ry)++; } while (!e_solid_at(PX(), PY()));
        return 0;
    }
    if (!e_solid_at(PX(), (uint16_t)(PY() - 1))) return 0;
    int wall = 1;
    for (uint16_t i = 1; ; i++) {
        if (!e_solid_at(PX(), (uint16_t)(PY() - i))) { wall = 0; break; }
        if (i == 0x10) break;
    }
    if (wall) { *rx = old_x; return 2; }
    do { (*ry)--; } while (e_solid_at(PX(), PY()));
    (*ry)++;
    return 0;
#undef PX
#undef PY
}

#include "gfx.h"

/* s0463_bafa: is the record near enough to the view to be drawn/updated?  Also refreshes the
 * record's size (+1Fh/+21h) from its frame, except for zone/trigger types 0Fh, 31h, 32h, 38h. */
uint8_t e_on_screen(uint32_t recp)
{
    uint8_t *r = FP(recp);
    int32_t dx = (int16_t)(*(int16_t *)(r + 1) - cam_x);
    int32_t dy = (int16_t)(*(int16_t *)(r + 3) - cam_y);
    uint8_t t = r[0];
    if (!(t == 0x0f || t == 0x31 || t == 0x32 || t == 0x38)) {
        uint16_t f = *(uint16_t *)(r + 0x0b);
        *(uint16_t *)(r + 0x1f) = FRAME_W(f);
        *(uint16_t *)(r + 0x21) = FRAME_H(f);
    }
    uint16_t w = *(uint16_t *)(r + 0x1f), h = *(uint16_t *)(r + 0x21);
    if (-(int32_t)w > dx) return 0;
    if ((int32_t)(uint16_t)(w + 0x130) < dx) return 0;
    if (-(int32_t)h > dy) return 0;
    if ((int32_t)(uint16_t)(h + 0xa0) < dy) return 0;
    return 1;
}

static void draw_rec(uint16_t a)
{
    g_sprite(W(a + R_0B), (int16_t)(I(a + R_X) - cam_x), (int16_t)(I(a + R_Y) - cam_y), B(a + R_10), B(a + R_11));
}

/* s0463_b669: draw actors (back pass) + palette-0 flash fade */
void e_draw_actors(void)
{
    W(0x0550) = 0;
    for (actor_iter = 1; ; actor_iter++) {
        uint16_t a = ACT(actor_iter);
        if (B(a) != 0 && e_on_screen(((uint32_t)DSEG << 16) | a) && W(a + R_13) > 1) {
            if (W(a + R_13) % 2 == 0) B(a + R_11) = 0;
            uint8_t t = B(a);
            if (!(B(a + R_23) != 0 && (B(a + R_11) == 0 || t == 0x0f || (t >= 0x31 && t <= 0x32))))
                draw_rec(a);
        }
        W(a + R_13)++;
        if (actor_iter == ACTOR_MAX) break;
    }
    if (I(0x0eb2) > 0) {
        uint8_t v = B(0x0eb2);
        e_hw_dac(0, v, v, v);
        I(0x0eb2) -= 5;
    }
}

/* s0463_b75a: draw shots/effects (records 1..25) */
void e_draw_shots(void)
{
    for (actor_iter = 1; ; actor_iter++) {
        uint16_t a = SHOT(actor_iter);
        if (B(a) != 0 && e_on_screen(((uint32_t)DSEG << 16) | a) && W(a + R_13) > 1) {
            if (W(a + R_13) % 2 == 0) B(a + R_11) = 0;
            if (B(a + R_23) == 0 && W(a + R_0B) < 0xffff) draw_rec(a);
        }
        W(a + R_13)++;
        if (actor_iter == SHOT_MAX) break;
    }
}

/* s0463_b80a: front pass: shots of type 27h, then actors of types 21h, 2Dh, 30h, 3Ch */
void e_draw_front(void)
{
    for (uint16_t i = 1; ; i++) {
        uint16_t a = SHOT(i);
        if (B(a) == 0x27 && e_on_screen(((uint32_t)DSEG << 16) | a) && W(a + R_13) > 1) draw_rec(a);
        if (i == SHOT_MAX) break;
    }
    for (uint16_t i = 1; ; i++) {
        uint16_t a = ACT(i);
        uint8_t t = B(a);
        if ((t == 0x21 || t == 0x2d || t == 0x30 || t == 0x3c) && B(a + R_23) == 0 &&
            e_on_screen(((uint32_t)DSEG << 16) | a) && W(a + R_13) > 1) draw_rec(a);
        if (i == ACTOR_MAX) break;
    }
}

/* hardware hook: VGA DAC write (port 3C8/3C9) */
void (*e_dac_hook)(uint8_t idx, uint8_t r, uint8_t g, uint8_t b);
void e_hw_dac(uint8_t idx, uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t c[3] = { r, g, b };
    for (int i = 0; i < 3; i++) g_dac[idx * 3 + i] = c[i] & 0x3f;
    if (e_dac_hook) e_dac_hook(idx, r, g, b);
}

/* s0463_018f: play sound effect `id`.  CFG byte 0 selects the device: 4 = none, 2/3 = Sound
 * Blaster (sample far ptr table at DS:99BA+id*4, played by the SB unit -> platform hook),
 * otherwise PC speaker: copy a tone sequence into DS:AA7A for the timer ISR. */
static const struct { uint16_t src, len; uint8_t steps; int8_t vol; } spk[16] = {
    {0}, {0x65e, 8, 4, 1}, {0x67e, 0xc, 6, 1}, {0x666, 8, 4, -1}, {0x634, 0x22, 0x11, (int8_t)0xfe},
    {0x634, 0x22, 0x11, 0}, {0x6f6, 0x3e, 0x1f, 0}, {0x6a6, 0x50, 0x28, 0}, {0x5bc, 0x78, 0x3c, 0},
    {0x666, 8, 4, -1}, {0x676, 8, 4, 0}, {0x74e, 0x14, 0xa, 0}, {0x734, 0x1a, 0xd, 0},
    {0x656, 8, 4, 0}, {0x66e, 8, 4, 0}, {0x68a, 0x1c, 0xe, 0},
};
void e_sound(uint8_t p1, uint8_t p2, uint8_t p3, int8_t id)
{
    uint8_t dev = B(0xf718);
    if (dev == 4) return;
    if (dev >= 2 && dev <= 3) {
        uint32_t s = DW((uint16_t)(0x99ba + (int16_t)id * 4));
        if (s) snd_sfx(p1, p2, (int8_t)p3, (int)s - 1);
        return;
    }
    if (id < 1 || id > 15) return;
    memmove(DSP(0xaa7a), DSP(spk[id].src), spk[id].len);
    B(0xaa77) = 1;
    B(0xaa78) = spk[id].steps;
    B(0xaa76) = spk[id].vol == -1 ? p3 : (uint8_t)spk[id].vol;
}

/* s0463_047d: start a message-box sequence: copy n 7-byte entries from src to DS:AAF4. */
void e_msg_start(uint32_t src, uint16_t n)
{
    memmove(DSP(0xaaf4), FP(src), (uint16_t)(n * 7));
    B(0x5b6) = (uint8_t)n; B(0x5b7) = 0; W(0x5b8) = 0; B(0x5ba) = 0;
}

/* ---------------------------------------------------------------- collision helpers */
typedef struct { uint16_t l, t, r, b; } Box;
static Box frame_box(uint16_t rec)
{
    uint16_t f = W(rec + R_0B), x = W(rec + R_X), y = W(rec + R_Y);
    Box b = { (uint16_t)(FRAME_BX1(f) + x), (uint16_t)(FRAME_BY1(f) + y),
              (uint16_t)(FRAME_BX2(f) + x), (uint16_t)(FRAME_BY2(f) + y) };
    return b;
}
static int box_hit(Box a, Box p)       /* original order: (pt > b || t > pb) || (pl > r || l > pr) */
{
    return !(p.t > a.b || a.t > p.b) && !(p.l > a.r || a.l > p.r);
}
#define CUR_ACT() ACT(actor_iter)
#define CUR_SHOT() SHOT(actor_iter)

/* s0463_073f: current actor turns towards the player (vx = +-1, mirror) */
void e_face_player(void)
{
    uint16_t a = CUR_ACT();
    if (player_x < I(a + R_X)) { W(a + 7) = 0xffff; B(a + R_10) = 1; }
    else { W(a + 7) = 1; B(a + R_10) = 0; }
}

/* s0463_091e: does the current shot hit a live, hittable actor (+12h health > 0, +2Eh > 0)? */
uint8_t e_shot_hits_actor(void)
{
    Box s = frame_box(CUR_SHOT());
    for (uint16_t i = 1; ; i++) {
        uint16_t a = ACT(i);
        if (B(a) != 0 && SB(a + 0x12) > 0 && B(a + 0x2e) > 0 && box_hit(frame_box(a), s)) {
            touched_actor = i;
            return 1;
        }
        if (i == ACTOR_MAX) return 0;
    }
}

/* s0463_0a80: is the current actor hit by a shot?  Returns (shot damage << 8) | shot slot, or 0.
 * Type 31h actors use their explicit size (+1Fh, +21h).  The first overlapping shot decides. */
uint16_t e_actor_hit_by_shot(void)
{
    uint16_t a = CUR_ACT();
    Box b;
    if (B(a) == 0x31) {
        b.l = W(a + R_X); b.t = W(a + R_Y);
        b.r = (uint16_t)(W(a + R_X) + W(a + R_1F)); b.b = (uint16_t)(W(a + R_Y) + W(a + R_21));
    } else b = frame_box(a);
    for (uint16_t i = 1; ; i++) {
        uint16_t s = SHOT(i);
        if (B(s) != 0 && box_hit(b, frame_box(s))) {
            if (B(s + 0x2e) > 0) return (uint16_t)((B(s + 0x2e) << 8) + i);
            return 0;
        }
        if (i == SHOT_MAX) return 0;
    }
}

/* s0463_0c1d: does the current actor touch the player?  Harmful actors (+2Eh or +12h nonzero)
 * are ignored while the player is invulnerable (timer 9898h) or dead (health 989Ch <= 0). */
uint8_t e_actor_touches_player(void)
{
    uint16_t a = CUR_ACT();
    if (!(B(a + 0x2e) == 0 && B(a + 0x12) == 0)) {
        if (W(0x9898) > 0 || I(0x989c) <= 0) return 0;
    }
    return (uint8_t)box_hit(frame_box(a), frame_box(PL));
}

/* s0463_041b: (timer ISR) step the message-box sound sequence at DS:AAF4 (7-byte entries) */
void e_msg_tick(void)
{
    if (B(0x5ba) != 0) return;
    if (I(0x5b8) > 0) { I(0x5b8)--; return; }
    B(0x5b7)++;
    if (B(0x5b7) > B(0x5b6)) { B(0x5ba) = 1; return; }
    uint16_t e = (uint16_t)(0xaaed + B(0x5b7) * 7);
    e_sound(3, B(e), B(e + 4), (int8_t)B(e + 2));
    W(0x5b8) = W(e + 5);
}

/* s0463_00ff: show a message on the HUD line (y = C0h) for 50 frames */
void e_show_msg(uint32_t str)
{
    g_text(0, 0xc0, ((uint32_t)DSEG << 16) | 0x58a, 0);
    memcpy(FP(SCRATCH(0)), FP(str), (size_t)FP(str)[0] + 1);       /* copied to a local first */
    g_text(0, 0xc0, SCRATCH(0), 0);
    B(0xaaf2) = 0x32;
}

/* s0463_0146: clear the HUD message line when its timer runs out */
void e_msg_line_tick(void)
{
    if (B(0xaaf2) > 0) { B(0xaaf2)--; return; }
    g_text(0, 0xc0, ((uint32_t)DSEG << 16) | 0x58a, 0);
}

#define REC()  (CUR_ACT())
#define RB(o)  B(a + (o))
#define RW(o)  W(a + (o))
#define RI(o)  I(a + (o))
#define RSB(o) SB(a + (o))
#define AFP()  (((uint32_t)DSEG << 16) | a)

/* damage scaled by difficulty: dmg +- dmg*difficulty/100, computed in 16 bits like the original */
static int16_t diff_scale(uint8_t dmg)
{
    return (int16_t)((int16_t)(uint16_t)(dmg * (uint16_t)(int16_t)difficulty) / 100);
}

/* the player is hurt by the current actor (common sequence in many handlers) */
void e_hurt_player(uint8_t dmg)
{
    e_sound(2, 0x40, 5, 4);
    PL_B(R_11) = 0xff;
    player_y -= 4;
    player_state = 7;
    invuln = 0x0a;
    if (health > 0) health -= (int16_t)(dmg + diff_scale(dmg));
}

/* death debris for an actor: explosion 18h, sound, coin 0Bh, three sparks 3Ch */
static void actor_debris(uint16_t a)
{
    e_spawn_actor(0x18, (int16_t)(RI(R_X) + (RW(R_1F) >> 1) - 0x18), (int16_t)(RI(R_Y) + (RW(R_21) >> 1) - 0x13), 0, 0);
    e_sound(3, 0x40, (uint8_t)-10, 5);
    uint16_t r = tp_random(RW(R_1F));
    e_spawn_actor(0x0b, (int16_t)(RI(R_X) + r), (int16_t)(RI(R_Y) - 0x0a), 0, 0);
    for (int k = 0; k < 3; k++) {
        uint16_t rx = tp_random(RW(R_1F));
        uint16_t ry = tp_random(RW(R_21));
        e_spawn_actor(0x3c, (int16_t)(RI(R_X) + rx), (int16_t)(RI(R_Y) + ry), 0, 0x0b);
    }
}
/* debris plus the actor's own score value (+2Ch) */
static void actor_explode(uint16_t a)
{
    actor_debris(a);
    score += RI(0x2c);
}

/* common block: subtract shot damage from health (+12h), scaled by difficulty; damage 1 is special */
static void apply_shot_damage(uint16_t a, uint8_t dmg)
{
    if (dmg == 1) {
        if (difficulty < 0) RB(0x12) -= 2;
        else if (difficulty > 0) { if (RW(R_13) % 2 == 0) RB(0x12)--; }
        else RB(0x12)--;
    } else {
        RB(0x12) -= (uint8_t)(dmg - diff_scale(dmg));
    }
}

/* fixed-damage variant of the player hit (10 +- 10*difficulty/100) used by several enemies */
void e_hurt_player10(void)
{
    e_sound(3, 0x40, 5, 4);
    PL_B(R_11) = 0xff;
    player_y -= 4;
    player_state = 7;
    invuln = 0x0a;
    if (health > 0) health -= (int16_t)((int16_t)(difficulty * 10) / 100 + 10);
}

/* s0463_10ec: generic walking enemy.  Record: +0Dh state (0 drop to floor, 1 alive, 0Ah dead),
 * +12h health, +2Ch score value, +2Eh contact damage, +2Ah move divider, +7 vx. */
void e_walker(int16_t hp, uint16_t f_first, uint16_t f_last, int16_t u14, int16_t u12, int16_t u10,
              int16_t u0e, int16_t u0c, int16_t anim, int16_t speed, int16_t u06)
{
    (void)u14; (void)u12; (void)u10; (void)u0e; (void)u0c; (void)u06;
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(0x2c) = (uint16_t)hp;
        RB(R_10) = 1;
        RW(R_0B) = f_first;
        RW(R_1F) = FRAME_W(RW(R_0B));
        RW(R_21) = FRAME_H(RW(R_0B));
        RB(0x12) = (uint8_t)hp;
        if (!e_solid_at((uint16_t)(RI(R_X) + (RW(R_1F) >> 1)), (uint16_t)(RI(R_Y) + RW(R_21)))) { RI(R_Y)++; return; }
        RB(0x0d) = 1; RB(0x2e) = 0x0a; RB(R_23) = 0;
        if (tp_random(2) == 1) { RW(7) = (uint16_t)-RI(7); RB(R_10) = 0; }
        return;
    }
    if (st == 1) {
        if (RW(0x28) == 0) {
            if (speed < 0) { RW(0x2a) = (uint16_t)-speed; RW(7) = 1; }
            else { RW(7) = (uint16_t)speed; RW(0x2a) = 0; }
            switch (RB(R_TYPE)) {
            case 0x05: RB(0x2e) = 5; break;
            case 0x0c: RB(0x2e) = 0x14; break;
            case 0x4d: RB(0x2e) = 0x14; break;
            case 0x4c: RB(0x2e) = 0x1e; break;
            }
            RW(0x28) = 1;
        }
        if (e_actor_touches_player()) e_hurt_player(RB(0x2e));
        if (e_walk(AFP(), 0) == 1) RI(R_Y) += 5;
        RB(R_11) = 0;
        uint16_t hit = e_actor_hit_by_shot();
        if (hit > 0 || RB(0x12) == 0) {
            e_sound(3, 0x40, 0, 0x0d);
            score += 10;
            RB(R_11) = 0xff;
            apply_shot_damage(a, (uint8_t)(hit >> 8));
            if (RSB(0x12) < 1) {
                score += 100;
                RB(0x0d) = 0x0a; RB(R_11) = 0;
                actor_explode(a);
                return;
            }
        }
        if (RI(0x2a) > 0) {
            if ((int32_t)RW(R_13) % (int32_t)RI(0x2a) == 0 && e_walk(AFP(), (int8_t)RB(7)))
                RW(7) = (uint16_t)-RI(7);
        } else if (e_walk(AFP(), (int8_t)RB(7))) RW(7) = (uint16_t)-RI(7);
        RB(R_10) = RI(7) < 0 ? 1 : 0;
        if ((int32_t)RW(R_13) % (int32_t)anim == 0) RW(R_0B)++;
        if ((int32_t)RW(R_0B) > (int32_t)f_last) RW(R_0B) = f_first;
        return;
    }
    if (st == 0x0a) {
        RB(R_23) = 1;
        if (!e_on_screen(AFP())) {
            RW(0x24)++;
            if (RW(0x24) == 0x64) { RB(0x0d) = 0; RI(R_Y) -= (int16_t)(RW(R_21) + 2); }
        }
    }
}

/* s0463_1e45: walking enemy that turns to attack (types 3, 4).  States: 0 init, 1 walk, 4 attack
 * animation (frame offsets from DS:076E), 3 dying fall, 0Ah dead (respawn after 100 frames off-screen). */
void e_brute(int16_t hp, uint16_t f_walk, uint16_t f_hit, uint16_t f_attack)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(7) = 1; RB(R_10) = 0; RW(R_0B) = f_walk; RB(0x12) = (uint8_t)hp;
        if (tp_random(2) == 1) { RW(7) = (uint16_t)-RI(7); RB(R_10) = RB(R_10) == 0; }
        RB(0x0d) = 1; RB(0x2e) = 0x14; RB(R_23) = 0;
        return;
    }
    if (st == 4 || st == 1) {
        if (st == 1) RB(R_23) = 0;
        if (e_actor_touches_player()) e_hurt_player10();
        if (st == 1 && e_walk(AFP(), 0) == 1) RI(R_Y) += 5;
        if (st == 1) RB(R_11) = 0;
        uint16_t hit = e_actor_hit_by_shot();
        if (hit > 0 || RB(0x12) == 0) {
            e_sound(3, 0x40, 0, 0x0d);
            score += 10;
            RW(R_0B) = f_hit;
            e_face_player();
            RB(R_11) = 0xff;
            apply_shot_damage(a, (uint8_t)(hit >> 8));
            if (RSB(0x12) < 1) {
                if (st == 4) { score += 100; e_sound(3, 0x40, 0, 5); }
                else { e_sound(3, 0x40, 0, 5); score += 100; }
                if (RW(0x26) == 0) e_spawn_actor(0x0b, RI(R_X), RI(R_Y), 0, 0);
                RB(0x0d) = 3; RB(R_10) = RB(R_10) == 0; RB(R_11) = 0; RW(R_0B) = 0x68;
            }
            return;
        }
        if (st == 4) {
            if (RW(R_13) % 3 != 0) return;
            RW(R_0B) = (uint16_t)(f_attack + W(0x76e + RW(0x24) * 2));
            RW(0x24)++;
            if (RI(0x24) > 8) { RW(R_0B) = f_walk; RB(0x0d) = 1; e_face_player(); }
            return;
        }
        if (tp_random(0x32) == 1) {
            if ((player_x > RI(R_X) && RB(R_10) != 0) || (player_x < RI(R_X) && RB(R_10) == 0)) {
                RB(0x0d) = 4; RW(0x24) = 1;
            }
        }
        if (e_walk(AFP(), (int8_t)RB(7))) RW(7) = (uint16_t)-RI(7);
        RB(R_10) = RI(7) < 0 ? 1 : 0;
        if (RW(R_13) % 4 == 0) RW(R_0B)++;
        if ((int32_t)RW(R_0B) > (int32_t)(int16_t)(f_walk + 3)) RW(R_0B) = f_walk;
        return;
    }
    if (st == 3) {
        if (RW(R_0B) <= 0x6e) RW(R_0B)++;
        if (RW(R_0B) > 0x6b) RI(R_Y)++;
        if (RW(R_0B) > 0x6e) {
            RW(0x2a)++;
            RI(R_Y) += RI(0x2a);
            if (e_solid_at((uint16_t)(RI(R_X) + (RW(R_1F) >> 1)), (uint16_t)(RI(R_Y) + RW(R_21)))) {
                RB(0x0d) = 0x0a; RW(0x24) = 0; RW(0x2a) = 0;
            }
        }
        return;
    }
    if (st == 0x0a && !e_on_screen(AFP())) {
        RW(0x24)++; RW(0x26) = 1;
        if (RW(0x24) == 0x64) {
            RB(0x0d) = 0;
            RI(R_Y) -= (int16_t)(RW(R_21) + 2);
            do { RI(R_Y)++; } while (e_walk(AFP(), 0) != 0);
        }
    }
}

/* s0463_1999: stationary enemy (type 0Eh).  Params: hp, first/last frame, anim rate, mirror.
 * Uses the global DS:99BC for the hit result. */
void e_static_enemy(int16_t hp, uint16_t f_first, uint16_t f_last, int16_t u0e, int16_t u0c,
                    int16_t anim, int16_t u08, uint8_t mirror)
{
    (void)u0e; (void)u0c; (void)u08;
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        if (!e_on_screen(AFP())) return;
        RB(R_10) = mirror; RW(R_0B) = f_first; RB(0x12) = (uint8_t)hp; RB(0x0d) = 1;
        return;
    }
    if (st != 1) return;
    if (RB(R_TYPE) == 0x0e) RB(0x2e) = 5;
    if (e_actor_touches_player()) e_hurt_player(RB(0x2e));
    W(0x99bc) = e_actor_hit_by_shot();
    if (W(0x99bc) > 0 || RB(0x12) == 0) {
        e_sound(3, 0x40, 0, 0x0d);
        score += 5;
        RB(R_11) = 0xff;
        apply_shot_damage(a, B(0x99bd));
        if (RSB(0x12) < 1) {
            score += 0x32;
            RB(R_TYPE) = 0; RB(R_11) = 0;
            actor_explode(a);
            return;
        }
    }
    if ((int32_t)RW(R_13) % (int32_t)anim == 0) RW(R_0B)++;
    if ((int32_t)RW(R_0B) > (int32_t)(int16_t)f_last) RW(R_0B) = f_first;
}

#define fg_map_ptr DW(0x3c42)
static void blast_debris(uint16_t a);

/* s0463_15ef: type 17h: crumbling block.  After 30 frames of player contact the foreground tile
 * under it becomes passable (FEh) and the block falls away. */
void e_crumble(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(R_X) &= 0xfff0; RW(R_Y) &= 0xfff0; RW(R_0B) = 0xe5; RW(0x26) = 0; RB(0x0d) = 1;
    } else if (st == 1) {
        if (e_on_screen(AFP()) && e_actor_touches_player()) {
            RW(0x26)++;
            if (RW(0x26) == 0x1e) {
                uint16_t idx = (uint16_t)((uint32_t)(RW(R_Y) >> 4) * W(0x8152) + (RW(R_X) >> 4));
                *LP((uint16_t)(fg_map_ptr >> 16), (uint16_t)((uint16_t)fg_map_ptr + idx)) = 0xfe;
                RB(0x0d) = 2;
            }
        }
    } else if (st == 2) {
        RI(R_Y) += 6;
        if (RW(R_13) % 2 == 0) {
            RW(R_0B)++;
            if (RW(R_0B) > 0xea) RB(R_TYPE) = 0;
        }
    }
}

/* s0463_18f3: type 0Ah: health pickup (+25, max 100) */
void e_health_pickup(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(0x2c) = tp_random(5); RW(R_0B) = (uint16_t)(RW(0x2c) + 0xeb); RB(0x0d) = 1; RW(0x24) = 0;
    } else if (st == 1 && e_on_screen(AFP())) {
        RW(R_0B) = (uint16_t)(RW(0x2c) + 0xeb);
        if (e_actor_touches_player()) {
            score += 5;
            health += 0x19;
            if (health > 0x64) health = 0x64;
            e_msg_start(((uint32_t)DSEG << 16) | 0x762, 2);
            RB(R_TYPE) = 0;
        }
    }
}

/* s0463_2e5d: shot type 07h: short animation (frames 2Ah..30h) */
void e_shot_puff(void)
{
    uint16_t a = SHOT(actor_iter);
    if (RB(0x0d) == 0) { RW(R_0B) = 0x2a; RB(0x0d) = 1; }
    else if (RB(0x0d) == 1) { RW(R_0B)++; if (RW(R_0B) > 0x30) RB(R_TYPE) = 0; }
}

/* s0463_330a: type 18h: explosion animation (frames 111h..117h); removed at once if off-screen */
void e_explosion(void)
{
    uint16_t a = REC();
    if (RB(0x0d) == 0) {
        if (!e_on_screen(AFP())) RB(R_TYPE) = 0;
        RW(R_0B) = 0x111; RB(0x0d) = 1;
    } else if (RB(0x0d) == 1) { RW(R_0B)++; if (RW(R_0B) > 0x117) RB(R_TYPE) = 0; }
}

/* s0463_b033: set up a Bresenham line from the record position to (tx, ty) in rec+15h:
 * +0 sx, +2 sy, +4 |dx|, +6 |dy|, +8 error */
void e_line_init(uint32_t recp, int16_t tx, int16_t ty)
{
    uint8_t *r = FP(recp);
    int16_t *l = (int16_t *)(r + 0x15);
    l[2] = (int16_t)(tx - *(int16_t *)(r + 1));
    l[3] = (int16_t)(ty - *(int16_t *)(r + 3));
    l[0] = 1; l[1] = 1;
    if (l[2] < 0) { l[0] = -1; l[2] = (int16_t)-l[2]; }
    if (l[3] < 0) { l[1] = -1; l[3] = (int16_t)-l[3]; }
    if (l[2] >= l[3]) l[4] = (int16_t)((uint16_t)l[3] >> 1);
    else l[4] = (int16_t)((uint16_t)l[2] >> 1);
}

/* s0463_b0cb: advance the record along its line by `speed` (one major-axis step of size speed) */
void e_line_step(uint32_t recp, uint16_t speed)
{
    uint8_t *r = FP(recp);
    int16_t *l = (int16_t *)(r + 0x15);
    int16_t *x = (int16_t *)(r + 1), *y = (int16_t *)(r + 3);
    if (l[2] >= l[3]) {
        *x += (int16_t)(l[0] * speed);
        l[4] = (int16_t)(l[4] + l[3]);
        if (l[4] >= l[2]) { l[4] = (int16_t)(l[4] - l[2]); *y += (int16_t)(l[1] * speed); }
    } else {
        *y += (int16_t)(l[1] * speed);
        l[4] = (int16_t)(l[4] + l[2]);
        if (l[4] >= l[3]) { l[4] = (int16_t)(l[4] - l[3]); *x += (int16_t)(l[0] * speed); }
    }
}

static uint8_t *fg_cell(uint16_t x, uint16_t y)
{
    uint16_t idx = (uint16_t)((uint32_t)(y >> 4) * W(0x8152) + (x >> 4));
    return LP((uint16_t)(fg_map_ptr >> 16), (uint16_t)((uint16_t)fg_map_ptr + idx));
}

/* s0463_16da: type 2Bh: destructible wall block.  When destroyed it clears its map cell and, if
 * +2Ch gives a direction (1 right, 2 down, 3 left), moves on to the next cell (chain reaction). */
void e_breakable(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RB(R_23) = 1; RW(R_X) &= 0xfff0; RW(R_Y) &= 0xfff0; RW(R_0B) = 0xe5; RB(0x0d) = 1; RB(0x12) = 0x0a;
        return;
    }
    if (st != 1) return;
    W(0x99bc) = e_actor_hit_by_shot();
    if (!(W(0x99bc) > 0 || RB(0x12) == 0)) return;
    RB(0x12) -= B(0x99bd);
    if (RSB(0x12) >= 1) return;
    score += 10;
    e_sound(3, 0x40, (uint8_t)-4, 8);
    e_spawn_actor(0x30, (int16_t)(RI(R_X) - 0x14), RI(R_Y), 0, 9);
    e_spawn_actor(0x30, (int16_t)(RI(R_X) + 0x14), RI(R_Y), 0, 9);
    *fg_cell(RW(R_X), RW(R_Y)) = 0xfe;
    switch (RW(0x2c)) {
    case 1: if (*fg_cell((uint16_t)(RW(R_X) + 0x10), RW(R_Y)) != 0xfe) { RW(R_X) += 0x10; RB(0x12) = 0x0a; } else RB(R_TYPE) = 0; break;
    case 2: if (*fg_cell(RW(R_X), (uint16_t)(RW(R_Y) + 0x10)) != 0xfe) { RW(R_Y) += 0x10; RB(0x12) = 0x0a; } else RB(R_TYPE) = 0; break;
    case 3: if (*fg_cell((uint16_t)(RW(R_X) - 0x10), RW(R_Y)) != 0xfe) { RW(R_X) -= 0x10; RB(0x12) = 0x0a; } else RB(R_TYPE) = 0; break;
    default: RB(R_TYPE) = 0;
    }
}

/* s0463_2eb6: shot type 37h: settle on the surface at (x+12, y+30), then animate 150h..157h */
void e_shot_splash(void)
{
    uint16_t a = SHOT(actor_iter);
    if (RB(0x0d) == 0) {
        if (e_solid_at((uint16_t)(RW(R_X) + 0x0c), (uint16_t)(RW(R_Y) + 0x1e)))
            while (e_solid_at((uint16_t)(RW(R_X) + 0x0c), (uint16_t)(RW(R_Y) + 0x1e))) RI(R_Y)--;
        else
            while (!e_solid_at((uint16_t)(RW(R_X) + 0x0c), (uint16_t)(RW(R_Y) + 0x1e))) RI(R_Y)++;
        RW(R_0B) = 0x150; RB(0x0d) = 1;
    } else if (RB(0x0d) == 1) { RW(R_0B)++; if (RW(R_0B) > 0x157) RB(R_TYPE) = 0; }
}

/* s0463_1cc3 reads two locals before writing them (stack garbage left by the previous call at
 * the same depth).  Modelled as statics holding the previous values; tests may set them. */
int16_t e_1cc3_prev_dx, e_1cc3_prev_dy;

/* s0463_1cc3: shot type 10h: scatter missile flying towards a random point, leaving a trail
 * (actor 34h); removed off-screen or more than 200 px from the player. */
void e_shot_scatter(void)
{
    uint16_t a = SHOT(actor_iter);
    if (RB(0x0d) == 0) {
        RW(R_0B) = 0x36;
        int16_t vx = (int16_t)((int16_t)(0x32 - tp_random(0x64)) * 0x258);
        if (e_1cc3_prev_dx == 0 && vx != 0) vx = (int16_t)-vx;
        int16_t vy = (int16_t)((int16_t)(0x32 - tp_random(0x64)) * 0x258);
        if (e_1cc3_prev_dy == 0 && vy != 0) vy = (int16_t)-vy;
        e_1cc3_prev_dx = vx; e_1cc3_prev_dy = vy;
        e_line_init(AFP(), (int16_t)(RI(R_X) + vx), (int16_t)(RI(R_Y) + vy));
        RB(0x0d) = 1; RB(R_23) = 1;
        return;
    }
    if (RB(0x0d) != 1) return;
    e_spawn_actor(0x34, RI(R_X), RI(R_Y), 0, 0);
    int16_t d = (int16_t)(RI(R_X) - player_x); if (d < 0) d = (int16_t)-d;
    if (!e_on_screen(AFP()) || d > 0xc8) { RB(R_TYPE) = 0; return; }
    RW(R_0B) ^= 1;
    e_line_step(AFP(), 0x0f);
}

/* s0463_3d7f: type 11h: periodic hazard (jet).  Idle 50 frames, then animates through frames
 * from DS:083E; contact during the first frames burns the player. */
void e_jet_hazard(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        if (!e_on_screen(AFP())) return;
        RW(R_0B) = 0xdb; RW(0x24) = 0; RW(0x26) = 1; RB(0x0d) = 1; RB(R_23) = 1; RB(0x2e) = 5;
        return;
    }
    if (st != 1) return;
    RW(0x24)++;
    if (RI(0x24) < 0x32) return;
    if (e_actor_touches_player()) {
        B(0x98ab) = 1;
        if (RI(0x26) < 7) {
            e_sound(2, 0x40, 5, 4);
            PL_B(R_11) = 0x64; player_y -= 0x10; invuln = 0x14; player_state = 7;
            if (health > 0) health -= (int16_t)((int16_t)(difficulty * 10) / 100 + 10);
        }
    }
    RB(R_23) = 0;
    if (RW(R_13) % 2 != 0) return;
    RW(R_0B) = W(0x83e + RW(0x26) * 2);
    RW(0x26)++;
    if (RI(0x26) > 0x0e) { RW(0x24) = 0; RW(0x26) = 1; RW(R_0B) = 0xdb; RB(R_23) = 1; }
}

/* s0463_3e9a: type 1Dh: spawns actor 1Fh every +26h frames (animated frames 24h..26h) */
void e_spawner_1d(void)
{
    uint16_t a = REC();
    if (RB(0x0d) == 0) {
        if (!e_on_screen(AFP())) return;
        RW(R_0B) = 0x24; RW(0x24) = 0; RB(0x0d) = 1; RW(0x26) = 5; RW(0x28) = 2;
        return;
    }
    if (RB(0x0d) != 1) return;
    RW(0x24)++;
    if (RW(0x24) == RW(0x26)) { e_spawn_actor(0x1f, RI(R_X), RI(R_Y), 0, actor_iter); RW(0x24) = 0; }
    if (RW(R_13) % 2 != 0) { RW(R_0B)++; if (RW(R_0B) > 0x26) RW(R_0B) = 0x24; }
}

/* s0463_4111: type 1Eh: invisible spawner of actor 20h every +26h frames */
void e_spawner_1e(void)
{
    uint16_t a = REC();
    if (RB(0x0d) == 0) {
        if (!e_on_screen(AFP())) return;
        RW(R_0B) = 0xdb; RW(0x24) = 0; RB(R_10) = 1; RB(0x0d) = 1; RB(R_23) = 1; RW(0x26) = 5; RW(0x28) = 2;
        return;
    }
    if (RB(0x0d) != 1) return;
    RW(0x24)++;
    if (RI(0x24) >= RI(0x26)) { e_spawn_actor(0x20, RI(R_X), RI(R_Y), 0, actor_iter); RW(0x24) = 0; }
}

/* s0463_4e38: type 23h: lever, switched by touching it while firing (player +2Ah == 10) */
void e_lever(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) { RW(R_0B) = 0xdf; RB(0x0d) = 1; }
    else if (st == 1) {
        RW(R_0B) = 0xdf;
        if (e_actor_touches_player() && PL_W(0x2a) == 0x0a) { e_sound(2, 0x40, 0x14, 0x0a); RB(0x0d) = 2; }
    } else if (st == 2) RW(R_0B) = 0xe0;
}

/* s0463_4fdc: type 2Fh: access code pickup (enables the exit lift: DS:98AD = 1) */
void e_access_code(void)
{
    uint16_t a = REC();
    if (RB(0x0d) == 0) {
        if (!e_on_screen(AFP())) return;
        RW(R_0B) = 0x11c; RB(0x0d) = 1;
        return;
    }
    if (RB(0x0d) != 1) return;
    if (e_actor_touches_player()) {
        tp_strstore(0x98ba, "You found the Access Code^Now make your way to the lift.", 0xff);
        RB(R_TYPE) = 0;
        B(0x98ad) = 1;
    }
    RW(R_0B)++;
    if (RW(R_0B) > 0x12f) RW(R_0B) = 0x11c;
}

/* s0463_5bcc: type 28h: short animation (159h, then frames from DS:08A2), removed afterwards */
void e_anim_28(void)
{
    uint16_t a = REC();
    if (RB(0x0d) == 0) {
        if (!e_on_screen(AFP())) RB(R_TYPE) = 0;
        RW(R_0B) = 0x159; RB(0x0d) = 1; RW(0x24) = 1;
    } else if (RB(0x0d) == 1 && RW(R_13) % 2 == 0) {
        RW(R_0B) = W(0x8a2 + RW(0x24) * 2);
        RW(0x24)++;
        if (RI(0x24) > 3) RB(R_TYPE) = 0;
    }
}

/* s0463_5c5b: type 29h: lift/door indicator; reports its id (+24h) in DS:0550 while touched */
void e_indicator(void)
{
    uint16_t a = REC();
    RB(R_10) = 0;
    if (RB(0x0d) == 0) { RW(R_0B) = (uint16_t)(RW(0x24) + 0x143); RB(0x0d) = 1; }
    else if (RB(0x0d) == 1) {
        RW(R_0B) = (uint16_t)(RW(0x24) + 0x143);
        if (e_actor_touches_player()) W(0x0550) = RW(0x24);
    }
}

/* s0463_5d8f: type 2Ch: hidden marker */
void e_marker(void)
{
    uint16_t a = REC();
    if (RB(0x0d) == 0) { RW(R_0B) = 0x10c; RB(R_23) = 1; }
}

/* s0463_5db5: type 2Dh: rising splash/bubble (frames 10Ch..110h, 3 px up per frame) */
void e_bubble(void)
{
    uint16_t a = REC();
    if (RB(0x0d) == 0) { RW(R_0B) = 0x10c; RB(0x0d) = 1; }
    else if (RB(0x0d) == 1) {
        if (RW(R_13) % 2 == 0) RW(R_0B)++;
        RI(R_Y) -= 3;
        if (RW(R_0B) > 0x110) RB(R_TYPE) = 0;
    }
}

/* s0463_54ea: shot type 33h (weapon 2): thrown in the player's facing direction */
void e_shot_throw(void)
{
    uint16_t a = SHOT(actor_iter);
    if (RB(0x0d) == 0) {
        RW(R_0B) = 0x38; RB(0x0d) = 1;
        if (PL_B(R_10)) { RW(0x24) = 0xffff; RB(R_10) = 1; RI(R_X) -= 0x0a; }
        else { RW(0x24) = 1; RB(R_10) = 0; RI(R_X) += 0x0f; }
        RI(R_Y) += 7;
        if (PL_W(0x26) == 5) RI(R_Y) += 5;
        return;
    }
    if (RB(0x0d) != 1) return;
    if (RW(R_0B) < 0x3a) RW(R_0B)++;
    if (RW(R_0B) == 0x39) { e_sound(3, 0x40, 5, 0x0c); RI(R_Y) += 2; }
    if (RW(R_0B) > 0x39) RI(R_X) += (int16_t)(RI(0x24) * 0x14);
    if (!e_on_screen(AFP())) RB(R_TYPE) = 0;
}

/* s0463_632e: type 31h: invisible shootable trigger.  Quirk: subtracts the hitting shot's slot
 * number (low byte of the hit result), not its damage. */
void e_shoot_trigger(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        if (!e_on_screen(AFP())) return;
        RW(R_0B) = 0xffff; RW(0x24) = 0; RW(R_1F) = 0x10; RW(R_21) = 0x10; RB(0x0d) = 1; RB(R_23) = 1;
    } else if (st == 1) {
        W(0x99bc) = e_actor_hit_by_shot();
        if (W(0x99bc) > 0) {
            e_sound(3, 0x40, 0, 0x0d);
            RB(0x12) -= B(0x99bc);
            if (RSB(0x12) < 0) RB(0x0d) = 2;
        }
    } else if (st == 2) RB(R_TYPE) = 0;
}

/* s0463_63ce: type 32h: touch trigger zone */
void e_touch_trigger(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        if (!e_on_screen(AFP())) return;
        RW(R_0B) = 0xffff; RW(0x24) = 0; RW(R_1F) = 0x10; RW(R_21) = 0x10; RB(0x0d) = 1; RB(R_23) = 1;
    } else if (st == 1) { if (e_actor_touches_player()) RB(0x0d) = 2; }
    else if (st == 2) RB(R_TYPE) = 0;
}

/* s0463_4eb8: type 24h: floppy disk with a story message (Pascal string at +2Fh). */
void e_disk(void)
{
    uint16_t a = REC();
    if (RB(0x0d) == 0) {
        if (!e_on_screen(AFP())) return;
        RW(R_0B) = 0x11c; RB(0x0d) = 1;
        uint8_t num[256], msg[256];
        tp_str_long(actor_iter, SCRATCH(0), 0xff);
        memcpy(num, FP(SCRATCH(0)), 256);
        tp_pstr_store(AFP() + 0x2f, num, 0x50);
        const char *pre = "I'm sprite number ";
        size_t lp = strlen(pre), ln = RB(0x2f);
        size_t n = lp + ln; if (n > 255) n = 255;
        msg[0] = (uint8_t)n; memcpy(msg + 1, pre, lp); memcpy(msg + 1 + lp, DSP(a + 0x30), n - lp);
        tp_pstr_store(AFP() + 0x2f, msg, 0x50);
        return;
    }
    if (RB(0x0d) != 1) return;
    if (e_actor_touches_player()) {
        score += 0x32;
        e_msg_start(((uint32_t)DSEG << 16) | 0x574, 3);
        tp_pstr_store(((uint32_t)DSEG << 16) | 0x98ba, DSP(a + 0x2f), 0xff);
        RB(R_TYPE) = 0;
    }
    RW(R_0B)++;
    if (RW(R_0B) > 0x12f) RW(R_0B) = 0x11c;
}

/* s0463_5cd6: type 2Ah: exit lift.  Entered by pressing Up (player +2Ch == 100) once every captive
 * is rescued (DS:9896 == 0); then animates and sets level-complete (DS:054D). */
void e_exit_lift(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) { RW(R_0B) = 0x15c; RB(0x0d) = 1; }
    else if (st == 1) {
        if (e_actor_touches_player() && PL_W(0x2c) == 0x64) {
            if (W(0x9896) > 0) {
                if (B(0x98ba) == 0) {
                    e_msg_start(((uint32_t)DSEG << 16) | 0x574, 3);
                    tp_strstore(0x98ba, "You haven't rescued everybody!", 0xff);
                }
                player_state = 0;
            } else { W(0x0550) = 0x100; RB(0x0d) = 3; }
        }
    } else if (st == 3) {
        W(0x0550) = 0x100;
        if (RW(R_13) % 2 == 0) {
            RW(R_0B)++;
            if (RW(R_0B) > 0x160) B(0x054d) = 1;
        }
    }
}

/* s0463_5e12: shot type 2Eh (weapon 5): bomb.  Falls to the floor, ticks 5 cycles, then explodes
 * over 11 frames: screen flash + camera shake, fire shots (37h) scattered around it. */
void e_shot_bomb(void)
{
    uint16_t a = SHOT(actor_iter);
    uint8_t st = RB(0x0d);
    if (st == 0) {
        if (!e_solid_at(RW(R_X), (uint16_t)(RW(R_Y) + 0x11))) {
            RI(R_Y) += RI(0x26); RW(0x26)++;
            while (e_solid_at(RW(R_X), (uint16_t)(RW(R_Y) + 0x11))) RI(R_Y)--;
            RI(R_Y)++;                                   /* also when still in the air */
        } else RB(0x0d) = 1;
        RW(R_0B) = 0x14a;
    } else if (st == 1) {
        RW(R_0B)++;
        if (RW(R_0B) == 0x150) {
            RW(R_0B) = 0x14a; RW(0x24)++;
            if (RW(0x24) == 5) { RB(0x0d) = 3; RW(0x26) = 0; RB(R_23) = 1; }
        }
    } else if (st == 3) {
        if (RI(0x26) > 0x0a) RB(R_TYPE) = 0;
        if (RW(0x26) == 0) { g_flash(); cam_y -= 2; }
        if (RW(0x26) == 1) cam_y += 2;
        e_sound(2, 0x40, (uint8_t)-0x0a, 8);
        uint16_t r = tp_random(0xc8);
        e_spawn_shot(0x37, (int16_t)(RI(R_X) + 0x64 - r), (int16_t)(RI(R_Y) - 0x0d), 0, 0, 0x7f);
        RW(0x26)++;
    }
}

/* s0463_29d7: type 14h: falling rock (hurts 5 +- 5*difficulty/100; shootable) */
void e_rock(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) { RW(R_0B) = 0xd4; RB(0x0d) = 1; RB(0x2e) = 5; return; }
    if (st == 1) {
        if (e_actor_touches_player()) {
            PL_B(R_11) = 0xff; invuln = 0x0a;
            e_sound(3, 0x40, 5, 4);
            if (health > 0) health -= (int16_t)((int16_t)(difficulty * 5) / 100 + 5);
        }
        W(0x99bc) = e_actor_hit_by_shot();
        if (W(0x99bc) > 0) {
            score += 5;  /* rock */
            RB(R_TYPE) = 0; RB(R_11) = 0;
            e_spawn_actor(0x18, (int16_t)(RI(R_X) + (RW(R_1F) >> 1) - 0x18), (int16_t)(RI(R_Y) + (RW(R_21) >> 1) - 0x13), 0, 0);
            e_sound(3, 0x40, (uint8_t)-0x0a, 5);
            return;
        }
        RI(R_Y) += 3;
        if (e_solid_at((uint16_t)(RI(R_X) + (RW(R_1F) >> 1)), (uint16_t)(RI(R_Y) + RW(R_21)))) {
            RW(R_0B)++; RI(R_X) -= 3; RB(0x0d) = 3;
        } else if (!e_on_screen(AFP())) RB(R_TYPE) = 0;
        return;
    }
    if (st == 3 && RW(R_13) % 5 == 0) RB(R_TYPE) = 0;
}

/* s0463_3804 / s0463_3992: captives (types 1Bh, 4Bh).  Rescued on contact: full health, +1000,
 * counters 9894h++ / 9896h--, message sequence; then a rescue animation and removal. */
static void captive(uint16_t f_base, int byte_table, uint16_t anim_tab, uint16_t msg_tab, int random_init)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
#define FACE() (RB(R_10) = RI(R_X) > player_x ? 1 : 0)
    if (st == 0) {
        if (!e_on_screen(AFP())) return;
        FACE();
        RW(R_0B) = random_init ? (uint16_t)(tp_random(3) + f_base) : f_base;
        RB(0x0d) = 1;
        return;
    }
    if (st == 1) {
        if (e_actor_touches_player()) {
            health = 0x64; score += 0x3e8;
            e_sound(3, 0x40, 0, 9);
            RB(0x0d) = 3; RW(0x24) = 1;
            W(0x9894)++; W(0x9896)--;
            e_msg_start(((uint32_t)DSEG << 16) | msg_tab, 6);
        }
        if (RW(R_13) % 3 != 0) return;
        FACE();
        RW(R_0B) = (uint16_t)(tp_random(3) + f_base);
        return;
    }
    if (st == 3) {
        if (RI(0x24) < 9 && RW(R_13) % 3 != 0) return;
        FACE();
        RW(R_0B) = byte_table ? B(anim_tab + RW(0x24)) : W(anim_tab + RW(0x24) * 2);
        RW(0x24)++;
        if (RI(0x24) > 0x10) {
            if (W(0x9896) == 0) {
                e_msg_start(((uint32_t)DSEG << 16) | 0x574, 3);
                tp_strstore(0x98ba, "Now make your way to the elevator.", 0xff);
            }
            RB(R_TYPE) = 0;
        }
    }
#undef FACE
}
void e_captive_1b(void) { captive(0x80, 1, 0x781, 0x792, 1); }
void e_captive_4b(void) { captive(0x1bf, 0, 0x7ba, 0x7dc, 0); }

/* s0463_3f4f: type 1Fh: horizontal projectile from spawner +0Eh (direction from the parent's
 * mirror flag, speed from parent +28h).  Removed when it re-enters a wall after flying free,
 * off-screen, or on hitting the player (40 +- 40*difficulty/100 damage). */
void e_proj_h(void)
{
    uint16_t a = REC();
    if (RB(0x0d) == 0) {
        uint16_t p = ACT(RW(0x0e));
        RW(R_0B) = 0x3d;
        RW(7) = (uint16_t)(B(p + R_10) * 2 - 1);
        RB(R_10) = B(p + R_10);
        RB(0x2e) = 0x80;
        RW(7) = (uint16_t)-RI(7);
        RB(R_10) = RB(R_10) == 0;
        RB(0x0d) = 1; RW(0x2c) = 0;
        return;
    }
    if (RB(0x0d) != 1) return;
    RI(R_X) += (int16_t)(RW(7) * W(ACT(RW(0x0e)) + 0x28));
    RW(R_0B)++; if (RW(R_0B) > 0x40) RW(R_0B) = 0x3d;
    uint16_t yc = (uint16_t)(RI(R_Y) + (RW(R_21) >> 1));
    int s1 = e_solid_at(RW(R_X), yc), s2;
    if (!s1 && !e_solid_at((uint16_t)(RI(R_X) + RW(R_1F)), yc)) RW(0x2c) = 1;
    if (e_solid_at(RW(R_X), yc) && (s2 = e_solid_at((uint16_t)(RI(R_X) + RW(R_1F)), yc)) && RW(0x2c) == 1) RB(R_TYPE) = 0;
    (void)s2;
    if (!e_on_screen(AFP())) RB(R_TYPE) = 0;
    if (e_actor_touches_player()) {
        PL_B(R_11) = 0xff; RB(R_TYPE) = 0;
        if (health > 0) health -= (int16_t)((int16_t)(difficulty * 0x28) / 100 + 0x28);
    }
}

/* s0463_41ac: type 20h: vertical projectile (as 1Fh but along y; 20 damage).  Original bug: the
 * "re-entered a wall" branch sets +2Ch = 1 instead of removing the projectile. */
void e_proj_v(void)
{
    uint16_t a = REC();
    if (RB(0x0d) == 0) {
        uint16_t p = ACT(RW(0x0e));
        RW(R_0B) = 0x41;
        RW(9) = (uint16_t)(B(p + R_10) * 2 - 1);
        RB(R_10) = B(p + R_10);
        RB(0x0d) = 1; RW(0x2c) = 0;
        return;
    }
    if (RB(0x0d) != 1) return;
    RI(R_Y) += (int16_t)(RW(9) * W(ACT(RW(0x0e)) + 0x28));
    RW(R_0B)++; if (RW(R_0B) > 0x44) RW(R_0B) = 0x41;
    uint16_t xc = (uint16_t)(RI(R_X) + (RW(R_1F) >> 1));
    if (!e_solid_at(xc, RW(R_Y)) && !e_solid_at(xc, (uint16_t)(RI(R_Y) + RW(R_21)))) RW(0x2c) = 1;
    if (e_solid_at(xc, RW(R_Y)) && e_solid_at(xc, (uint16_t)(RI(R_Y) + RW(R_21))) && RW(0x2c) == 1) RW(0x2c) = 1;
    if (!e_on_screen(AFP())) RB(R_TYPE) = 0;
    if (e_actor_touches_player()) {
        PL_B(R_11) = 0xff;
        if (health > 0) health -= (int16_t)((int16_t)(difficulty * 0x14) / 100 + 0x14);
    }
}

/* s0463_5f57 / s0463_6161: debris (30h) and sparks (3Ch).  Gravity is +0Eh, i.e. the spawn call's
 * "minimum slot" argument.  Random launch, tumbling animation, removed after 70 frames. */
static void particle(int debris)
{
    uint16_t a = REC();
    int16_t grav = RI(0x0e);
    if (RB(0x0d) == 0) {
        RW(0x26) = 1; RW(0x2c) = 0; RB(0x0d) = 1;
        RW(7) = (uint16_t)(tp_random(8) - 4);
        RB(R_10) = RI(7) < 0 ? 1 : 0;
        RW(9) = (uint16_t)(0x10 - tp_random(0xa0));
        if (debris && RI(9) == 0) RW(9) = 0xfff0;
        RW(0x24) = 0; RW(0x28) = 0;
        RW(R_0B) = debris ? (RI(7) == 0 ? 0x16a : 0x162) : 0x16f;
        return;
    }
    if (RB(0x0d) != 1) return;
    RW(0x28)++;
    RI(R_Y) += (int16_t)(RI(9) / 12);
    int16_t n = RI(7) < 0 ? (int16_t)-RI(7) : RI(7);
    if (RI(7) < 0) { for (int16_t k = 1; k <= n; k++) RI(R_X) -= 2; }
    else if (RI(7) > 0) { for (int16_t k = 1; k <= n; k++) RI(R_X) += 2; }
    RI(9) += grav;
    if (RI(0x28) > 0x46 || !e_on_screen(AFP())) RB(R_TYPE) = 0;
    if (RI(9) > 0xf0) RW(9) = 0xf0;
    if (RI(9) < -0xf0) RW(9) = 0xff10;
    if (RI(7) > 0xf0) RW(7) = 0xf0;
    if (RI(7) < -0xf0) RW(7) = 0xff10;
    if (RI(7) <= 0) RW(0x2c)++;
    if (RI(7) > 0) RW(0x2c)--;
    if (RI(0x2c) < 0) RW(0x2c) = 5;
    if (RI(0x2c) > 5) RW(0x2c) = 0;
    if (debris) RW(R_0B) = (uint16_t)(RW(0x2c) + (RW(R_0B) > 0x167 ? 0x168 : 0x162));
    else RW(R_0B) = (uint16_t)(RW(0x2c) + 0x16f);
}
void e_debris(void) { particle(1); }
void e_spark(void) { particle(0); }

/* s0463_2f75: type 0Bh: bouncing credit coin dropped by enemies.  Collected for +5 credits
 * (DS:989A) and +1 score; flashes after 130 frames, vanishes (sparkle 28h) after 150. */
void e_coin(void)
{
    uint16_t a = REC();
    const int16_t g = 0x0c;
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(0x26) = 1; RW(R_0B) = 0xf5; RB(0x0d) = 1; RW(7) = 0;
        RW(9) = (uint16_t)-tp_random(0x10);
        RW(0x24) = 0; RW(0x28) = 0;
        return;
    }
    if (st == 1) {
        RW(0x28)++;
        RI(R_Y) += (int16_t)(RI(9) / 16);
        if (RI(7) < 0) {
            int16_t n = (int16_t)-RI(7);
            for (int16_t k = 1; k <= n; k++) if (!e_solid_at(RW(R_X), (uint16_t)(RI(R_Y) + 3))) RI(R_X)--;
            RI(R_X)--;
        } else if (RI(7) > 0) {
            int16_t n = RI(7);
            for (int16_t k = 1; k <= n; k++) if (!e_solid_at(RW(R_X), (uint16_t)(RI(R_Y) + 3))) RI(R_X)++;
            RI(R_X)++;
        }
        if (RI(9) > 0 && e_solid_at((uint16_t)(RI(R_X) + (RW(R_1F) >> 1)), (uint16_t)(RI(R_Y) + 0x0a))) {
            RI(R_Y) -= (int16_t)(RI(9) / 16);
            RW(9) = (uint16_t)((int16_t)(uint16_t)((uint16_t)-RI(9) * (uint16_t)g) / 16);
            RW(0x24)++;
            if (RI(0x24) < 5) e_sound(3, 0x40, 0, 1);
        }
        if (RI(9) < 0 && e_solid_at((uint16_t)(RI(R_X) + (RW(R_1F) >> 1)), RW(R_Y))) {
            RI(R_Y) -= (int16_t)(RI(9) / 16);
            RW(9) = (uint16_t)-RI(9);
            if (RI(0x24) < 5) e_sound(3, 0x40, 0, 1);
        }
        if (RI(7) < 0 && e_solid_at(RW(R_X), (uint16_t)(RI(R_Y) + 3))) {
            RW(7) = (uint16_t)-RI(7);
            if (RI(0x24) < 5) e_sound(3, 0x40, 0, 1);
        }
        if (RI(7) > 0 && e_solid_at((uint16_t)(RI(R_X) + RW(R_1F)), (uint16_t)(RI(R_Y) + 3))) {
            RW(7) = (uint16_t)-RI(7);
            if (RI(0x24) < 5) e_sound(3, 0x40, 0, 1);
        }
        RI(9) += g;
        if (RI(0x24) > 2) RW(7) = 0;
        RB(R_11) = RI(0x28) > 0x82 ? 0xff : 0;
        if (RI(0x28) > 0x96) {
            e_spawn_actor(0x28, (int16_t)(RI(R_X) + 3), (int16_t)(RI(R_Y) + 3), 0, 0);
            RB(R_TYPE) = 0;
        }
        if (RI(9) > 0xf0) RW(9) = 0xf0;
        if (RI(9) < -0xf0) RW(9) = 0xff10;
        if (RI(7) > 0xf0) RW(7) = 0xf0;
        if (RI(7) < -0xf0) RW(7) = 0xff10;
        RW(R_0B)++; if (RW(R_0B) > 0xf9) RW(R_0B) = 0xf5;
        if (e_actor_touches_player()) {
            e_sound(3, 0x40, 0, 2);
            W(0x989a) += 5; score += 1;
            RB(0x0d) = 2;
        }
        return;
    }
    if (st == 2) {
        RI(R_Y) -= 5;
        if (!e_on_screen(AFP())) RB(R_TYPE) = 0;
        RW(R_0B)++; if (RW(R_0B) > 0xf9) RW(R_0B) = 0xf5;
    }
}

/* contact burn without knockback (5 +- 5*difficulty/100), used by rock-type hazards */
static void hurt_player5(void)
{
    PL_B(R_11) = 0xff; invuln = 0x0a;
    e_sound(3, 0x40, 5, 4);
    if (health > 0) health -= (int16_t)((int16_t)(difficulty * 5) / 100 + 5);
}

/* s0463_2722: type 13h: ceiling creature dropping rocks (14h) every +26h frames */
void e_rock_dropper(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        if (!e_on_screen(AFP())) return;
        RW(R_0B) = 0xcd; RB(0x2e) = 5; RB(0x0d) = 1;
        return;
    }
    if (st != 1) return;
    if (RW(0x2c) == 0) { RW(0x2c) = 1; RB(0x12) = 5; }
    if (e_actor_touches_player()) hurt_player5();
    W(0x99bc) = e_actor_hit_by_shot();
    if (W(0x99bc) > 0 || RB(0x12) == 0) {
        score += 5;
        e_sound(3, 0x40, 0, 0x0d);
        RB(R_11) = 0xff;
        apply_shot_damage(a, B(0x99bd));
        if (RSB(0x12) < 1) {
            score += 10;
            RB(R_TYPE) = 0; RB(R_11) = 0;
            e_spawn_actor(0x18, (int16_t)(RI(R_X) + (RW(R_1F) >> 1) - 0x18), (int16_t)(RI(R_Y) + (RW(R_21) >> 1) - 0x13), 0, 0);
            e_sound(3, 0x40, (uint8_t)-0x0a, 5);
            for (int k = 0; k < 2; k++) {
                uint16_t rx = tp_random(RW(R_1F)); uint16_t ry = tp_random(RW(R_21));
                e_spawn_actor(0x3c, (int16_t)(RI(R_X) + rx), (int16_t)(RI(R_Y) + ry), 0, 0x0b);
            }
            score += 0x96;
            return;
        }
    }
    RW(0x24)++;
    if (RI(0x24) < RI(0x26)) return;
    if (RW(R_13) % 5 != 0) return;
    RW(R_0B)++;
    if (RW(R_0B) == 0xd0) e_spawn_actor(0x14, (int16_t)(RI(R_X) + 3), (int16_t)(RI(R_Y) + 0x1e), 0, actor_iter);
    else if (RW(R_0B) > 0xd3) { RW(R_0B) = 0xcd; RW(0x24) = 0; }
}

/* knockback hit with damage d +- d*difficulty/100 (sound 4, p1=2), used by several walkers */
static void hurt_player_kb(int16_t d)
{
    e_sound(2, 0x40, 5, 4);
    PL_B(R_11) = 0xff; player_y -= 4; player_state = 7; invuln = 0x0a;
    if (health > 0) health -= (int16_t)((int16_t)(difficulty * d) / 100 + d);
}

/* s0463_2381: type 12h: dormant creature; hatches when touched (state 6), then walks at 2x vx. */
void e_hatcher(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RB(0x12) = 0x32;
        RW(R_0B) = (RW(R_13) % 0x32 < 0x19) ? 0xb8 : 0xb9;
        if (e_actor_touches_player()) { RW(R_0B) = 0xb9; RB(0x0d) = 6; }
        return;
    }
    if (st == 6) {
        if (RW(R_13) % 4 != 0) return;
        RW(R_0B)++;
        if (RW(R_0B) > 0xbf) { RW(7) = 1; RB(R_10) = 0; RB(0x0d) = 1; RB(0x12) = 0x28; RB(0x2e) = 0x0a; }
        return;
    }
    if (st != 1) return;
    if (e_actor_touches_player()) hurt_player_kb(0x1e);
    RB(R_11) = 0;
    W(0x99bc) = 0;
    W(0x99bc) = e_actor_hit_by_shot();
    if (W(0x99bc) > 0 || RB(0x12) == 0) {
        score += 10;
        e_sound(3, 0x40, 0, 0x0d);
        RB(R_11) = 0xff;
        apply_shot_damage(a, B(0x99bd));
        if (RSB(0x12) < 1) {
            score += 100;
            RB(R_TYPE) = 0; RB(R_11) = 0;
            actor_debris(a);
            score += 0xc8;
            return;
        }
    }
    if (e_walk(AFP(), 0) == 1) RI(R_Y) += 5;
    if (e_walk(AFP(), (int8_t)(RW(7) << 1))) RW(7) = (uint16_t)-RI(7);
    RB(R_10) = RI(7) < 0 ? 1 : 0;
    if (RW(R_13) % 4 == 0) RW(R_0B)++;
    if (RW(R_0B) > 0xc4) RW(R_0B) = 0xc0;
}

/* s0463_2b51: type 16h: explosive crate.  Keeps its map cell solid (FDh) while intact; when
 * destroyed the cell becomes passable (FEh) and it blows up after a random delay. */
void e_crate(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(R_X) &= 0xfff0; RW(R_Y) &= 0xfff0;
        RW(R_0B) = (uint16_t)(tp_random(3) + 0x105);
        RB(0x0d) = 1; RB(0x12) = 0x14;
        return;
    }
    if (st == 1) {
        if (!e_on_screen(AFP())) return;
        RB(R_11) = 0;
        *fg_cell(RW(R_X), RW(R_Y)) = 0xfd;
        W(0x99bc) = e_actor_hit_by_shot();
        if (!(W(0x99bc) > 0 || RB(0x12) == 0)) return;
        RB(R_11) = 0xff;
        score += 5;
        e_sound(3, 0x40, 0, 0x0d);
        apply_shot_damage(a, B(0x99bd));
        if (RSB(0x12) >= 1) return;
        score += 0x32;
        *fg_cell(RW(R_X), RW(R_Y)) = 0xfe;
        RB(0x0d) = 3;
        RW(0x24) = tp_random(0x12);
        RW(0x26) = 0;
        return;
    }
    if (st != 3) return;
    RB(R_11) = RW(R_13) % 2 == 0 ? 0xff : 0;
    RW(0x26)++;
    if (!(RI(0x26) > RI(0x24))) return;
    blast_debris(a);
    RB(R_TYPE) = 0;
}

/* s0463_adee: type 15h: smoke (frames 34h down to 30h) */
void e_smoke(void)
{
    uint16_t a = REC();
    if (RB(0x0d) == 0) { RW(R_0B) = 0x34; RB(0x0d) = 1; }
    else if (RB(0x0d) == 1 && RW(R_13) % 2 == 0) { RW(R_0B)--; if (RW(R_0B) == 0x30) RB(R_TYPE) = 0; }
}

/* s0463_ae47: type 1Ah: jetpack smoke puff, drifting down and sideways */
void e_jet_puff(void)
{
    uint16_t a = REC();
    if (RB(0x0d) == 0) {
        if (PL_B(R_10)) RI(R_X) += 0x16;
        RW(0x24) = tp_random(2) == 0 ? 1 : 0xffff;
        RW(R_0B) = 0x34; RB(0x0d) = 1;
    } else if (RB(0x0d) == 1 && RW(R_13) % 2 == 0) {
        RW(R_0B)--;
        if (RW(R_0B) == 0x30) RB(R_TYPE) = 0;
        RI(R_Y) += 2;
        RI(R_X) += RI(0x24);
    }
}

/* s0463_aede: type 06h: flamethrower nozzle flame following the player's gun */
void e_nozzle_flame(void)
{
    uint16_t a = REC();
    if (RB(0x0d) == 0) {
        RW(R_0B) = 0x24; RW(0x24) = 0x24;
        RW(R_X) = PL_I(0x24) == -1 ? 0 : (uint16_t)(player_x + 0x1c);
        RW(R_Y) = (uint16_t)(player_y + 8);
        RB(0x0d) = 1;
        return;
    }
    if (RB(0x0d) != 1) return;
    RB(R_23) = 0;
    RW(0x24)++;
    if (RI(0x24) >= 0x27) RW(0x24) = 0x24;
    RW(R_0B) = RW(0x24);
    if (PL_I(0x24) == -1 || fuel_ == 0 || PL_W(0x24) == 1) { RB(R_23) = 1; return; }
    if (PL_B(R_10)) {
        RB(R_10) = 1;
        RW(R_X) = (uint16_t)(player_x - 7); RW(R_Y) = (uint16_t)(player_y + 8);
        if (PL_W(0x26) == 5) { RW(R_X) = (uint16_t)(player_x - 7); RW(R_Y) = (uint16_t)(player_y + 0x0d); }
        if (player_state == 0x0f) RW(R_X) = (uint16_t)(player_x - 0x0a);
    } else {
        RB(R_10) = 0;
        RW(R_Y) = (uint16_t)(player_y + 8); RW(R_X) = (uint16_t)(player_x + 0x1c);
        if (PL_W(0x26) == 5) { RW(R_X) = (uint16_t)(player_x + 0x1c); RW(R_Y) = (uint16_t)(player_y + 0x0d); }
        if (player_state == 0x0f) RW(R_X) = (uint16_t)(player_x + 0x19);
    }
}

/* s0463_5063: shot type 25h: flamethrower flame.  Every 15th flame costs 1 fuel.  The flame is
 * re-anchored to the gun each frame and extends by +26h/5 steps of 5 px, stopping at walls. */
void e_shot_flame(void)
{
    uint16_t a = SHOT(actor_iter);
    if (RB(0x0d) == 0) {
        W(0x872)++;
        if (W(0x872) % 0x0f == 0 && fuel_ > 0) fuel_--;
        RB(R_10) = PL_B(R_10);
        RW(7) = RB(R_10) ? 0xfff6 : 0x0a;
        RB(R_10) = (uint8_t)tp_random(2);
        RW(R_0B) = 0x130; RB(0x0d) = 1; RW(0x24) = 1; RW(0x26) = 0;
        RW(0x28) = (uint16_t)((PL_B(R_10) == 0 ? 1 : 0) * 2 - 1);
        return;
    }
    if (RB(0x0d) != 1) return;
    uint16_t r = tp_random(2);
    RW(R_0B) = (uint16_t)(r + W(0x85a + RW(0x24) * 2));
    RB(R_10) = (uint8_t)tp_random(2);
    RW(0x24)++;
    RI(0x26) += RI(7);
    int16_t q = (int16_t)(RI(0x26) / 5); uint16_t n = (uint16_t)(q < 0 ? -q : q);
    if (RI(0x28) < 0) {
        RW(R_X) = (uint16_t)(player_x + 6);
        for (uint16_t k = 1; k <= n && n >= 1; k++) {
            if (!e_solid_at((uint16_t)(RW(R_X) - 5), RW(R_Y))) RI(R_X) -= 5;
            else if (e_solid_at((uint16_t)(RW(R_X) + 0x0a), RW(R_Y))) RI(R_X) -= 5;
            else { RI(R_X) -= 0x0a; break; }
        }
    } else {
        RW(R_X) = (uint16_t)player_x;
        for (uint16_t k = 1; k <= n && n >= 1; k++) {
            if (!e_solid_at((uint16_t)(RW(R_X) + 0x0a), RW(R_Y))) RI(R_X) += 5;
            else if (e_solid_at((uint16_t)(RW(R_X) - 0x0a), RW(R_Y))) RI(R_X) += 5;
            else { RI(R_X) -= 5; break; }
        }
    }
    if (RI(0x24) > 0x0a) RB(R_TYPE) = 0;
}

/* s0463_3383: shot type 08h (weapon 3): bouncing grenade.  Explodes after 70 frames into three
 * fire puffs (shot 07h) with a flash and camera shake.  DS:0780 counts live grenades.
 * Quirks: on hitting an actor it clears its own type but keeps processing this frame; when it
 * stops rolling it writes 4 to record byte +6. */
void e_shot_grenade(void)
{
    uint16_t a = SHOT(actor_iter);
    const int16_t g = 0x0c;
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(0x26) = 1; B(0x780)++; RW(R_0B) = 0x55; RB(0x0d) = 1;
        RW(7) = PL_B(R_10) ? 0xfffc : 4;
        RW(9) = (uint16_t)-tp_random(0x10);
        RW(0x24) = 0; RW(0x28) = 0; RW(0x2a) = 0;
        return;
    }
    if (st == 1) {
        if (e_shot_hits_actor()) {
            B(ACT(touched_actor) + 0x12) = 0;
            e_spawn_shot(7, RI(R_X), RI(R_Y), 0, 0, 0x1e);
            RB(R_TYPE) = 0;
        }
        RW(0x28)++;
        if (RI(0x28) % 0x0f == 0) {
            if (RI(7) < 0) RW(7)++;
            if (RI(7) > 0) RW(7)--;
        }
        RI(R_Y) += (int16_t)(RI(9) / 16);
        if (RI(7) < 0) {
            int16_t n = (int16_t)-RI(7);
            for (int16_t k = 1; k <= n; k++) if (!e_solid_at(RW(R_X), (uint16_t)(RI(R_Y) + 3))) RI(R_X)--;
            RI(R_X)--;
        } else if (RI(7) > 0) {
            int16_t n = RI(7);
            for (int16_t k = 1; k <= n; k++) if (!e_solid_at(RW(R_X), (uint16_t)(RI(R_Y) + 3))) RI(R_X)++;
            RI(R_X)++;
        }
        if (RI(9) > 0 && e_solid_at((uint16_t)(RI(R_X) + (RW(R_1F) >> 1)), (uint16_t)(RI(R_Y) + 6))) {
            e_sound(3, 0x20, 0x0a, 0x0a);
            RI(R_Y) -= (int16_t)(RI(9) / 16);
            RW(9) = (uint16_t)((int16_t)(uint16_t)((uint16_t)-RI(9) * (uint16_t)g) / 16);
        }
        if (RI(9) < 0 && e_solid_at((uint16_t)(RI(R_X) + (RW(R_1F) >> 1)), RW(R_Y))) {
            e_sound(3, 0x20, 0x0a, 0x0a);
            RI(R_Y) -= (int16_t)(RI(9) / 16);
            RW(9) = (uint16_t)-RI(9);
        }
        if (RI(7) < 0 && e_solid_at(RW(R_X), (uint16_t)(RI(R_Y) + 3))) {
            e_sound(3, 0x20, 0x0a, 0x0a); RW(7) = (uint16_t)-RI(7);
        }
        if (RI(7) > 0 && e_solid_at((uint16_t)(RI(R_X) + RW(R_1F)), (uint16_t)(RI(R_Y) + 3))) {
            e_sound(3, 0x20, 0x0a, 0x0a); RW(7) = (uint16_t)-RI(7);
        }
        RI(9) += g;
        if (RI(0x2a) > 5) RW(7) = 0;
        RB(R_11) = RI(0x28) > 0x32 ? 0xff : 0;
        if (RI(0x28) > 0x46) RB(0x0d) = 3;
        if (RI(9) > 0xf0) RW(9) = 0xf0;
        if (RI(9) < -0xf0) RW(9) = 0xff10;
        if (RI(7) > 0xf0) RW(7) = 0xf0;
        if (RI(7) < -0xf0) RW(7) = 0xff10;
        if (RI(7) != 0) {
            if (RI(7) < 0) RW(R_0B)--;
            if (RI(7) > 0) RW(R_0B)++;
            if (RW(R_0B) > 0x58) RW(R_0B) = 0x55;
            if (RW(R_0B) < 0x55) RW(R_0B) = 0x58;
        } else { RW(R_0B) = 0x57; RB(6) = 4; }
        return;
    }
    if (st == 3) {
        if (e_player_touches(0x2c)) e_spawn_actor(0x2d, RI(R_X), (int16_t)(RI(R_Y) - 0x0a), 0, 0);
        e_sound(2, 0x40, (uint8_t)-0x0a, 8);
        e_spawn_shot(7, RI(R_X), (int16_t)(RI(R_Y) - 0x0f), 0, 0, 0x7f);
        e_spawn_shot(7, (int16_t)(RI(R_X) - 0x14), (int16_t)(RI(R_Y) - 0x0f), 0, 0, 0x7f);
        e_spawn_shot(7, (int16_t)(RI(R_X) + 0x14), (int16_t)(RI(R_Y) - 0x0f), 0, 0, 0x7f);
        B(0x780)--; RB(0x0d) = 9; cam_y += 2; g_flash();
        return;
    }
    if (st == 9) { cam_y -= 2; RB(R_TYPE) = 0; }
}

/* s0463_55f7: shot type 27h (weapon 4): homing missile.
 * Target = FIRST eligible on-screen actor (alive, hittable, state != 3) whose "distance"
 * dx*dx + dx*dx (sic: x twice, 16-bit) is below 60000.  Heading +28h is one of 16 directions
 * (DS:0884 / DS:0894 tables); each frame it turns one step towards the direction whose next
 * position is closest to the target centre, speeding up to 5.  Without a target it flies
 * straight (state 6), accelerating. */
static void dir_inc(int16_t *d) { *d = (*d == 0x0f) ? 0 : (int16_t)(*d + 1); }   /* s0463_55d7 */
static void dir_dec(int16_t *d) { *d = (*d == 0) ? 0x0f : (int16_t)(*d - 1); }   /* s0463_55b7 */
static void missile_hit(uint16_t a)
{
    B(ACT(touched_actor) + 0x12) = 0;
    e_spawn_shot(7, RI(R_X), RI(R_Y), 0, 0, 0x1e);
    RB(R_TYPE) = 0;
}
void e_shot_missile(void)
{
    uint16_t a = SHOT(actor_iter);
    uint8_t st = RB(0x0d);
    if (st == 0) {
        uint16_t best = 0xea60;
        for (uint16_t i = 1; ; i++) {
            uint16_t t = ACT(i);
            if (B(t) != 0 && B(t + 0x0d) != 3 && e_on_screen(((uint32_t)DSEG << 16) | t) &&
                SB(t + 0x12) > 0 && B(t + 0x2e) > 0) {
                uint16_t dx = (uint16_t)(player_x - I(t + R_X));
                uint16_t d = (uint16_t)(dx * dx + dx * dx);
                if (d < best) { best = d; RB(5) = B(t); RW(0x24) = i; break; }
            }
            if (i == 0x64) break;
        }
        if (best == 0xea60) {
            e_sound(2, 0x40, 4, 6);
            RW(R_0B) = 0x49; RW(0x24) = 0; RB(R_10) = PL_B(R_10);
            RW(7) = PL_B(R_10) ? 0xfff8 : 8;
            RB(0x0d) = 6;
            return;
        }
        RW(R_X) = (uint16_t)(player_x + (PL_W(R_1F) >> 1));
        RW(R_Y) = (uint16_t)(player_y + (PL_W(R_21) >> 1));
        if (RW(9) == 0) e_sound(2, 0x40, 4, 6);
        RW(R_0B) = 0x45; RW(7) = 0; RW(9) = 1; RW(0x2a) = 0; RW(0x2c) = 0; RW(0x26) = 0; RB(0x0d) = 1;
        return;
    }
    if (st == 1) {
        if (e_shot_hits_actor()) { missile_hit(a); return; }
        RW(0x2a)++;
        uint16_t t = ACT(RW(0x24));
        int16_t tx = (int16_t)(I(t + R_X) + (W(t + R_1F) >> 1));
        int16_t ty = (int16_t)(I(t + R_Y) + (W(t + R_21) >> 1));
        uint16_t bestdir = 0x10, bdx = 0xfa00, bdy = 0xfa00;
        uint16_t olddir = RW(0x28);
        for (RW(0x28) = 0; RI(0x28) < 0x10; RW(0x28)++) {
            uint16_t d = RW(0x28);
            uint16_t cx = (uint16_t)(RI(R_X) + (RW(R_1F) >> 1) + (uint16_t)((int16_t)SB(0x884 + d) * RW(0x2c)));
            uint16_t cy = (uint16_t)(RI(R_Y) + (RW(R_21) >> 1) + (uint16_t)((int16_t)SB(0x894 + d) * RW(0x2c)));
            int32_t ex = (int32_t)cx - tx; if (ex < 0) ex = -ex;
            int32_t ey = (int32_t)cy - ty; if (ey < 0) ey = -ey;
            int take = 0;
            if ((int32_t)bdx > ex && (int32_t)bdy >= ey) take = 1;
            else if ((int32_t)bdy > ey && (int32_t)bdx >= ex) take = 1;
            if (take) { bdx = (uint16_t)ex; bdy = (uint16_t)ey; bestdir = d; }
        }
        if (bestdir == 0x10) {
            e_spawn_shot(7, RI(R_X), RI(R_Y), 0, 0, 0x1e);
            RB(R_TYPE) = 0;
            return;
        }
        int16_t dl = (int16_t)bestdir; uint16_t c1 = 0, c2 = 0;
        while ((int32_t)dl != (int32_t)olddir) { dir_inc(&dl); c1++; }
        dl = (int16_t)bestdir;
        while ((int32_t)dl != (int32_t)olddir) { dir_dec(&dl); c2++; }
        RW(0x28) = olddir;
        dl = (int16_t)RW(0x28);
        if (c1 > c2) dir_inc(&dl);
        else if (c2 > c1) dir_dec(&dl);
        RW(0x28) = (uint16_t)dl;
        if (RI(0x2c) < 5) RW(0x2c)++;
        RW(R_0B) = (uint16_t)(RW(0x28) + 0x45);
        RI(R_X) += (int16_t)((int16_t)SB(0x884 + RW(0x28)) * RW(0x2c));
        RI(R_Y) += (int16_t)((int16_t)SB(0x894 + RW(0x28)) * RW(0x2c));
        if (RW(R_13) % 2 == 0) e_spawn_actor(0x15, RI(R_X), RI(R_Y), 0, 0);
        if (RI(0x2a) > 0x32) {
            e_spawn_shot(7, RI(R_X), RI(R_Y), 0, 0, 0x1e);
            RB(R_TYPE) = 0;
        }
        return;
    }
    if (st == 6) {
        if (RW(R_13) % 2 == 0) e_spawn_actor(0x15, RI(R_X), RI(R_Y), 0, 0);
        RI(R_X) += (int16_t)(RI(7) + RI(0x24));
        int16_t v = RI(0x24) < 0 ? (int16_t)-RI(0x24) : RI(0x24);
        if (RB(R_10) != 0 && v < 0x0f) RW(0x24)--; else RW(0x24)++;
        if (!e_on_screen(AFP())) RB(R_TYPE) = 0;
        if (e_shot_hits_actor()) missile_hit(a);
    }
}

/* s0463_3b15: type 1Ch: walking captive that follows the player; rescued on contact. */
void e_captive_1c(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        if (!e_on_screen(AFP())) return;
        RB(R_10) = RI(R_X) > player_x ? 1 : 0;
        RW(7) = RB(R_10) ? 0xffff : 1;
        RW(R_0B) = 0x85; RB(0x0d) = 1;
        return;
    }
    if (st == 1) {
        if (RW(0x2c) == 0) { RW(7) = 1; RW(0x2c) = 1; }
        if (e_actor_touches_player()) {
            health = 0x64; score += 0x3e8;
            e_sound(3, 0x40, 0, 9);
            RB(0x0d) = 3; RW(0x24) = 1;
            W(0x9894)++;
            e_msg_start(((uint32_t)DSEG << 16) | 0x816, 6);
            W(0x9896)--;
        }
        if (e_walk(AFP(), 0) == 1) RI(R_Y) += 5;
        uint8_t blocked = e_walk(AFP(), (int8_t)RB(7)) != 0;
        int stop = (RI(7) < 0 && blocked && player_x < RI(R_X)) || (RI(7) > 0 && blocked && player_x > RI(R_X));
        if (!stop) {
            if (blocked) RW(7) = (uint16_t)-RI(7);
            else {
                int16_t d = (int16_t)(player_x - RI(R_X)); int16_t ad = d < 0 ? (int16_t)-d : d;
                if (player_x < RI(R_X) && ad > 3) RW(7) = 0xffff;
                else if (player_x > RI(R_X) && ad > 3) RW(7) = 1;
            }
            RB(R_10) = RI(7) < 0 ? 1 : 0;
        }
        if (RW(R_13) % 4 == 0) { RW(R_0B)++; if (RW(R_0B) > 0x88) RW(R_0B) = 0x85; }
        return;
    }
    if (st == 3) {
        if (RI(0x24) < 9 && RW(R_13) % 3 != 0) return;
        RB(R_10) = RI(R_X) > player_x ? 1 : 0;
        RW(R_0B) = B(0x805 + RW(0x24));
        RW(0x24)++;
        if (RI(0x24) > 0x10) {
            if (W(0x9896) == 0) {
                e_msg_start(((uint32_t)DSEG << 16) | 0x574, 3);
                tp_strstore(0x98ba, "Now make your way to the elevator.", 0xff);
            }
            RB(R_TYPE) = 0;
        }
    }
}

/* fill the map cells covered by the record's rectangle (x, y, +1Fh, +21h) with tile v */
static void fill_rect_cells(uint16_t a, uint8_t v)
{
    int32_t ey = ((int32_t)RI(R_Y) + RW(R_21)) & ~0xf;
    int32_t ex = ((int32_t)RI(R_X) + RW(R_1F)) & ~0xf;
    for (uint16_t row = RW(R_Y) & 0xfff0; (int32_t)row < ey; row = (uint16_t)(row + 0x10))
        for (uint16_t col = RW(R_X) & 0xfff0; (int32_t)col < ex; col = (uint16_t)(col + 0x10)) {
            uint16_t idx = (uint16_t)((uint16_t)((row >> 4) * FGL_W) + (col >> 4));
            *LP(FGL_SEG, idx) = v;
        }
}

/* s0463_4c0e: type 0Fh: door / barrier.  While the linked actor (+0Eh) is not in state 2..3 the
 * covered map cells hold tile +24h; once it is, they become passable (FEh). */
void e_door(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(0x2c) = 0; RW(R_X) &= 0xfff0; RW(R_Y) &= 0xfff0;
        if (RW(0x26) == 0) { RW(R_1F) = 0x10; RW(R_21) = 0x10; RW(0x26)++; }
        if (e_on_screen(AFP())) { RW(R_0B) = 0xffff; RB(R_23) = 1; }
        return;
    }
    if (st != 1) return;
    uint8_t ls = B(ACT(RW(0x0e)) + 0x0d);
    if (ls >= 2 && ls <= 3) RW(0x2c) = 1;
    fill_rect_cells(a, RW(0x2c) == 1 ? 0xfe : RB(0x24));
}

/* s0463_434c: type 21h: falling crusher.  Activated when the linked actor (+0Eh) reaches state 2;
 * after +26h frames it drops 10 px/frame; contact kills the player outright.  Shatters (six
 * debris pieces) on landing after having fallen through air while visible. */
void e_crusher(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(R_0B) = 0xe2; RB(R_23) = 1;
        if (B(ACT(RW(0x0e)) + 0x0d) == 2) {
            RB(0x0d) = 1; RB(0x2e) = 0x80; RB(R_23) = 0; RW(0x24) = 0; RW(0x28) = 0; RW(0x2a) = 0;
        }
        return;
    }
    if (st == 1) {
        if (RI(0x24) < RI(0x26)) { RW(0x24)++; return; }
        if (e_actor_touches_player()) { health = 1; B(0x98aa) = 1; }
        RI(R_Y) += 0x0a;
        uint16_t fx = (uint16_t)(RI(R_X) + (RW(R_1F) >> 1)), fy = (uint16_t)(RI(R_Y) + RW(R_21));
        if (!e_solid_at(fx, fy)) RW(0x28) = 0x0a;
        if (e_solid_at(fx, fy) && RW(0x28) == 0x0a && RW(0x2a) == 0x0a) {
            e_sound(3, 0x40, (uint8_t)-0x0a, 8);
            for (int k = 0; k < 6; k++) {
                uint16_t rx = tp_random(RW(R_1F)); uint16_t ry = tp_random(RW(R_21));
                e_spawn_actor(0x30, (int16_t)(RI(R_X) + rx), (int16_t)(RI(R_Y) + ry), 0, 0x0d);
            }
            RB(0x0d) = 4; RW(0x24) = 0; RW(0x26) = 0x32;
        }
        if (e_on_screen(AFP())) RW(0x2a) = 0x0a;
        if (!e_on_screen(AFP()) && RW(0x2a) == 0x0a) RB(R_TYPE) = 0;
        return;
    }
    if (st == 4) {
        if (RI(0x24) < RI(0x26)) RW(0x24)++;
        else RB(R_TYPE) = 0;
    }
}

/* set the 3-cell column under the record's centre x to tile v (y, y+16, y+32) */
static void column3_at(uint16_t a, uint16_t cx, uint8_t v)
{
    for (int k = 0; k < 3; k++) {
        uint16_t idx = (uint16_t)((uint32_t)((uint16_t)(RW(R_Y) + k * 0x10) >> 4) * W(0x8152) + (cx >> 4));
        *LP((uint16_t)(fg_map_ptr >> 16), (uint16_t)((uint16_t)fg_map_ptr + idx)) = v;
    }
}
static void column3(uint16_t a, uint8_t v) { column3_at(a, (uint16_t)(RI(R_X) + (RW(R_1F) >> 1)), v); }

/* s0463_468c: type 22h: force field (3 cells high), opened/closed by the linked switch (+0Eh
 * state 2 / 1); absorbs flamethrower shots (type 25h). */
void e_forcefield(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(R_0B) = 0xe3; RB(0x0d) = 1; RB(R_23) = 0;
        column3(a, 0xfd);
    } else if (st == 1) {
        W(0x99bc) = e_actor_hit_by_shot();
        uint16_t s = SHOT(B(0x99bc));
        if (B(s) == 0x25) { B(s) = 0; return; }
        if (B(ACT(RW(0x0e)) + 0x0d) == 2) { column3(a, 0xfe); RB(R_23) = 1; RB(0x0d) = 2; }
    } else if (st == 2) {
        if (B(ACT(RW(0x0e)) + 0x0d) == 1) { column3(a, 0xfd); RB(R_23) = 0; RB(0x0d) = 1; }
    }
}

/* s0463_4965 uses its local "centre x" in states 0 and 2 without computing it (stack garbage from
 * the previous call at that depth); modelled as a static that state 1 updates. */
uint16_t e_4965_cx;

/* s0463_4965: type 43h: force field variant (frame E4h) - see quirk above. */
void e_forcefield2(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(R_0B) = 0xe4; RB(0x0d) = 1; RB(R_23) = 0;
        column3_at(a, e_4965_cx, 0xfd);
    } else if (st == 1) {
        e_4965_cx = (uint16_t)(RI(R_X) + (RW(R_1F) >> 1));
        W(0x99bc) = e_actor_hit_by_shot();
        uint16_t s = SHOT(B(0x99bc));
        if (B(s) == 0x25) { B(s) = 0; return; }
        if (B(ACT(RW(0x0e)) + 0x0d) == 2) { column3_at(a, e_4965_cx, 0xfe); RB(R_23) = 1; RB(0x0d) = 2; }
    } else if (st == 2) {
        if (B(ACT(RW(0x0e)) + 0x0d) == 1) { column3_at(a, e_4965_cx, 0xfd); RB(0x0d) = 1; RB(R_23) = 0; }
    }
}

/* s0463_5256: type 26h: enemy generator pod.  Spawns up to five enemies (type 3 or 5), absorbs
 * the shots that hit it (100 health); explodes into fire, debris and coins. */
void e_generator(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        if (!e_on_screen(AFP())) return;
        RW(R_0B) = 0xd6; RB(0x12) = 0x64; RB(0x0d) = 1;
        RW(0x24) = 0; RW(0x26) = 0x32; RW(0x28) = 1; RW(0x2a) = 0;
        return;
    }
    if (st == 1) {
        W(0x99bc) = e_actor_hit_by_shot();
        RB(R_11) = 0;
        if (W(0x99bc) > 0) {
            RB(R_11) = 0xff;
            RB(0x12) -= B(0x99bd);
            B(SHOT(B(0x99bc))) = 0;
            if (RSB(0x12) < 0) RB(0x0d) = 3;
            return;
        }
        if (!e_on_screen(AFP())) return;
        if (RI(0x2a) >= 5) return;
        if (RW(R_13) % 2 != 0) return;
        RW(0x24)++;
        if (RI(0x24) < RI(0x26)) return;
        RW(R_0B) = B(0x873 + RW(0x28));
        RW(0x28)++;
        if (RI(0x28) > 8) {
            RW(0x2a)++;
            if (tp_random(2) == 0) e_spawn_actor(3, RI(R_X), RI(R_Y), 0, 0);
            else e_spawn_actor(5, RI(R_X), RI(R_Y), 0, actor_iter);
            RW(0x24) = 0; RW(0x28) = 1;
        }
        return;
    }
    if (st == 3) {
        g_flash();
        for (int k = 0; k < 3; k++) {
            uint16_t rx = tp_random(0x3c); uint16_t ry = tp_random(0x3c);
            e_spawn_shot(7, (int16_t)(RI(R_X) - 0x14 + rx), (int16_t)(RI(R_Y) - 0x1e + ry), 0, 0, 0x7f);
        }
        for (int k = 0; k < 5; k++) {
            uint16_t rx = tp_random(0x3c); uint16_t ry = tp_random(0x3c);
            e_spawn_actor(0x30, (int16_t)(RI(R_X) - 0x14 + rx), (int16_t)(RI(R_Y) - 0x1e + ry), 0, 9);
        }
        for (int k = 0; k < 5; k++) {
            uint16_t rx = tp_random(0x3c); uint16_t ry = tp_random(0x3c);
            e_spawn_actor(0x0b, (int16_t)(RI(R_X) - 0x14 + rx), (int16_t)(RI(R_Y) - 0x1e + ry), 0, 0);
        }
        RB(0x0d) = 4; cam_y -= 2;
        return;
    }
    if (st == 4) { cam_y += 2; RB(R_TYPE) = 0; }
}

/* crate-style blast: random sound, flash, a fire puff and three debris pieces */
static void blast_debris(uint16_t a)
{
    uint8_t p1 = (uint8_t)(tp_random(2) + 2);
    e_sound(p1, 0x40, (uint8_t)-0x0a, 8);
    g_flash();
    uint16_t rx = tp_random(0x0f); uint16_t ry = tp_random(0x0f);
    e_spawn_shot(7, (int16_t)(RI(R_X) + rx), (int16_t)(RI(R_Y) - ry), 0, 0, 0x7f);
    for (int k = 0; k < 3; k++) {
        rx = tp_random(0x0f); ry = tp_random(0x0f);
        e_spawn_actor(0x30, (int16_t)(RI(R_X) + rx), (int16_t)(RI(R_Y) + ry), 0, 9);
    }
}

/* s0463_0d49: type 4Ah: robot walker, immune to the flamethrower (shot 25h). */
void e_robot(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(7) = 1; RB(R_10) = 0; RW(R_0B) = 0x1a0; RB(0x12) = 0x28;
        if (tp_random(2) == 1) { RW(7) = (uint16_t)-RI(7); RB(R_10) = RB(R_10) == 0; }
        RB(0x0d) = 1; RB(0x2e) = 0x1e; RB(R_23) = 0;
        return;
    }
    if (st == 1) {
        if (RW(0x2c) == 0) { RB(0x12) = 0x28; RB(0x2e) = 0x0a; RW(0x2c)++; }
        RB(R_23) = 0;
        if (e_actor_touches_player()) e_hurt_player10();
        if (e_walk(AFP(), 0) == 1) RI(R_Y) += 5;
        RB(R_11) = 0;
        uint16_t hit = e_actor_hit_by_shot();
        if (hit > 0 || RB(0x12) == 0) {
            e_sound(3, 0x40, 0, 0x0d);
            score += 10;
            RW(R_0B) = 0x1a4;
            e_face_player();
            RB(R_11) = 0xff;
            if (B(SHOT(hit & 0xff)) == 0x25) return;
            apply_shot_damage(a, (uint8_t)(hit >> 8));
            if (RSB(0x12) < 1) {
                e_sound(3, 0x40, 0, 5);
                score += 100;
                e_spawn_actor(0x0b, RI(R_X), RI(R_Y), 0, 0);
                RB(0x0d) = 3; RB(R_11) = 0; RW(R_0B) = 0x68;
            }
            return;
        }
        if (e_walk(AFP(), (int8_t)RB(7))) RW(7) = (uint16_t)-RI(7);
        RB(R_10) = RI(7) < 0 ? 1 : 0;
        if (RW(R_13) % 4 == 0) RW(R_0B)++;
        if (RW(R_0B) > 0x1a3) RW(R_0B) = 0x1a0;
        return;
    }
    if (st == 3) { blast_debris(a); RB(R_TYPE) = 0; }
}

/* s0463_644e: type 35h: power-up popped out by its dispenser (+0Eh reaching state 2).
 * Kind +2Ch: 0 health +25, 1 ammo for the current weapon (flamethrower: fuel 100, else +5),
 * 2 credits +30, 3 time +60, 4 extra life, 5 smart bomb.  +500 score. */
void e_powerup(void)
{
    uint16_t a = REC();
    const int16_t g = 0x0c;
    RB(R_10) = 0;
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(0x26) = 1; RW(R_0B) = 0xf0; RB(R_23) = 1;
        if (B(ACT(RW(0x0e)) + 0x0d) == 2) {
            RW(R_0B) = 0x30; RI(R_Y) -= 0x0a; RI(R_X) -= 0x0a; RB(0x0d) = 4; RB(R_23) = 0;
        }
        return;
    }
    if (st == 4) {
        RW(R_0B)--;
        if (RW(R_0B) < 0x2a) {
            RI(R_Y) += 0x0a; RI(R_X) += 0x0a;
            RW(7) = (uint16_t)(tp_random(8) - 4);
            RW(9) = (uint16_t)-tp_random(0x10);
            RW(0x24) = 0; RW(0x28) = 0; RB(0x0d) = 1;
            RW(R_0B) = (uint16_t)(RW(0x2c) + 0xef);
        }
        return;
    }
    if (st != 1) return;
    RW(0x28)++;
    RB(R_10) = 0;
    RI(R_Y) += (int16_t)(RI(9) / 16);
    if (RI(9) > 0 && e_solid_at((uint16_t)(RI(R_X) + (RW(R_1F) >> 1)), (uint16_t)(RI(R_Y) + RW(R_21)))) {
        if (RI(0x24) < 5) e_sound(3, 0x40, 0, 1);
        RI(R_Y) -= (int16_t)(RI(9) / 16);
        RW(9) = (uint16_t)((int16_t)(uint16_t)((uint16_t)-RI(9) * (uint16_t)g) / 16);
        RW(0x24)++;
    }
    RI(9) += g;
    if (RI(0x24) > 2) RW(7) = 0;
    if (RI(9) > 0xf0) RW(9) = 0xf0;
    if (RI(9) < -0xf0) RW(9) = 0xff10;
    if (!e_actor_touches_player()) return;
    score += 0x1f4;
    e_msg_start(((uint32_t)DSEG << 16) | 0x8aa, 2);
    switch (RW(0x2c)) {
    case 0: health += 0x19; if (health > 0x64) health = 0x64; break;
    case 1:
        switch (weapon) {
        case 1: fuel_ = 0x64; break;
        case 2: B(0x98a1) += 5; break;
        case 3: B(0x98a0) += 5; break;
        case 4: B(0x98a2) += 5; break;
        case 5: B(0x98a3) += 5; break;
        case 6: B(0x989f) += 5; break;
        }
        break;
    case 2: W(0x989a) += 0x1e; break;
    case 3: L(0x9890) += 0x3c; break;
    case 4: lives++; break;
    case 5:
        g_flash();
        for (uint16_t i = 1; ; i++) {
            uint16_t t = ACT(i);
            if (B(t) != 0 && e_on_screen(((uint32_t)DSEG << 16) | t)) B(t + 0x12) = 0;
            if (i == ACTOR_MAX) break;
        }
        e_sound(2, 0x40, (uint8_t)-0x0a, 8);
        break;
    }
    RB(R_TYPE) = 0;
}

/* s0463_66fc: type 36h: checkpoint.  Touching it sets the respawn point (DS:F73B/F73D) and
 * resets the previously active checkpoint (another 36h in state 3) to state 0. */
void e_checkpoint(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) { RW(R_0B) = 0x17f; RB(0x0d) = 1; return; }
    if (st != 1) return;
    if (e_actor_touches_player()) {
        score += 0xc8;
        e_sound(3, 0x40, 3, 0x0f);
        e_sound(2, 0x40, 3, 0x0f);
        RW(R_0B) = 0x184;
        W(0xf73b) = (uint16_t)player_x; W(0xf73d) = (uint16_t)(player_y - 5);
        RB(0x0d) = 3;
        for (uint16_t i = 1; ; i++) {
            uint16_t t = ACT(i);
            if (B(t) == 0x36 && i != actor_iter && B(t + 0x0d) == 3) { B(t + 0x0d) = 0; return; }
            if (i == ACTOR_MAX) return;
        }
    }
    if (RW(R_13) % 3 == 0) { RW(R_0B)++; if (RW(R_0B) > 0x183) RW(R_0B) = 0x17f; }
}

/* s0463_67ef: type 38h: animated tiles: every cell of the rectangle cycles its foreground tile
 * id from +24h to +26h. */
void e_tile_anim(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        if (!e_on_screen(AFP())) return;
        RW(R_0B) = 0xffff; RW(R_1F) = 0x10; RW(R_21) = 0x10; RW(0x24) = 0; RW(0x26) = 0; RB(0x0d) = 1; RB(R_23) = 1;
        return;
    }
    if (st == 2) { RB(R_TYPE) = 0; return; }
    if (st != 1) return;
    int32_t ey = ((int32_t)RI(R_Y) + RW(R_21)) & ~0xf;
    int32_t ex = ((int32_t)RI(R_X) + RW(R_1F)) & ~0xf;
    for (uint16_t row = RW(R_Y) & 0xfff0; (int32_t)row < ey; row = (uint16_t)(row + 0x10))
        for (uint16_t col = RW(R_X) & 0xfff0; (int32_t)col < ex; col = (uint16_t)(col + 0x10)) {
            uint8_t *c = LP(FGL_SEG, (uint16_t)((uint16_t)((row >> 4) * FGL_W) + (col >> 4)));
            (*c)++;
            if ((int16_t)*c > RI(0x26)) *c = RB(0x24);
        }
}

/* s0463_6971: type 3Ah: boss that walks toward the player, spits type-3Bh projectiles, and now
 * and then does a stomp (state 4) that shakes the camera.  Every hit gives +10; only every 12th
 * hit (5th for the first) does damage.  State 3 = dying: explosions, then the level ends
 * (DS:054D = 1) after 70 frames. */
void e_boss_3a(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) { RW(7) = 0xffff; RB(R_10) = 1; RW(R_0B) = 0x13b; RB(0x0d) = 1; return; }
    if (st == 1) {
        if (RW(0x2c) == 0) { RB(0x12) = 0x28; W(0x8be) = 5; RW(0x2c) = 1; }
        if (e_actor_touches_player() && B(0x98aa) == 0 && invuln == 0) {
            health -= 0x32;
            e_sound(3, 0x40, 5, 4);
            PL_B(R_11) = 0xff; player_y -= 4; player_state = 7; invuln = 0x32;
        }
        if (tp_random(100) == 0 && e_on_screen(AFP())) RB(0x0d) = 4;
        if (tp_random(0x32) == 10 && e_on_screen(AFP())) {
            if ((RB(R_10) != 0 && RI(R_X) > player_x) || (RB(R_10) == 0 && RI(R_X) < player_x)) {
                int16_t x = RI(R_X);
                e_spawn_actor(0x3b, x, (int16_t)(RI(R_Y) + tp_random(0x14)), 0, actor_iter);
                e_sound(3, 0x40, 7, 0x0c);
            }
        }
        RB(R_11) = 0;
        uint16_t hit = e_actor_hit_by_shot();
        if (hit > 0) {
            e_sound(3, 0x40, 0, 0x0d);
            RB(R_11) = 0xff;
            score += 10;
            W(0x8be)--;
            if (W(0x8be) == 0) {
                W(0x8be) = 0x0c;
                apply_shot_damage(a, (uint8_t)(hit >> 8));
                if (RSB(0x12) < 1) {
                    RI(R_Y) += 0x0f;
                    score += 1000;
                    e_sound(3, 0x40, 0, 5);
                    RB(0x0d) = 3; RW(0x24) = 0; RB(R_11) = 0; RW(R_0B) = 0x68;
                }
            }
        }
        RW(7) = 2;
        if (RI(R_X) > player_x) { RI(R_X) -= RI(7); RB(R_10) = 1; }
        if (RI(R_X) < player_x) { RI(R_X) += RI(7); RB(R_10) = 0; }
        if (RW(R_13) % 3 == 0) { RW(R_0B)++; if (RW(R_0B) > 0x13e) RW(R_0B) = 0x13b; }
        return;
    }
    if (st == 4) {
        int16_t t = (int16_t)++RW(0x26);
        if (t == 1) { W(0x8b8) = RW(R_Y); RI(R_Y) += 0x0f; }
        else if (t >= 2 && t <= 5) RW(R_0B) = 0x13f;
        else if (t == 6) RI(R_Y) -= 0x0f;
        else if (t >= 7 && t <= 0x0a) { RW(R_0B) = 0x140; RI(R_Y) -= 7; }
        else if (t >= 0x0b && t <= 0x0f) { RW(R_0B) = 0x140; RI(R_Y)--; }
        else if (t >= 0x10 && t <= 0x14) { RW(R_0B) = 0x141; RI(R_Y)++; }
        else if (t >= 0x15 && t <= 0x19) { RW(R_0B) = 0x141; RI(R_Y) += 7; }
        else if (t == 0x1a) RI(R_Y) += 0x0f;
        else if (t == 0x1b) {
            if (player_state != 7 && player_state != 0x0f) health -= 5;
            RW(R_0B) = 0x13f; cam_y += 0x0a;
            e_sound(3, 0x40, 0, 8);
        }
        else if (t == 0x1c) cam_y -= 0x0a;
        else if (t == 0x1f) { cam_y -= 0x0a; RW(R_Y) = W(0x8b8); RB(0x0d) = 1; RW(0x26) = 0; }
        return;
    }
    if (st != 3) return;
    RW(R_0B) = 0x142;
    if (RW(R_13) % 2 != 0) return;
    RI(0x24)++;
    if (RI(0x24) < 0x32 && tp_random(3) == 0) {
        e_sound(2, 0x40, (uint8_t)-5, 8);
        int16_t rx = (int16_t)tp_random(RW(R_1F));
        int16_t ry = (int16_t)tp_random(RW(R_21));
        e_spawn_shot(7, (int16_t)(RI(R_X) + rx), (int16_t)(RI(R_Y) + ry - 0x1e), 0, 0, 0x7f);
        rx = (int16_t)tp_random(RW(R_1F));
        ry = (int16_t)tp_random(RW(R_21));
        e_spawn_actor(0x30, (int16_t)(RI(R_X) + rx), (int16_t)(RI(R_Y) + ry), 0, 9);
    }
    if (RI(0x24) > 0x46) B(0x54d) = 1;
}

/* s0463_6e18: type 3Bh: lobbed projectile thrown by boss 3Ah (parent +0Eh decides direction).
 * Quirk: a hit with health > 0 does not set the invulnerability timer. */
void e_boss_spit(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(R_0B) = 0x36;
        RW(7) = B(ACT(RW(R_0E)) + R_10) ? 0xffec : 0x14;
        RB(0x0d) = 1; RW(0x24) = 0;
        return;
    }
    if (st == 1) {
        if (e_actor_touches_player() && B(0x98aa) == 0 && invuln == 0) {
            e_sound(3, 0x40, 5, 4);
            PL_B(R_11) = 0xff; player_y -= 4; player_state = 7;
            if (health > 0) health -= (int16_t)((int16_t)(difficulty * 5) / 100 + 5);
            else invuln = 0x32;
        }
        RW(R_0B)++; if (RW(R_0B) > 0x37) RW(R_0B) = 0x36;
        RI(R_X) += RI(7); RI(R_Y) += RI(0x24); RI(0x24) += 2;
        if (e_solid_at((uint16_t)(RI(R_X) + 5), (uint16_t)(RI(R_Y) + 5))) RB(R_TYPE) = 0;
        return;
    }
    if (st != 3) return;
    if (e_actor_touches_player() && B(0x98aa) == 0 && invuln == 0) {
        health -= 0x32; invuln = 0x32;
        e_sound(3, 0x40, 5, 4);
        PL_B(R_11) = 0xff;
    }
    RW(R_0B)++; if (RW(R_0B) > 0x30) RB(R_TYPE) = 0;
}

static void hurt_player50_fuel(void)
{
    if (e_actor_touches_player() && B(0x98aa) == 0 && invuln == 0) {
        health -= 0x32;
        e_sound(3, 0x40, 5, 4);
        PL_B(R_11) = 0xff; player_y -= 4; player_state = 7; invuln = 0x32; fuel_ = 0x64;
    }
}

static void boss3d_debris(uint16_t a)
{
    if (tp_random(10) == 0) {
        e_sound(2, 0x40, (uint8_t)-10, 8);
        e_spawn_shot(7, RI(R_X), (int16_t)(RI(R_Y) - 0x0f), 0, 0, 0);
    }
    int16_t rx = (int16_t)tp_random(RW(R_1F));
    int16_t ry = (int16_t)tp_random(RW(R_21));
    e_spawn_actor(0x30, (int16_t)(RI(R_X) + rx), (int16_t)(RI(R_Y) + ry), 0, 9);
}

/* s0463_6f67: type 3Dh: flying boss.  Hovers left/right, bobbing; drops a type-3Eh bomb at the
 * player's x whenever the previous one is gone.  Every 12th hit (5th first) damages it.
 * Dying: rises to the top (state 4), then falls off the map (state 3) and ends the level. */
void e_boss_3d(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) { RW(7) = 0xffff; RB(R_10) = 1; RW(R_0B) = 0x17b; RB(0x0d) = 1; return; }
    if (st == 1) {
        if (B(0x8c0) != 0) { RB(0x12) = 0x37; W(0x8c2) = 5; B(0x8c0) = 0; }
        hurt_player50_fuel();
        RB(R_11) = 0;
        uint16_t hit = e_actor_hit_by_shot();
        if (hit > 0) {
            RB(R_11) = 0xff;
            score += 10;
            e_sound(3, 0x40, 0, 0x0d);
            W(0x8c2)--;
            if (W(0x8c2) == 0) {
                W(0x8c2) = 0x0c;
                apply_shot_damage(a, (uint8_t)(hit >> 8));
                if (RSB(0x12) < 1) {
                    RI(R_Y) += 0x0f;
                    e_sound(3, 0x40, 0, 5);
                    RB(0x0d) = 4; RW(0x24) = 0; RB(R_11) = 0; RW(R_0B) = 0x68;
                }
            }
        }
        RI(0x24)++;
        RI(R_X) += RI(7);
        if (RI(0x24) > 0x12c) { RW(7) = RW(7) == 1 ? 0xffff : 1; RW(0x24) = 0; }
        uint16_t ph = RW(R_13) % 100;
        if (ph <= 0x27) RI(R_Y)++;
        else if (ph <= 0x4f) RI(R_Y)--;
        RB(R_10) = player_x < RI(R_X) ? 1 : 0;
        if (e_on_screen(AFP()) && RW(0x28) == 1) {
            RW(R_0B) = 0x17c;
            e_spawn_actor(0x3e, player_x, 0, 0, 0);
            RW(0x26) = last_spawn; RW(0x28) = 0;
        }
        if (B(ACT(RW(0x26)) + 0x0d) == 3) RW(R_0B) = 0x17b;
        if (B(ACT(RW(0x26))) == 0) RW(0x28) = 1;
        return;
    }
    if (st == 4) {
        RI(R_Y)--;
        RW(R_0B) = 0x17b;
        boss3d_debris(a);
        if (RI(R_Y) <= 0x0a) { RB(0x0d) = 3; RW(R_Y) = 0; }
        return;
    }
    if (st != 3) return;
    hurt_player50_fuel();
    RI(R_Y) += 0x0a;
    boss3d_debris(a);
    if (RI(R_Y) > 0x500) e_sound(2, 0x40, (uint8_t)-0x14, 8);
    if (RI(R_Y) > 0x640) { RB(R_TYPE) = 0; B(0x54d) = 1; }
}

/* s0463_737f: type 3Eh: bomb dropped by boss 3Dh.  Falls with gravity (max 15); once it has been
 * in the air and lands it shakes the camera (state 4, 10 frames), then sinks back up and vanishes. */
void e_boss_bomb(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) { RW(R_0B) = 0x17e; RB(0x0d) = 1; RW(9) = 1; RW(0x2c) = 0; return; }
    if (st == 1) {
        RI(R_Y) += RI(9);
        if (RI(9) < 0x0f) RI(9)++;
        if (!e_solid_at(RW(R_X), (uint16_t)(RW(R_Y) + RW(R_21)))) RW(0x2c) = 1;
        if (e_actor_touches_player() && B(0x98aa) == 0 && invuln == 0) { health -= 0x32; invuln = 0x32; fuel_ = 0x64; }
        if (e_solid_at(RW(R_X), (uint16_t)(RW(R_Y) + RW(R_21))) && RW(0x2c) == 1) {
            e_sound(2, 0x40, (uint8_t)-5, 8);
            RB(0x0d) = 4; cam_y += 5;
        }
        return;
    }
    if (st == 4) {
        if (W(0x8c4) == 0) cam_y -= 5;
        W(0x8c4)++;
        if (W(0x8c4) > 0x0a) { W(0x8c4) = 0; RB(0x0d) = 3; }
        return;
    }
    if (st == 3) { RI(R_Y)--; if (RW(R_Y) == 0) RB(R_TYPE) = 0; }
}

/* s0463_74b1: type 48h: boss that chases the player (faster to the right) and every ~50 animation
 * steps stops to throw a type-49h object (state 4, frames from the table at DS:08CC). */
void e_boss_48(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) { RW(7) = 0xffff; RB(R_10) = 1; RW(R_0B) = 0x191; RB(0x0d) = 1; return; }
    if (st == 1) {
        if (RW(0x2c) == 0) { RB(0x12) = 0x52; W(0x8da) = 5; RW(0x2c) = 1; }
        if (e_actor_touches_player() && B(0x98aa) == 0 && invuln == 0) {
            health -= 0x32;
            e_sound(3, 0x40, 5, 4);
            PL_B(R_11) = 0xff; player_y -= 4; player_state = 7; invuln = 0x32;
        }
        if (RW(R_13) % 3 == 0) { RW(R_0B)++; if (RW(R_0B) > 0x194) RW(R_0B) = 0x191; W(0x8c6)++; }
        RW(7) = 1;
        if (RI(R_X) > player_x) { RI(R_X) -= RI(7); RB(R_10) = 1; }
        if (RI(R_X) < player_x) { RI(R_X) += (int16_t)(RI(7) << 1); RB(R_10) = 0; }
        RB(R_11) = 0;
        uint16_t hit = e_actor_hit_by_shot();
        if (hit > 0) {
            e_sound(3, 0x40, 0, 0x0d);
            RW(R_0B) = 0x197; RB(R_11) = 0xff;
            score += 10;
            W(0x8da)--;
            if (W(0x8da) != 0) return;
            W(0x8da) = 0x0c;
            apply_shot_damage(a, (uint8_t)(hit >> 8));
            if (RSB(0x12) < 1) {
                score += 1000;
                e_sound(3, 0x40, 0, 5);
                RB(0x0d) = 3; RW(0x24) = 0; RB(R_11) = 0;
            }
            return;
        }
        if (W(0x8c6) > 0x32) { RB(0x0d) = 4; RW(R_0B) = 0x196; W(0x8c6) = 0; }
        return;
    }
    if (st == 4) {
        B(0x8ca)++;
        if (B(0x8ca) > 6) { RB(0x0d) = 1; B(0x8ca) = 1; }
        if (B(0x8ca) == 4) e_spawn_actor(0x49, RI(R_X), RI(R_Y), 0, actor_iter);
        RW(R_0B) = W(0x8ca + B(0x8ca) * 2);
        return;
    }
    if (st != 3) return;
    RI(R_Y)++;
    if (tp_random(5) == 0) {
        int16_t rx = (int16_t)tp_random(RW(R_1F));
        int16_t ry = (int16_t)tp_random(0x0f);
        e_spawn_actor(0x2d, (int16_t)(RI(R_X) + rx), (int16_t)(RI(R_Y) + RW(R_21) - ry), 0, actor_iter);
    }
    if (!e_on_screen(AFP())) { RB(R_TYPE) = 0; B(0x54d) = 1; }
}

/* s0463_779b: type 49h: object thrown by boss 48h.  Flies horizontally (+-10, from parent's
 * mirror), falls 2/frame; on touching the player it hurts and vanishes; on hitting a wall it
 * leaves a type-2Dh effect. */
void e_boss_throw(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(R_0B) = 0x198;
        RW(7) = B(ACT(RW(R_0E)) + R_10) ? 0xfff6 : 0x0a;
        RB(0x0d) = 1; RW(0x24) = 0;
        return;
    }
    if (st != 1) return;
    if (e_actor_touches_player() && B(0x98aa) == 0 && invuln == 0) {
        e_sound(3, 0x40, 5, 4);
        PL_B(R_11) = 0xff; player_y -= 4; player_state = 7;
        if (health > 0) health -= (int16_t)((int16_t)(difficulty * 5) / 100 + 5);
        else invuln = 0x32;
        RB(R_TYPE) = 0;
    }
    RW(R_0B)++; if (RW(R_0B) > 0x19b) RW(R_0B) = 0x198;
    RI(R_X) += RI(7); RI(R_Y) += 2;
    if (e_solid_at((uint16_t)(RI(R_X) + 5), (uint16_t)(RI(R_Y) + 5))) {
        e_spawn_actor(0x2d, RI(R_X), RI(R_Y), 0, 0);
        RB(R_TYPE) = 0;
    }
}

/* s0463_78b5: type 46h: final(?) boss, accompanied by a type-47h actor it (re)spawns.  Chases
 * the player; every hit +100, every 12th (5th first) damages.  Dying (state 3): rolls away with
 * flashes and explosions; level ends 100 frames after it leaves the screen.
 * Quirk: the init loop meant to clear old 47h actors only ever tests the last slot (6Eh). */
void e_boss_46(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) { RW(7) = 0xfffc; RW(0x2c) = 0; RW(R_0B) = 0x185; RB(0x0d) = 1; return; }
    if (st == 1) {
        if (B(0x8de) != 0) {
            RB(0x12) = 0x6e; W(0x8e0) = 5; B(0x8de) = 0;
            if (B(ACT(ACTOR_MAX)) == 0x47) B(ACT(ACTOR_MAX)) = 0;
            e_spawn_actor(0x47, RI(R_X), RI(R_Y), 0, actor_iter);
        }
        if (RW(0x24) == 0xff) { e_spawn_actor(0x47, RI(R_X), RI(R_Y), 0, actor_iter); RW(0x24) = 0; }
        if (e_actor_touches_player() && B(0x98aa) == 0 && invuln == 0) {
            health -= 0x32;
            e_sound(3, 0x40, 5, 4);
            fuel_ = 0x64; PL_B(R_11) = 0xff; invuln = 0x32;
        }
        RB(R_11) = 0;
        W(0x99bc) = 0;
        W(0x99bc) = e_actor_hit_by_shot();
        if (W(0x99bc) > 0) {
            e_sound(3, 0x40, 0, 0x0d);
            RB(R_11) = 0xff;
            score += 100;
            W(0x8e0)--;
            if (W(0x8e0) == 0) {
                W(0x8e0) = 0x0c;
                apply_shot_damage(a, B(0x99bd));
                if (RSB(0x12) < 1) {
                    score += 5000;
                    e_sound(3, 0x40, 0, 5);
                    RB(0x0d) = 3; RW(0x24) = 0; RB(R_11) = 0;
                }
            }
        }
        if (RW(0x24) == 0x0a) return;
        RW(7) = 2;
        if (RI(R_X) > player_x) { RI(R_X) -= RI(7); RB(R_10) = 0; }
        if (RI(R_X) < player_x) { RI(R_X) += RI(7); RB(R_10) = 1; }
        if (RW(R_13) % 3 == 0) { RW(R_0B)++; if (RW(R_0B) > 0x188) RW(R_0B) = 0x185; }
        return;
    }
    if (st != 3) return;
    if (RB(R_10)) RI(R_X) += 4; else RI(R_X) -= 4;
    if (RW(R_13) % 2 == 0) { RW(R_0B)++; if (RW(R_0B) > 0x188) RW(R_0B) = 0x185; }
    if (e_solid_at((uint16_t)(RW(R_X) + (RW(R_1F) >> 1)), (uint16_t)(RW(R_Y) + (RW(R_21) >> 1))) && tp_random(5) == 0) {
        e_sound((uint8_t)(tp_random(2) + 2), 0x40, (uint8_t)-10, 8);
        g_flash();
        int16_t rx = (int16_t)tp_random(0x0f);
        int16_t ry = (int16_t)tp_random(0x0f);
        e_spawn_actor(0x30, (int16_t)(RI(R_X) + rx), (int16_t)(RI(R_Y) + ry), 0, 9);
    }
    if (!e_on_screen(AFP())) {
        W(0x8dc)++;
        if (W(0x8dc) > 0x64) { RB(R_TYPE) = 0; B(0x54d) = 1; }
    }
}

/* contact damage 50 +- 50*difficulty/100 used by boss 46h's companion (47h) */
static void hurt_player50_kb(uint16_t inv)
{
    if (e_actor_touches_player() && B(0x98aa) == 0 && invuln == 0) {
        e_sound(3, 0x40, 5, 4);
        PL_B(R_11) = 0xff; player_y -= 4; player_state = 7;
        if (inv) invuln = inv;
        if (health > 0) health -= (int16_t)((int16_t)(difficulty * 0x32) / 100 + 0x32);
        else invuln = 0x32;
    }
}

/* place type 47h relative to its parent using the offset/frame table at DS:08DE (4-byte entries
 * indexed by DS:0908: dx, dy, frame) */
static void b47_place(uint16_t a)
{
    uint16_t p = ACT(RW(R_0E));
    uint8_t k = B(0x908);
    int16_t dx = SB(0x8de + k * 4), dy = SB(0x8df + k * 4);
    RI(R_X) = (int16_t)(I(p + R_X) + (B(p + R_10) ? 5 : 0x55) + dx);
    RI(R_Y) = (int16_t)(I(p + R_Y) + 0x2d + dy);
    RW(R_0B) = W(0x8e0 + k * 4);
}

static void b47_launch(uint16_t a)
{
    RB(0x0d) = 5; RW(0x2c) = 0;
    RW(7) = B(ACT(RW(R_0E)) + R_10) ? 0x0c : 0xfff4;
}

/* s0463_7bfe: type 47h: boss 46h's companion (parent +0Eh).  State 1 orbits the parent (pattern
 * DS:0901), state 4 spins (sets parent +24h = 10, which stops the parent), then state 5 is
 * thrown in an arc; on hitting a wall it vanishes and sets parent +24h = FFh (respawn). */
void e_boss_orb(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(R_0B) = 0x189; RW(0x24) = 1;
        RW(R_X) = (uint16_t)(W(ACT(RW(R_0E)) + R_X) + 0x55 - 8);
        RW(R_Y) = (uint16_t)(W(ACT(RW(R_0E)) + R_Y) + 0x2d + 8);
        RB(0x0d) = 1;
        return;
    }
    if (st == 1) {
        hurt_player50_kb(0);
        if (RW(R_13) % 3 == 0) { RI(0x24)++; if (RI(0x24) > 4) RW(0x24) = 1; }
        B(0x908) = B(0x901 + RW(0x24));
        b47_place(a);
        W(0x906)++;
        if (W(0x906) == 0x1e) { RB(0x0d) = 4; RW(0x26) = 0; W(0x906) = 0; }
        return;
    }
    if (st == 4) {
        hurt_player50_kb(0x0a);
        W(ACT(RW(R_0E)) + 0x24) = 0x0a;
        if (B(ACT(RW(R_0E))) != 0x46) b47_launch(a);
        B(0x908)++; if (B(0x908) > 8) B(0x908) = 1;
        b47_place(a);
        RI(0x26)++;
        if (RI(0x26) > 0x20) b47_launch(a);
        return;
    }
    if (st != 5) return;
    hurt_player50_kb(0x0a);
    W(ACT(RW(R_0E)) + 0x24) = 0;
    B(0x908)++; if (B(0x908) > 8) B(0x908) = 1;
    RW(R_0B) = W(0x8e0 + B(0x908) * 4);
    RI(R_X) += RI(7);
    RI(0x2c)++;
    if (RI(0x2c) < 0x0a) RI(R_Y) -= (int16_t)(0x0a - RI(0x2c));
    else RI(R_Y) += (int16_t)(RI(0x2c) - 0x0a);
    if (e_solid_at((uint16_t)(RI(R_X) + 5), (uint16_t)(RI(R_Y) + 5))) {
        RB(R_TYPE) = 0;
        W(ACT(RW(R_0E)) + 0x24) = 0xff;
    }
}

static void e3f_kill_ts(uint16_t a, int32_t tail, int snd);
static void e3f_kill_t(uint16_t a, int32_t tail) { e3f_kill_ts(a, tail, 1); }
#define TAIL_2C 0x7fffffffL   /* read +2Ch after the spawns (the record may have been reused) */
static void e3f_kill(uint16_t a) { e3f_kill_ts(a, TAIL_2C, 1); }

/* common death: explosion (18h), sound, a 0Bh puff and three 3Ch debris; score += tail */
static void e3f_kill_ts(uint16_t a, int32_t tail, int snd)
{
    RB(R_TYPE) = 0; RB(R_11) = 0;
    e_spawn_actor(0x18, (int16_t)(RW(R_X) + (RW(R_1F) >> 1) - 0x18), (int16_t)(RW(R_Y) + (RW(R_21) >> 1) - 0x13), 0, 0);
    if (snd) e_sound(3, 0x40, (uint8_t)-10, 5);
    int16_t rx = (int16_t)tp_random(RW(R_1F));
    e_spawn_actor(0x0b, (int16_t)(RI(R_X) + rx), (int16_t)(RI(R_Y) - 0x0a), 0, 0);
    for (int k = 0; k < 3; k++) {
        rx = (int16_t)tp_random(RW(R_1F));
        int16_t ry = (int16_t)tp_random(RW(R_21));
        e_spawn_actor(0x3c, (int16_t)(RI(R_X) + rx), (int16_t)(RI(R_Y) + ry), 0, 0x0b);
    }
    score += tail == TAIL_2C ? RI(0x2c) : tail;
}

/* s0463_839f: type 3Fh: charging enemy.  State 1 runs (speed 15) in its facing direction,
 * animation from DS:0A8F; randomly or when blocked it stops (state 4) for a while (frames from
 * DS:0A81) and then turns toward its velocity sign.  Quirk: its contact damage ignores the
 * dying / invulnerability checks. */
void e_charger(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(R_0B) = 0xb4; RB(0x12) = 0x32; RB(0x2e) = 5; RB(0x0d) = 1; RW(7) = 1; RB(R_10) = 0;
        return;
    }
    if (st == 4) {
        RB(R_11) = 0;
        W(0x99bc) = 0; W(0x99bc) = e_actor_hit_by_shot();
        if (W(0x99bc) > 0 || RB(0x12) == 0) {
            score += 0x32;
            e_sound(3, 0x40, 0, 0x0d);
            RB(R_11) = 0xff;
            apply_shot_damage(a, B(0x99bd));
            if (RSB(0x12) < 1) { score += 500; e3f_kill(a); return; }
        }
        if (RW(R_13) % 2 == 0) RI(0x24)++;
        if (RI(0x24) > 0x0e) {
            RW(R_0B) = 0xb4; RB(0x0d) = 1; RW(0x24) = 0; RW(0x26) = 0;
            if (RI(7) < 0) RB(R_10) = 0;
            else if (RI(7) > 0) RB(R_10) = 1;
            else RB(R_10) = tp_random(2) == 1 ? 1 : 0;
        } else RW(R_0B) = B(0xa81 + RW(0x24));
        return;
    }
    if (st != 1) return;
    if (e_actor_touches_player()) {
        e_sound(2, 0x40, 5, 4);
        PL_B(R_11) = 0xff; player_y -= 4; player_state = 7; invuln = 0x0a;
        if (health > 0) health -= (int16_t)((int16_t)(difficulty * 5) / 100 + 5);
    }
    if (tp_random(100) == 1) { RW(7) = 0; RB(0x0d) = 4; }
    if (RI(0x26) < 6) RI(0x26)++;
    RW(R_0B) = B(0xa8f + RW(0x26));
    RB(R_11) = 0;
    W(0x99bc) = 0; W(0x99bc) = e_actor_hit_by_shot();
    if (W(0x99bc) > 0 || RB(0x12) == 0) {
        e_sound(3, 0x40, 0, 0x0d);
        RB(R_11) = 0xff;
        apply_shot_damage(a, B(0x99bd));
        if (RSB(0x12) < 1) { e3f_kill(a); return; }
    }
    RW(7) = RB(R_10) ? 0xfff1 : 0x0f;
    if (e_walk(AFP(), (int8_t)RB(7))) RB(0x0d) = 4;
    else if (e_walk(AFP(), 0) == 1) RI(R_Y) += 5;
}

/* s0463_899e: type 40h: stationary biter: touching the player starts its bite animation
 * (state 4, frames 76h..7Eh) which drains health (+2Eh scaled) while touching. */
void e_biter(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        if (!e_on_screen(AFP())) return;
        RW(R_0B) = 0x70; RB(R_10) = 0; RW(7) = 0; RB(0x12) = 0x0a; RB(0x2e) = 2; RB(0x0d) = 1;
        return;
    }
    if (st == 4) {
        if (e_actor_touches_player()) {
            PL_B(R_11) = 0xff;
            if (health > 0) health -= (int16_t)(RB(0x2e) + diff_scale(RB(0x2e)));
        }
        if (RW(R_13) % 2 == 0) return;
        RW(R_0B)++; if (RW(R_0B) > 0x7e) RB(0x0d) = 1;
        return;
    }
    if (st != 1) return;
    if (e_actor_touches_player()) { RW(R_0B) = 0x76; RB(0x0d) = 4; return; }
    W(0x99bc) = e_actor_hit_by_shot();
    if (W(0x99bc) > 0 || RB(0x12) == 0) {
        RB(R_11) = 0xff;
        apply_shot_damage(a, B(0x99bd));
        if (RSB(0x12) < 1) { e3f_kill(a); return; }
    }
    if (RW(R_13) % 2 == 0) return;
    RW(R_0B)++; if (RW(R_0B) > 0x76) RW(R_0B) = 0x70;
}

/* s0463_8ca9: type 41h: wall crawler: slides toward the player along a wall (solid at its top
 * edge, free at mid-height); touching the player switches to a hurting animation (state 4). */
void e_crawler(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(R_0B) = 0xa2; RB(R_10) = 0; RW(7) = 0; RB(0x12) = 0x0a; RB(0x2e) = 0x0a; RB(0x0d) = 1;
        return;
    }
    if (st == 4) {
        if (e_actor_touches_player()) {
            e_sound(2, 0x40, 5, 4);
            PL_B(R_11) = 0xff; player_y -= 4; player_state = 7; invuln = 0x0a;
            if (health > 0) health -= (int16_t)((int16_t)(difficulty * 10) / 100 + 10);
            if (RW(R_13) % 2 == 0) return;
            RW(R_0B) = RW(R_0B) == 0xa8 ? 0xa7 : 0xa8;
        } else { RB(0x0d) = 1; RW(R_0B) = 0xa7; }
        return;
    }
    if (st != 1) return;
    if (e_actor_touches_player()) { RW(R_0B) = 0xa8; RB(0x0d) = 4; return; }
    W(0x99bc) = e_actor_hit_by_shot();
    if (W(0x99bc) > 0 || RB(0x12) == 0) {
        e_sound(3, 0x40, 0, 0x0d);
        score += 100;
        RB(R_11) = 0xff;
        apply_shot_damage(a, B(0x99bd));
        if (RSB(0x12) < 1) { score += 500; e3f_kill(a); return; }
    }
    if (player_x < RI(R_X) && e_solid_at(RW(R_X), RW(R_Y)) &&
        !e_solid_at(RW(R_X), (uint16_t)(RW(R_Y) + (RW(R_21) >> 1)))) {
        RI(R_X) -= 3; RW(R_0B)++; if (RW(R_0B) > 0xa7) RW(R_0B) = 0xa2;
    }
    if (player_x > RI(R_X) && e_solid_at((uint16_t)(RW(R_X) + RW(R_1F)), RW(R_Y)) &&
        !e_solid_at((uint16_t)(RW(R_X) + RW(R_1F)), (uint16_t)(RW(R_Y) + (RW(R_21) >> 1)))) {
        RI(R_X) += 3; RW(R_0B)++; if (RW(R_0B) > 0xa7) RW(R_0B) = 0xa2;
    }
}

/* s0463_908f: type 42h: shield walker: patrols, turning at walls; shots of type 25h coming
 * from the side it faces are absorbed (the shot is removed). */
void e_shield_walker(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(R_0B) = 0xa9; RB(0x12) = 0x1e; RB(0x2e) = 0x14; RW(7) = 0xfffc; RB(0x0d) = 1;
        if (tp_random(2) == 1) { RW(7) = (uint16_t)-RI(7); RB(R_10) = 0; }
        return;
    }
    if (st != 1) return;
    if (e_actor_touches_player()) {
        e_sound(3, 0x40, 5, 4);
        PL_B(R_11) = 0xff; player_y -= 4; player_state = 7; invuln = 0x0a;
        if (health > 0) health -= (int16_t)((int16_t)(difficulty * 0x14) / 100 + 0x14);
    }
    RB(R_11) = 0;
    W(0x99bc) = 0; W(0x99bc) = e_actor_hit_by_shot();
    uint16_t sh = SHOT(B(0x99bc));
    if (B(sh) == 0x25 && ((player_x < RI(R_X) && RB(R_10) == 0) || (player_x > RI(R_X) && RB(R_10) != 0))) {
        B(sh) = 0;
    } else if (W(0x99bc) > 0) {
        e_sound(3, 0x40, 0, 0x0d);
        score += 0x32;
        RB(R_11) = 0xff;
        apply_shot_damage(a, B(0x99bd));
        if (RSB(0x12) < 1) { score += 200; e3f_kill_t(a, 200); return; }
    }
    if (e_walk(AFP(), 0) == 1) RI(R_Y) += 5;
    if (e_walk(AFP(), (int8_t)RB(7))) RW(7) = (uint16_t)-RI(7);
    RB(R_10) = RI(7) < 0 ? 1 : 0;
    if (RW(R_13) % 2 == 0) RW(R_0B)++;
    if (RW(R_0B) > 0xac) RW(R_0B) = 0xa9;
}

/* s0463_9424: type 44h: ceiling crawler that shuttles left/right along a wall edge
 * (frames from DS:0A96).  Invulnerable (never checks shots). */
void e_shuttle(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(R_0B) = 0x100; RB(R_10) = 0; RW(7) = 1; RB(0x12) = 0x0a; RB(0x2e) = 0x0a; RB(0x0d) = 1; RW(0x24) = 1;
        return;
    }
    if (st != 1) return;
    if (e_actor_touches_player()) {
        e_sound(2, 0x40, 5, 4);
        PL_B(R_11) = 0xff; player_y -= 4; player_state = 7; invuln = 0x0a;
        if (health > 0) health -= (int16_t)((int16_t)difficulty / 100 + 1);
    }
    if (RI(7) < 0 && e_solid_at(RW(R_X), RW(R_Y)) && !e_solid_at(RW(R_X), (uint16_t)(RW(R_Y) + (RW(R_21) >> 1))))
        RI(R_X) -= 4;
    else RW(7) = 1;
    if (RI(7) > 0 && e_solid_at((uint16_t)(RW(R_X) + RW(R_1F)), RW(R_Y)) &&
        !e_solid_at((uint16_t)(RW(R_X) + RW(R_1F)), (uint16_t)(RW(R_Y) + (RW(R_21) >> 1))))
        RI(R_X) += 4;
    else RW(7) = 0xffff;
    RW(R_0B) = W(0xa94 + RW(0x24) * 2);
    if (RW(R_13) % 4 == 0) { RI(0x24)++; if (RI(0x24) > 4) RW(0x24) = 1; }
}

/* s0463_95b2: type 45h: destructible target (100 hp; every hit removes the shot).  Destroyed:
 * +1000, message sequence DS:0A9E, five rounds of explosions, a 2-frame camera jolt, then it
 * stays as a hidden state-2 record. */
void e_target(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) { RW(R_0B) = 0x118; RB(0x12) = 0x64; RB(0x2e) = 0; RB(0x0d) = 1; return; }
    if (st == 1) {
        W(0x99bc) = e_actor_hit_by_shot();
        RB(R_11) = 0;
        if (W(0x99bc) > 0 || RB(0x12) == 0) {
            e_sound(3, 0x40, 0, 0x0d);
            RB(R_11) = 0xff;
            score += 100;
            apply_shot_damage(a, B(0x99bd));
            B(SHOT(B(0x99bc))) = 0;
            if (RSB(0x12) <= 0) RB(0x0d) = 3;
        }
        if (RW(R_13) % 4 == 0) { RW(R_0B)++; if (RW(R_0B) > 0x11b) RW(R_0B) = 0x118; }
        return;
    }
    if (st == 3) {
        score += 1000;
        e_sound(2, 0x40, 0, 8);
        e_msg_start(((uint32_t)DSEG << 16) | 0xa9e, 5);
        for (int i = 1; i <= 5; i++) {
            int16_t rx = (int16_t)tp_random(0x3c), ry = (int16_t)tp_random(0x3c);
            e_spawn_shot(7, (int16_t)(RI(R_X) - 0x14 + rx), (int16_t)(RI(R_Y) - 0x1e + ry), 0, 0, 0x7f);
            for (int k = 0; k < 2; k++) {
                rx = (int16_t)tp_random(0x3c); ry = (int16_t)tp_random(0x3c);
                e_spawn_actor(0x30, (int16_t)(RI(R_X) - 0x14 + rx), (int16_t)(RI(R_Y) - 0x1e + ry), 0, 9);
            }
        }
        RB(0x0d) = 4; cam_y -= 2;
        return;
    }
    if (st == 4) { cam_y += 2; RB(0x0d) = 2; return; }
    if (st == 2) RB(R_23) = 1;
}

/* s0463_9815: type 4Eh: floating homer: drifts 1 px/frame toward the player, blocked by walls. */
void e_homer(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) { RW(R_0B) = 0x1b5; RB(0x0d) = 1; return; }
    if (st != 1) return;
    RW(R_0B)++; if (RW(R_0B) > 0x1ba) RW(R_0B) = 0x1b5;
    if (player_x < RI(R_X) && !e_solid_at(RW(R_X), (uint16_t)(RW(R_Y) + (RW(R_21) >> 1)))) RI(R_X)--;
    if (player_x > RI(R_X) && !e_solid_at((uint16_t)(RW(R_X) + RW(R_1F)), (uint16_t)(RW(R_Y) + (RW(R_21) >> 1)))) RI(R_X)++;
    if (player_y < RI(R_Y) && !e_solid_at((uint16_t)(RW(R_X) + (RW(R_1F) >> 1)), RW(R_Y))) RI(R_Y)--;
    if (player_y > RI(R_Y) && !e_solid_at((uint16_t)(RW(R_X) + (RW(R_1F) >> 1)), (uint16_t)(RW(R_Y) + RW(R_21)))) RI(R_Y)++;
    if (e_actor_touches_player() && invuln == 0) {
        e_sound(3, 0x40, 5, 4);
        PL_B(R_11) = 0xff; player_y -= 4; player_state = 7; invuln = 0x0a;
        if (health > 0) health -= (int16_t)((int16_t)(difficulty * 0x28) / 100 + 0x28);
    }
}

/* s0463_999f / s0463_9ccd: types 4Fh / 50h: fast patroller (speed 3, turns at walls).  The two
 * differ only in frames and in which way the sprite faces. */
static void patroller(uint16_t f0, uint8_t neg_mirror);
void e_patroller(void) { patroller(0x1cb, 0); }
void e_patroller2(void) { patroller(0x1cf, 1); }
static void patroller(uint16_t f0, uint8_t neg_mirror)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) { RW(R_0B) = f0; RB(0x0d) = 1; return; }
    if (st != 1) return;
    if (RW(0x2c) == 0) { RB(0x12) = 0x32; RB(0x2e) = 0x0a; RW(0x2c) = 1; RW(7) = 3; }
    if (e_walk(AFP(), (int8_t)RB(7))) RW(7) = (uint16_t)-RI(7);
    RB(R_10) = (RI(7) < 0) == neg_mirror;
    if (RW(R_13) % 3 == 0) { RW(R_0B)++; if (RW(R_0B) > f0 + 3) RW(R_0B) = f0; }
    if (e_actor_touches_player() && invuln == 0) {
        e_sound(3, 0x40, 5, 4);
        PL_B(R_11) = 0xff; player_y -= 4; player_state = 7; invuln = 0x0a;
        if (health > 0) health -= (int16_t)((int16_t)(difficulty * 0x14) / 100 + 0x14);
    }
    W(0x99bc) = e_actor_hit_by_shot();
    if (W(0x99bc) == 0 && RB(0x12) != 0) return;
    e_sound(3, 0x40, 0, 0x0d);
    score += 10;
    RB(R_11) = 0xff;
    apply_shot_damage(a, B(0x99bd));
    if (RSB(0x12) >= 1) return;
    score += 100;
    RB(R_TYPE) = 0; RB(R_11) = 0;
    e_sound(3, 0x40, (uint8_t)-10, 5);
    for (int k = 0; k < 3; k++) {
        int16_t rx = (int16_t)tp_random(RW(R_1F));
        e_spawn_actor(0x0b, (int16_t)(RI(R_X) + rx), (int16_t)(RI(R_Y) - 0x0a), 0, 0);
    }
    for (int k = 0; k < 3; k++) {
        int16_t rx = (int16_t)tp_random(0x0f), ry = (int16_t)tp_random(0x0f);
        e_spawn_actor(0x30, (int16_t)(RI(R_X) + rx), (int16_t)(RI(R_Y) + ry), 0, 9);
    }
    score += RI(0x2c);
}

/* shared hurt + shot handling of type 51h; returns 1 if the actor died */
static int jumper_common(uint16_t a)
{
    if (e_actor_touches_player()) {
        e_sound(3, 0x40, 5, 4);
        PL_B(R_11) = 0xff; player_y -= 4; player_state = 7; invuln = 0x0a;
        if (health > 0) health -= (int16_t)((int16_t)(difficulty * 10) / 100 + 10);
    }
    RB(R_11) = 0;
    W(0x99bc) = 0; W(0x99bc) = e_actor_hit_by_shot();
    if (W(0x99bc) > 0 || RB(0x12) == 0) {
        e_sound(3, 0x40, 0, 0x0d);
        score += 10;
        RB(R_11) = 0xff;
        apply_shot_damage(a, B(0x99bd));
        if (RSB(0x12) < 1) {
            e_sound(3, 0x40, 0, 5);
            score += 100;
            e3f_kill_ts(a, TAIL_2C, 0);
            return 1;
        }
    }
    return 0;
}

/* s0463_9ffb: type 51h: jumper: patrols (speed 4); when the player is within 80 px in front of
 * it, it leaps (state 4, arc frames from DS:0AC2), then (state 6) snaps to the floor. */
void e_jumper(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(R_0B) = 0x1ae; RB(0x0d) = 1; RB(0x12) = 0x14; RB(0x2e) = 5; RW(7) = 4;
        if (tp_random(2) == 1) RW(7) = (uint16_t)-RI(7);
        return;
    }
    if (st == 1) {
        if (jumper_common(a)) return;
        if (e_walk(AFP(), (int8_t)RB(7))) RW(7) = (uint16_t)-RI(7);
        RB(R_10) = RI(7) < 0 ? 0 : 1;
        if (RW(R_13) % 3 == 0) { RW(R_0B)++; if (RW(R_0B) > 0x1b1) RW(R_0B) = 0x1ae; }
        int16_t d = (int16_t)(player_x - RI(R_X));
        if (d < 0) d = (int16_t)-d;
        if (d < 0x50) {
            if (player_x < RI(R_X) && RB(R_10) == 0) { RB(0x0d) = 4; RW(0x24) = 0; }
            if (player_x > RI(R_X) && RB(R_10) != 0) { RB(0x0d) = 4; RW(0x24) = 1; RW(R_0B) = 0x1b2; }
        }
        return;
    }
    if (st == 4) {
        if (jumper_common(a)) return;
        if (RW(R_13) % 2 == 0) RI(0x24)++;
        if (RI(0x24) > 5) { RB(0x0d) = 6; return; }
        RW(R_0B) = W(0xac0 + RW(0x24) * 2);
        if (RW(R_0B) == 0) RW(R_0B) = 0x1b2;
        int16_t t = RI(0x24);
        if (t == 2) { RI(R_Y) -= 3; RI(R_X) += (int16_t)(RI(7) * 3); }
        else if (t == 3) RI(R_X) += (int16_t)(RI(7) * 3);
        else if (t == 4) { RI(R_Y) += 3; RI(R_X) += (int16_t)(RI(7) * 3); }
        return;
    }
    if (st != 6) return;
    RW(R_0B) = 0x1b2;
    uint16_t cx = (uint16_t)(RW(R_X) + (RW(R_1F) >> 1));
    if (e_solid_at(cx, (uint16_t)(RW(R_Y) + RW(R_21) - 1))) {
        do RI(R_Y)--; while (e_solid_at(cx, (uint16_t)(RW(R_Y) + RW(R_21))));
        RI(R_Y)++;
    } else {
        do RI(R_Y)++; while (!e_solid_at(cx, (uint16_t)(RW(R_Y) + RW(R_21))));
    }
    RB(0x0d) = 1;
}

static int dasher_common(uint16_t a)
{
    if (e_actor_touches_player()) {
        e_sound(3, 0x40, 5, 4);
        PL_B(R_11) = 0xff; player_y -= 4; player_state = 7; invuln = 0x0a;
        if (health > 0) health -= (int16_t)((int16_t)(difficulty * 3) / 100 + 3);
    }
    RB(R_11) = 0;
    W(0x99bc) = 0; W(0x99bc) = e_actor_hit_by_shot();
    if (W(0x99bc) > 0 || RB(0x12) == 0) {
        e_sound(3, 0x40, 0, 0x0d);
        score += 10;
        RB(R_11) = 0xff;
        apply_shot_damage(a, B(0x99bd));
        if (RSB(0x12) < 1) {
            e_sound(3, 0x40, 0, 5);
            score += 300;
            e3f_kill_ts(a, TAIL_2C, 0);
            return 1;
        }
    }
    return 0;
}

/* s0463_a771: type 52h: dasher: slow patrol (speed 1); at random (1/50) dashes at 10x speed
 * (state 4, flickering facing) until it hits a wall. */
void e_dasher(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) {
        RW(R_0B) = 0x1c6; RB(0x0d) = 1; RB(0x12) = 0x14; RB(0x2e) = 5; RW(7) = 1;
        if (tp_random(2) == 1) RW(7) = (uint16_t)-RI(7);
        return;
    }
    if (st == 1) {
        if (RW(0x2c) == 0) { RB(0x12) = 0x3c; RB(0x2e) = 0x0f; RW(0x2c) = 1; }
        if (dasher_common(a)) return;
        if (e_walk(AFP(), 0) == 1) RI(R_Y) += 5;
        if (e_walk(AFP(), (int8_t)RB(7))) RW(7) = (uint16_t)-RI(7);
        RB(R_10) = RI(7) > 0 ? 1 : 0;
        if (RW(R_13) % 2 == 0) { RW(R_0B)++; if (RW(R_0B) > 0x1c9) RW(R_0B) = 0x1c6; }
        if (tp_random(0x32) == 10) RB(0x0d) = 4;
        return;
    }
    if (st != 4) return;
    if (dasher_common(a)) return;
    if (e_walk(AFP(), 0) == 1) RI(R_Y) += 5;
    if (e_walk(AFP(), (int8_t)(uint8_t)(RW(7) * 10))) { RW(7) = (uint16_t)-RI(7); RB(0x0d) = 1; }
    RB(R_10) = RW(R_13) % 2 == 0 ? 1 : 0;
    RW(R_0B) = 0x1ca;
}

/* s0463_8050: type 09h: flyer following the looping 188-step path at DS:090A (dx, dy bytes).
 * Contact and shots are only checked every third frame. */
void e_flyer(void)
{
    uint16_t a = REC();
    uint8_t st = RB(0x0d);
    if (st == 0) { RW(R_0B) = 0x8a; RB(0x2e) = 5; RB(0x0d) = 1; RW(0x24) = 0x1f4; return; }
    if (st != 1) return;
    if (RW(0x2c) == 0) { RB(0x12) = 5; RW(0x2c) = 1; }
    RI(0x24)++; if (RI(0x24) > 0xbc) RW(0x24) = 1;
    RI(7) = SB(0x908 + RW(0x24) * 2);
    RI(R_X) += RI(7);
    RI(R_Y) += SB(0x909 + RW(0x24) * 2);
    if (RI(7) < 0) RB(R_10) = 1;
    if (RI(7) > 0) RB(R_10) = 0;
    if (RW(R_13) % 3 != 0) return;
    RW(R_0B)++; if (RW(R_0B) > 0x8d) RW(R_0B) = 0x8a;
    if (e_actor_touches_player()) {
        e_sound(3, 0x40, 5, 4);
        PL_B(R_11) = 0xff; player_y -= 4; player_state = 7; invuln = 0x0a;
        if (health > 0) health -= (int16_t)((int16_t)(difficulty * 0x0f) / 100 + 0x0f);
    }
    RB(R_11) = 0;
    W(0x99bc) = 0; W(0x99bc) = e_actor_hit_by_shot();
    if (W(0x99bc) == 0 && RB(0x12) != 0) return;
    e_sound(3, 0x40, 0, 0x0d);
    RB(R_11) = 0xff;
    score += 0x32;
    apply_shot_damage(a, B(0x99bd));
    if (RSB(0x12) < 1) {
        e_sound(3, 0x40, 0, 5);
        score += 500;
        e3f_kill_ts(a, TAIL_2C, 0);
    }
}

/* refresh the record's +1Fh/+21h from its current frame's width/height */
static void refresh_size(uint16_t a)
{
    uint16_t f = (uint16_t)(RW(R_0B) * 21);
    RW(R_1F) = W((uint16_t)(f + 0xc39b));
    RW(R_21) = W((uint16_t)(f + 0xc39d));
}

/* s0463_b1aa: one logic tick for every actor (slots 1..6Eh) and shot (1..19h): dispatch on type,
 * then refresh the size fields from the frame (actors of types 0Fh, 31h, 32h, 38h keep their own
 * size: doors and trigger zones).  Note empty slots are refreshed too. */
/* one actor's step (actor_iter); split out of s0463_b1aa for the Enhanced wide views */
void e_update_actor(void)
{
        switch (B(ACT(actor_iter))) {
        case 0x06: e_nozzle_flame(); break;
        case 0x03: e_brute(0x14, 0x5a, 0x60, 0x5e); break;
        case 0x04: e_brute(0x14, 0x61, 0x67, 0x65); break;
        case 0x05: e_walker(0x14, 0x96, 0x9a, 0x9b, 0x9b, 0x10, 0x0b, 0x1e, 4, 1, 4); break;
        case 0x4c: e_walker(0x14, 0x1a5, 0x1a8, 0x9b, 0x9b, 0x10, 0x0b, 0x1e, 4, 1, 4); break;
        case 0x4d: e_walker(0x14, 0x1bb, 0x1be, 0x9b, 0x9b, 0x10, 0x0b, 0x1e, 4, -0x0a, 4); break;
        case 0x4a: e_robot(); break;
        case 0x0c: e_walker(0x14, 0x9c, 0xa0, 0xa1, 0xa1, 0x10, 0x1c, 0x1e, 5, 1, 0x0f); break;
        case 0x0d: e_walker(0x32, 0xc5, 0xc8, 0x2a, 0x30, 0x20, 0x4b, 0x40, 4, 1, 2); break;
        case 0x19: e_walker(0x0a, 0xfa, 0xff, 0x2a, 0x30, 0x13, 0x13, 0x40, 4, 1, 2); break;
        case 0x0e: e_static_enemy(0x1e, 0x70, 0x76, 0x2a, 0x30, 3, 2, 1); break;
        case 0x09: e_flyer(); break;
        case 0x17: e_crumble(); break;
        case 0x13: e_rock_dropper(); break;
        case 0x14: e_rock(); break;
        case 0x12: e_hatcher(); break;
        case 0x18: e_explosion(); break;
        case 0x3c: e_spark(); break;
        case 0x0f: e_door(); break;
        case 0x0a: e_health_pickup(); break;
        case 0x16: e_crate(); break;
        case 0x15: e_smoke(); break;
        case 0x1a: e_jet_puff(); break;
        case 0x1b: e_captive_1b(); break;
        case 0x1c: e_captive_1c(); break;
        case 0x4b: e_captive_4b(); break;
        case 0x11: e_jet_hazard(); break;
        case 0x1d: e_spawner_1d(); break;
        case 0x1e: e_spawner_1e(); break;
        case 0x20: e_proj_v(); break;
        case 0x1f: e_proj_h(); break;
        case 0x21: e_crusher(); break;
        case 0x22: e_forcefield(); break;
        case 0x23: e_lever(); break;
        case 0x24: e_disk(); break;
        case 0x26: e_generator(); break;
        case 0x28: e_anim_28(); break;
        case 0x29: e_indicator(); break;
        case 0x2a: e_exit_lift(); break;
        case 0x2b: e_breakable(); break;
        case 0x2c: e_marker(); break;
        case 0x2d: e_bubble(); break;
        case 0x2f: e_access_code(); break;
        case 0x0b: e_coin(); break;
        case 0x30: e_debris(); break;
        case 0x31: e_shoot_trigger(); break;
        case 0x32: e_touch_trigger(); break;
        case 0x35: e_powerup(); break;
        case 0x36: e_checkpoint(); break;
        case 0x38: e_tile_anim(); break;
        case 0x3a: e_boss_3a(); break;
        case 0x3b: e_boss_spit(); break;
        case 0x48: e_boss_48(); break;
        case 0x49: e_boss_throw(); break;
        case 0x3d: e_boss_3d(); break;
        case 0x3e: e_boss_bomb(); break;
        case 0x46: e_boss_46(); break;
        case 0x47: e_boss_orb(); break;
        case 0x3f: e_charger(); break;
        case 0x40: e_biter(); break;
        case 0x41: e_crawler(); break;
        case 0x42: e_shield_walker(); break;
        case 0x43: e_forcefield2(); break;
        case 0x44: e_shuttle(); break;
        case 0x45: e_target(); break;
        case 0x4e: e_homer(); break;
        case 0x4f: e_patroller(); break;
        case 0x50: e_patroller2(); break;
        case 0x51: e_jumper(); break;
        case 0x52: e_dasher(); break;
        default: break;
        }
        uint16_t a = ACT(actor_iter);
        uint8_t t = RB(R_TYPE);
        if (!(t == 0x0f || t == 0x31 || t == 0x32 || t == 0x38)) refresh_size(a);
}

void e_update_actors(void)
{
    for (actor_iter = 1; ; actor_iter++) {
        e_update_actor();
        if (actor_iter == ACTOR_MAX) break;
    }
    for (actor_iter = 1; ; actor_iter++) {
        switch (B(SHOT(actor_iter))) {
        case 0x10: e_shot_scatter(); break;
        case 0x07: e_shot_puff(); break;
        case 0x08: e_shot_grenade(); break;
        case 0x25: e_shot_flame(); break;
        case 0x27: e_shot_missile(); break;
        case 0x2e: e_shot_bomb(); break;
        case 0x33: e_shot_throw(); break;
        case 0x37: e_shot_splash(); break;
        default: break;
        }
        refresh_size(SHOT(actor_iter));
        if (actor_iter == SHOT_MAX) break;
    }
}

/* PC-speaker tone for the timer ISR (Crt Sound / NoSound); the platform plays it */
void (*e_speaker_hook)(uint16_t hz);   /* 0 = off */

/* s0463_bc75: step the PC-speaker tone sequence started by e_sound() (CFG device 0) */
void e_speaker_tick(void)
{
    if (B(0xaa77) > B(0xaa78)) return;
    if (B(0xf718) == 0 && e_speaker_hook)
        e_speaker_hook((uint16_t)((int16_t)(int8_t)B(0xaa76) * 200 + W(0xaa78 + B(0xaa77) * 2)));
    B(0xaa77)++;
    if (B(0xaa77) > B(0xaa78) && e_speaker_hook) e_speaker_hook(0);
}

/* hardware joystick read (s10b2_0000) for the platform layer; fills DS:B984/B986 */
void (*e_joy_read_hook)(void);

/* s0463_bccd (body of the INT 8 handler at bcc5, PIT at 3 x 18.2 Hz = 54.6 Hz): input polling,
 * tick counter, speaker/message sequencers and palette cycling.  Chaining to the BIOS handler on
 * every third tick is the platform's business. */
void e_timer_tick(void)
{
    B(0x0b90)++;
    if (B(0x3908)) {                         /* s10b2_005b: joystick -> DS:B988.. */
        for (int i = 0; i < 6; i++) B(0xb988 + i) = 0;
        if (e_joy_read_hook) e_joy_read_hook();
        if (W(0xb984) <= W(0xb978)) B(0xb988) = 1; else if (W(0xb984) >= W(0xb97a)) B(0xb989) = 1;
        if (W(0xb986) <= W(0xb97c)) B(0xb98a) = 1; else if (W(0xb986) >= W(0xb97e)) B(0xb98b) = 1;
    }
    if (B(0x054c) == 0) in_poll();
    if (B(0x0b94)) return;
    B(0x0b94) = 1;
    W(0x0b92)++;
    W(0x0ec4)++;
    e_speaker_tick();
    e_msg_tick();
    if (W(0x0b92) % 3 == 0 && B(0xf2d6)) {
        for (int i = 1; i <= 5; i++)
            if (W(0xf2ca + i * 2) > 0) g_pal_cycle(B(0xf2cb + i * 2), B(0xf2ca + i * 2), 1);
        B(0x0b95) = 5;                       /* the loop variable is a global */
        if (B(0xf74c) && W(0x9896) > 0) g_pal_cycle(0xe0, 0xfe, 1);
    }
    B(0x0b94) = 0;
}
