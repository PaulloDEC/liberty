/* HARRY0.-0: the set-up screen (CONFIG2.PCX), driven by BIOS keys:
 *   S Sound Blaster (if one was found), P PC speaker, N no sound, M music on/off (Sound Blaster
 *   only), T turbo on/off, C joystick centring, K redefine the six game keys, Enter / Esc save
 *   HARRY.CFG and leave (exit code 0).
 * The card is found by a DSP probe or from the BLASTER variable (A<port> I<irq>); without the
 * variable, choosing S shows GC2.PCX (the port / IRQ defaults note) until a key.  The port's DOS
 * environment is empty unless h0_blaster_hook supplies a BLASTER string. */
#include <stdio.h>
#include <string.h>
#include "mem.h"
#include "sys.h"
#include "gfx.h"
#include "vf.h"
#include "game.h"
#include "fe.h"
#include "menus.h"

const char *(*h0_blaster_hook)(void);
extern void (*m_kb_bios_hook)(int on);

static const fe_module M = {
    .file = "HARRY0.-0", .dgroup = 0x050d,
    .sys = { .heap = 0x0842, .rand = 0x086a, .tmp = 0x4cf4 },
    .u = { .cfg = 0x498e, .keys = 0x0882, .keys_held = 0x0984, .last_scan = 0x0983,
           .vf_eof = 0x466c, .vf_size = 0x468c, .vf_open = 0x479e, .vf_disk = 0x479f, .vf_bank = 0x4690,
           .pal_file = 0x42a0, .pal_work = 0x0d2e, .pal_cur = 0x102e, .pcx_now = 0x000b,
           .text_x = 0x4278, .bigfont = 0x0aaa },
    .slowpal = 0x49bf, .bank_fn = 0x4270, .page_fn = 0x4274,
};
const fe_module *harry0_module(void) { return &M; }

#define CFG(o)    B(0x498e + (o))
#define KEY       B(0x0880)                /* last key (extended: scan + 80h) */
#define SB_FOUND  B(0x0881)
#define BLASTER   B(0x087e)                /* BLASTER variable valid */
#define HELD      B(0x0984)
#define LAST      B(0x0983)

static void spin(void) { tp_idle(); }
static uint32_t pstr(const char *s)
{
    uint8_t *d = FP(SCRATCH(0x200)); size_t n = strlen(s); if (n > 255) n = 255;
    d[0] = (uint8_t)n; memcpy(d + 1, s, n); return SCRATCH(0x200);
}
static void text(uint16_t x, uint16_t y, const char *s) { g_bigtext(x, y, pstr(s)); }
static void config_screen(void) { g_screen(0); g_load_pcx(pstr("config2.pcx")); g_screen(1); }
static uint8_t upcase(uint8_t c) { return c >= 'a' && c <= 'z' ? (uint8_t)(c - 32) : c; }

/* s0000_0000 / 0034 / 0072: the option markers */
static void marker(uint16_t y, uint8_t c) { fe_fill_block(0x56, y, 0x5b, (uint16_t)(y + 5), c); }
static void markers(void)
{
    static const uint16_t ys[5] = { 0x4d, 0x59, 0x65, 0x77, 0x83 };
    for (int i = 0; i < 5; i++) marker(ys[i], 0);
    if (CFG(0) == 2) marker(0x4d, 0x28);
    if (CFG(0) == 0) marker(0x59, 0x28);
    if (CFG(0) == 4) marker(0x65, 0x28);
    if (CFG(3) == 0) marker(0x77, 0x28);
    if (CFG(0x33)) marker(0x83, 0x28);
}

static void panel(void)                    /* the dialogue box over the options */
{
    fe_fill_block(0x0a, 0x4a, 0x136, 0xab, 0x28);
    fe_fill_block(0x0b, 0x4b, 0x135, 0xaa, 0);
    fe_fill_block(0, 0xb4, 0x140, 0xc7, 0);
}

/* s0000_012f: joystick centring.  The port has no game-port joystick: it reads as absent. */
static void joystick(void)
{
    panel();
    text(0x14, 0x50, "Warning: Joystick not detected.");
    text(0x14, 0x6e, "Center your joystick and then");
    text(0x14, 0x7b, "press <ENTER>.");
    while (tp_readkey() != 0x0d) {}          /* ReadLn(Input) */
    config_screen();
    markers();
}

/* s0000_025b: may this scan code be used?  Not one already taken and not in the excluded set
 * (a 32-byte set in the code segment at 0218h) */
static int key_ok(uint8_t k)
{
    fe_fill_block(0, 0xb4, 0x140, 0xc7, 0);
    int ok = 1;
    for (int i = 0; i < 6; i++) if (k == CFG(0x2a + i)) ok = 0;
    if (MEM[FE_BASE * 16 + 0x218 + (k >> 3)] & (1 << (k & 7))) ok = 0;
    if (!ok) text(0x28, 0xb4, "Sorry, that key is already in use.");   /* (and a beep) */
    return ok;
}

/* s00c0_012a / 014e: the set-up's own keyboard handler for the redefinition */
static void kb_install(void)
{
    memset(LP(DSEG, 0x0882), 0, 0x80);
    while (tp_keypressed()) tp_readkey();
    MEM[0x417] &= 0xf0; MEM[0x417] &= 0xf8;
    HELD = 0;
    if (m_kb_bios_hook) m_kb_bios_hook(0);
}
static void kb_remove(void) { if (m_kb_bios_hook) m_kb_bios_hook(1); }

/* s0000_03ed: press the six keys in turn; Esc puts the old ones back */
static void redefine(void)
{
    static const char *const prompt[6] = { "Press key for LEFT direction", "Press key for RIGHT direction",
        "Press key for UP direction", "Press key for DOWN direction", "Press key for FIRE", "Press key for Thrust" };
    uint8_t old[6];
    for (int i = 0; i < 6; i++) { old[i] = CFG(0x2a + i); CFG(0x2a + i) = 0; }
    panel();
    kb_install();
    for (int i = 0; i < 6; i++) {
        text(0x14, (uint16_t)(0x50 + i * 10), prompt[i]);
        for (;;) {
            FE_WAIT_WHILE(HELD);
            FE_WAIT_WHILE(!HELD);
            if (LAST == 1) goto done;
            if (key_ok(LAST)) { CFG(0x2a + i) = LAST; break; }
        }
    }
done:
    if (LAST == 1) for (int i = 0; i < 6; i++) CFG(0x2a + i) = old[i];
    m_save_cfg();
    kb_remove();
    config_screen();
    markers();
}

/* s0000_068a: BLASTER=A220 I7 ...  (the A value stops one character short at the end of the
 * string, as in the original) */
static void parse_blaster(void)
{
    BLASTER = 0;
    char s[300] = "";
    const char *e = h0_blaster_hook ? h0_blaster_hook() : NULL;
    if (e) { snprintf(s, sizeof s, "%.255s", e); for (char *p = s; *p; p++) *p = (char)upcase((uint8_t)*p); }
    size_t len = strlen(s);
    uint16_t port = 0x220; uint8_t irq = 7; int ok = 0;
    char *a = len ? strchr(s, 'A') : NULL;
    if (a) {
        size_t i = (size_t)(a - s) + 1;          /* 0-based index of the first digit */
        char v[300] = "$"; size_t n = 1;
        while (s[i] != ',' && s[i] != ' ' && len > i + 1) v[n++] = s[i++];
        v[n] = 0;
        int32_t p; int bad = fe_val_err(v, &p);
        p = (int32_t)((uint16_t)p >> 4 << 4);
        if (!bad && p >= 0x210 && p <= 0x280) {
            char *q = strchr(s, 'I');
            if (q) {
                size_t j = (size_t)(q - s) + 1; n = 0;
                char w[300];
                while (s[j] != ',' && s[j] != ' ' && len >= j + 1) w[n++] = s[j++];
                w[n] = 0;
                int32_t r;
                if (!fe_val_err(w, &r) && ((uint8_t)r == 2 || (uint8_t)r == 3 || (uint8_t)r == 5 || (uint8_t)r == 7)) {
                    port = (uint16_t)p; irq = (uint8_t)r; ok = 1;
                }
            }
        }
    }
    W(0x4994) = port; B(0x4996) = irq; BLASTER = (uint8_t)ok;
}

/* s0000_0a68 */
void harry0_main(void)
{
    B(U.vf_bank) = 8; memcpy(LP(DSEG, (uint16_t)(U.vf_bank + 1)), "HARRY.-0", 8);
    m_load_cfg();
    if (m_kb_bios_hook) m_kb_bios_hook(1);
    SB_FOUND = (uint8_t)fe_sb_probe();
    parse_blaster();
    if (!SB_FOUND && BLASTER) SB_FOUND = 1;
    if (!SB_FOUND) { CFG(0) = 0; CFG(3) = 1; }
    fe_init_screen();
    g_load_bigfont(pstr("harry1.jft"));
    if (mn_enabled) {                     /* Enhanced: the Game Options pages (options.c), faded */
        g_screen(0); g_load_pcx(pstr("config2.pcx"));
        mn_options(&CFG(0), SB_FOUND, redefine, 0);
        m_save_cfg();
        tp_halt(0);
    }
    config_screen();
    markers();
    for (;;) {
        KEY = upcase(tp_readkey());
        if (KEY == 0) KEY = (uint8_t)(upcase(tp_readkey()) + 0x80);
        switch (KEY) {
        case 'S':
            if (CFG(0x30) == 0 && SB_FOUND) {
                CFG(0) = 2;
                if (!BLASTER) {
                    g_draw_pcx_at(pstr("gc2.pcx"), 0, 0);
                    FE_WAIT_WHILE(LAST < 0x80);      /* port 60h: a key released */
                    while (tp_keypressed()) tp_readkey();
                    tp_readkey();
                    g_draw_pcx_at(pstr("config2.pcx"), 0, 0);
                }
            }
            break;
        case 'P': CFG(0) = 0; CFG(3) = 1; break;
        case 'N': CFG(0) = 4; CFG(3) = 1; break;
        case 'M': if (CFG(0) == 2) CFG(3) = !CFG(3); break;
        case 'T': CFG(0x33) = !CFG(0x33); break;
        case 'C': joystick(); break;
        case 'K': redefine(); break;
        }
        markers();
        if (KEY == 0x0d || KEY == 0x1b) break;
    }
    m_save_cfg();
    tp_halt(0);
}
