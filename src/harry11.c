/* HARRY11.-0: new game set-up.  The difficulty screen (DL.PCX, three choices with an animated
 * box), then the mission screen (MISSIONS.PCX, four pictures; mission 4 needs missions 1-3 done).
 * Writes difficulty, mission and zone 1 to HARRY.CFG and exits with 0; Esc exits with FDh.
 * "CHEAT m z" on the command line just stores mission m, zone z.  With "SHWR" (the shareware
 * build's flag) only mission 1 can be picked. */
#include <stdio.h>
#include <string.h>
#include "mem.h"
#include "sys.h"
#include "gfx.h"
#include "vf.h"
#include "game.h"
#include "fe.h"
#include "menus.h"

static const fe_module M = {
    .file = "HARRY11.-0", .dgroup = 0x05ad,
    .sys = { .heap = 0x0da2, .rand = 0x0dca, .tmp = 0xd390 },
    .u = { .cfg = 0xd02a, .keys = 0x8e5c, .keysnap = 0x8148, .inputs = 0x8140, .joyin = 0xd00e, .swap = 0x0202,
           .demo = 0x0d8c, .keys_held = 0x8f5e, .last_scan = 0x8f5d,
           .vf_eof = 0xccee, .vf_size = 0xcd0e, .vf_open = 0xce20, .vf_disk = 0xce21, .vf_bank = 0xcd12,
           .pal_file = 0xc860, .pal_work = 0x92ee, .pal_cur = 0x95ee, .pcx_now = 0x051d, .vga_bank = 0x0514,
           .text_x = 0xc838, .bigfont = 0x906a, .font = 0 },
    .isr_count = 0x01f6, .isr_busy = 0x01fa, .isr_ticks = 0x01f8, .tick_count = 0x0520, .no_poll = 0x0022,
    .joy_on = 0x0df0, .cyc_on = 0xc82e, .cyc_table = 0xc822, .radar_count = 0x6d7e,
    .slowpal = 0xd05b, .bank_fn = 0xc830, .page_fn = 0xc834,
};
const fe_module *harry11_module(void) { return &M; }

#define KS(k)    B(0x8148 + (k))
#define IN(i)    B(0x8140 + (i))
#define HELD     B(0x8f5e)                 /* keys down */
#define CFG(o)   B(0xd02a + (o))
#define MSEL     B(0x0de4)                 /* mission 1..4 */
#define MMAX     W(0x0dde)                 /* highest mission on offer */
#define CHOSEN   B(0x0de2)
#define DELAYCNT W(0x0de6)
#define UNLOCKED B(0x0dea)

static void wait_retrace(void) { if (g_vsync_hook) g_vsync_hook(); }
static void spin(void) { tp_idle(); }
static uint32_t pstr(const char *s)
{
    uint8_t *d = FP(SCRATCH(0x200)); size_t n = strlen(s); if (n > 255) n = 255;
    d[0] = (uint8_t)n; memcpy(d + 1, s, n); return SCRATCH(0x200);
}
static void pcx(const char *name) { g_screen(0); g_load_pcx(pstr(name)); g_screen(1); }
static void text(uint16_t x, uint16_t y, const char *s) { g_bigtext(x, y, pstr(s)); }

static int any_key(void) { return KS(0x48) | KS(0x50) | IN(2) | IN(3) | IN(4) | KS(0x1c) | KS(0x1d) | KS(0x39) | KS(1); }

/* s0000_00b6: difficulty (0 easy, 1 normal, 2 hard) */
static void difficulty(void)
{
    pcx("dl.pcx");
    mn_difficulty();                      /* Enhanced: the words over the wordless picture */
    CHOSEN = 0;
    uint16_t sel = 1;
#define BOX(c) fe_frame_box(0x69, (uint16_t)(sel * 12 + 0x5f), 0xc8, (uint16_t)(sel * 12 + 0x6b), (uint8_t)(c))
    for (;;) {
        FE_WAIT_WHILE(any_key());
        /* box colour 60h..6Fh and back; a key cuts it short after one more frame */
        uint16_t c;
        for (c = 0x60; ; c++) { wait_retrace(); if (any_key()) break; BOX(c); if (c == 0x6f) break; }
        for (c = 0x6f; ; c--) { wait_retrace(); if (any_key()) break; BOX(c); if (c == 0x60) break; }
        if (!any_key()) continue;
        BOX(0);
        if ((KS(0x48) || IN(2)) && sel > 0) sel--;
        if ((KS(0x50) || IN(3)) && sel < 2) sel++;
        if (KS(1)) tp_halt(0xfd);
        if (mn_enabled) mn_difficulty_note(sel);
        else if (sel == 0) text(0x1e, 0x8c, "Easier monsters, Cheaper weapons.");
        else if (sel == 1) fe_fill_block(0, 0x8c, 0x140, 0xa0, 0);
        else if (sel == 2) text(0x19, 0x8c, "Harder monsters, Expensive weapons.");
        if (!(IN(4) | KS(0x1c) | KS(0x1d) | KS(0x39))) continue;
        CFG(0x29) = sel == 0 ? 0xce : sel == 1 ? 0 : 0x32;
        m_save_cfg();
        return;
    }
#undef BOX
}

/* the mission screen with the four picture frames */
static void mission_screen(void)
{
    pcx("missions.pcx");
    text(0x55, 0x14, "CHOOSE YOUR MISSION");
    fe_rect(9, 0x37, 0x9c, 0x7c, 0);
    fe_rect(0xa0, 0x37, 0x133, 0x7c, 0);
    fe_rect(9, 0x7f, 0x9c, 0xc4, 0);
    fe_rect(0xa0, 0x7f, 0x133, 0xc4, 0);
}

/* a "not available" picture until a key, then the mission screen again */
static void refuse(const char *name)
{
    pcx(name);
    CHOSEN = 0;
    FE_WAIT_WHILE(HELD);
    FE_WAIT_WHILE(!HELD);
    mission_screen();
    /* the original's reload of MISSIONS.PCX takes several timer ticks, so the input poll has
       seen the key that ended the refusal before the caller waits for it to be let go; the
       port's load takes no time, so it waits for one tick here (otherwise the same key press
       refused a second time) */
    uint16_t t = W(M.tick_count);
    while (W(M.tick_count) == t) tp_idle();
}

static void frame(uint8_t c)               /* box around mission MSEL (corners at DS:2 + 8 * (n - 1)) */
{
    uint16_t t = (uint16_t)(MSEL * 8);
    fe_rect(W(t - 6), W(t - 4), W(t - 2), W(t), c);
}

/* s0000_03a3 */
void harry11_main(void)
{
    fe_units_init();
    if (tp_argc > 1) {
        char a[300]; size_t n = strlen(tp_argv[1]); if (n > 255) n = 255;
        memcpy(a, tp_argv[1], n); a[n] = 0;
        if (!strcmp(a, "CHEAT")) {
            CFG(0x13) = (uint8_t)fe_val(tp_argc > 2 ? tp_argv[2] : "");
            CFG(0x14) = (uint8_t)fe_val(tp_argc > 3 ? tp_argv[3] : "");
            m_save_cfg();
            tp_halt(0);
        }
    }
    UNLOCKED = CFG(0x15) && CFG(0x16) && CFG(0x17);
    fe_init_screen();
    g_load_bigfont(pstr("harry1.jft"));
    difficulty();
    mission_screen();
    MSEL = 1;
    MMAX = UNLOCKED ? 4 : 3;
    CHOSEN = 0;
    int shareware = tp_has_param("SHWR");
    int first = 1;
    for (;;) {
        frame(0xff);
        /* The original goes straight on to the mission choice, where a held Enter/fire/space
           chooses at once; under DOS, loading MISSIONS.PCX took long enough for the key that
           chose the difficulty to be let go.  The port's load is instant, so it waits for that
           release once here (otherwise mission 1 is always picked without the screen showing). */
        if (first) { FE_WAIT_WHILE(IN(4) | KS(0x1c) | KS(0x1d) | KS(0x39)); first = 0; }
        do {
            FE_POINT();
            if (IN(4) | KS(0x1c) | KS(0x1d) | KS(0x39)) CHOSEN = 1;
            if (KS(1)) tp_halt(0xfd);
            if (IN(0) | IN(1) | IN(2) | IN(3) | CHOSEN) break;
            spin();
        } while (1);
        DELAYCNT = 0;
        frame(0);
        if (IN(0) && MSEL > 1) MSEL--;
        if (IN(1) && MSEL < 4) {
            if (shareware) refuse("miss-c.pcx");
            else if (MSEL < MMAX) MSEL++;
            else refuse("miss4jag.pcx");
        }
        if (IN(2) && MSEL > 2) MSEL = (uint8_t)(MSEL - 2);
        if (IN(3) && MSEL < 3) {
            if (shareware) refuse("miss-c.pcx");
            else if (MSEL + 2 <= MMAX) MSEL = (uint8_t)(MSEL + 2);
            else refuse("miss4jag.pcx");
        }
        /* until the direction is let go (and a 65535-pass busy count, which the port skips) */
        FE_WAIT_WHILE(IN(0) | IN(1) | IN(2) | IN(3));
        DELAYCNT = 0xffff;
        if (CHOSEN) break;
    }
    CFG(0x13) = MSEL; CFG(0x14) = 1;
    m_save_cfg();
    tp_halt(0);
}
