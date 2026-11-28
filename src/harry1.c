/* HARRY1.-0: start-up checks.  Text-mode title, machine checks (286, VGA, memory), Sound Blaster
 * and SVGA detection written back to HARRY.CFG, the INFO report and the low-memory warning.
 *
 * Machine facts are fixed in the port: a 386 with VGA, 640 KB conventional memory with the
 * program's PSP at the reference load address, no SVGA chipset that needs paging (CFG +9 = 2).
 * Whether a Sound Blaster "is present" is asked of fe_sb_probe(). */
#include <stdio.h>
#include <string.h>
#include "mem.h"
#include "sys.h"
#include "files.h"
#include "gfx.h"
#include "game.h"
#include "fe.h"


static const fe_module M = {
    .file = "HARRY1.-0", .dgroup = 0x0402,
    .sys = { .heap = 0x007a, .rand = 0x00a2, .tmp = 0 },
    .u = { .cfg = 0x0a74 },
};
const fe_module *harry1_module(void) { return &M; }

#define ROW W(0x34)               /* next text row */
#define CFG(o) B(0x0a74 + (o))
#define PSP_SEG 0x0104            /* PrefixSeg of the reference runs */

/* s0000_0031: one line straight into the text buffer at column 1 of the current row (white on
 * black), then the cursor to the start of the next row */
static void line(const char *s)
{
    size_t n = strlen(s); if (n > 255) n = 255;
    for (size_t i = 1; i <= n; i++) {
        uint32_t a = 0xb8000u + (uint16_t)(ROW * 0xa0 + i * 2);
        MEM[a] = (uint8_t)s[i - 1]; MEM[a + 1] = 0x0f;
    }
    ROW++;
    g_gotoxy(1, (uint8_t)(ROW + 1));
}

/* s0000_018f: a word as hex without leading zeros.  (The original strips '0's with no length
 * check, so port 0 would loop forever; the port stops at the empty string.) */
static void hexword(uint16_t v, char *out)
{
    snprintf(out, 8, "%04X", v);
    char *p = out; while (*p == '0') p++;
    memmove(out, p, strlen(p) + 1);
}

/* s0000_08f2: Sound Blaster DSP reset at 210h..260h */
static int sb_probe(void) { return fe_sb_probe(); }

/* sysinfo unit init (s0105_1444): free conventional memory = INT 12h KB * 1024 - PrefixSeg * 16 */
static int32_t conv_free(void) { return 640L * 1024 - PSP_SEG * 16L; }

/* s0000_06be: INFO: settings report, then exit with code FEh */
static void info(void)
{
    char s[300], t[32];
    g_text_mode();
    line("=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=");
    line("    Alien Carnage  (ver acs 1.0)");
    line(" Halloween Harry Special Edition");
    line("(c) Copyright 1994 SubZero Software");
    line(" and Interactive Binary Illusions");
    line("-----------------------------------");
    /* GetFTime(ParamStr(0)) / UnpackTime; month names are string[3] at DS:0 + 4 * month */
    unsigned long ft = 0;
    if (!fs_dostime(tp_argv[0], &ft)) tp_runerror(2);
    unsigned date = (unsigned)(ft >> 16);
    unsigned year = (date >> 9) + 1980, month = (date >> 5) & 15, day = date & 31;
    uint8_t *mn = LP(DSEG, (uint16_t)(month * 4));
    snprintf(s, sizeof s, "Last compiled: %.*s %u,%u", mn[0] > 3 ? 3 : mn[0], (const char *)mn + 1, day, year);
    line(s);
    line("-----------------------------------");
    line("         Game Settings");
    line("-----------------------------------");
    uint8_t snd = CFG(0);
    if (snd == 2 || snd == 3) {
        hexword(W(0x0a7a), t);
        snprintf(s, sizeof s, "Sound Blaster %s,%u", t, CFG(8));
        line(s);
    } else if (snd == 0 || snd == 1) line("PC Speaker");
    else if (snd == 4) line("No sound");
    if (CFG(1) == 0) line("Keyboard"); else if (CFG(1) == 1) line("Joystick");
    if (CFG(3) == 0) line("Music ON"); else if (CFG(3) == 1) line("Music OFF");
    line(CFG(0x33) ? "Turbo mode is ON" : "Turbo mode is OFF");
    line(CFG(0x34) ? "Radar mode is ON" : "Radar mode is OFF");
    if (CFG(9) == 1) line("SVGA Paging is ON (Trident)");
    else if (CFG(9) == 0) line("SVGA Paging is ON (Tseng Labs)");
    else line("SVGA Paging is OFF");
    line(CFG(0x31) ? "Slow Palette active" : "Fast Palette active");
    line("=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=");
    tp_halt(0xfe);
}

/* s0000_031b: not enough memory for the program */
static void mem_check(void)
{
    char s[300];
    int32_t have = conv_free() + 0x45a0, need = (int32_t)DW(0x46);
    if (have < need) {
        g_text_mode();
        line("There is not enough memory to run this program.");
        snprintf(s, sizeof s, "You have %ld bytes free.", (long)have); line(s);
        snprintf(s, sizeof s, "You will need another %ld bytes.", (long)(need - have)); line(s);
        tp_halt(0xfe);
    }
    B(0x0aa4) = have < 0x88b80;            /* under 560,000: no room for Sound Blaster sound */
}

/* Enhanced (text_screens = skip): no text-mode title before the Apogee logo */
int h1_skip_title;

/* s0000_0c42 */
void harry1_main(void)
{
    m_load_cfg();                          /* s00f0_013f */
    /* s0000_04b0: 286 (always), VGA (always), memory */
    mem_check();
    if (!h1_skip_title) {
    g_text_mode();
    line(""); line(""); line("");
    line("=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=");
    line("    Alien Carnage  (ver acs 1.0)");
    line(" Halloween Harry Special Edition");
    line("(c) Copyright 1994 SubZero Software");
    line(" and Interactive Binary Illusions");
    line("-----------------------------------");
    line("  Presented by Apogee Software");
    line("");
    fe_delay(2000);
    }
    ROW = 1;
    uint8_t sb = (uint8_t)sb_probe();
    B(0x0852) = sb;
    /* no Trident (s0000_0245) in the port */
    if (!sb && CFG(0) == 2) { CFG(0) = 0; CFG(3) = 1; }
    /* s0000_0289: with SB sound, DSP "speaker on" (nothing to do) */
    if (tp_has_param("INFO")) info();
    if (B(0x0aa4) && sb) {
        g_text_mode();
        line("WARNING: There is not enough memory free for Sound Blaster sound.");
        line("         You need 560,000 bytes free for SoundBlaster effects or music.");
        line("         Using PC Speaker sound.");
        line("");
        line("[Hit any key] to continue or [ESC] to quit.");
        if (tp_readkey() == 0x1b) tp_halt(0xfe);
        CFG(3) = 1; CFG(4) = 0; CFG(0) = 0; CFG(0x28) = 0;
    }
    CFG(9) = 2;                            /* no Tseng ET4000 / Trident paging */
    m_save_cfg();                          /* s00f0_00c6 */
    tp_halt(0);
}
