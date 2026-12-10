/* The dialogue player of HARRY14 (intro) and HARRY3 (mission briefings): the two programs share
 * segment 0 except for DS addresses and the key test of the wait.  A script line sits in DS:0FEE
 * (Pascal string); its first character is the command:
 *   S[name.pcx   ]   picture into the buffer, then the palette and the whole screen
 *   C xxx yyy name   PCX drawn at (x, y) (no palette)
 *   A[name.rob   ]   ROB animation
 *   - / *  text      Diane speaks (red); '*' without the mouth animation
 *   + / /  text      Harry speaks (blue); '/' without the mouth animation
 *   }      text      the alien king (green, no faces)
 *   =      text      caption (grey)
 *   Pn               wait n seconds         In   face n          L   mouth animation again
 *   '                comment
 * The text goes in the bottom 55 rows in the big font, word-wrapped.  While a face talks, each
 * letter shows a mouth picture (FACES.ICO, per-letter tables at DS:0002 / DS:001C) for 3 x 2
 * frames; a random 1-in-30 blink (RandSeed starts at 1000) runs the eye animation of DS:002D. */
#include <string.h>
#include "mem.h"
#include "sys.h"
#include "gfx.h"
#include "vf.h"
#include "fe.h"
#include "dlg.h"

const dlg_cfg *DLG;
#define LINE        0x0fee
#define LN(i)       B(LINE + (i))
#define FACE(i)     DW(DLG->faces + (i) * 4)
#define ANIM_ID     B(0x50)
#define ANIM_FRAME  B(0x36)
#define ANIM_TICK   W(0x52)
#define ANIM_X      W(0x4c)
#define ANIM_Y      W(0x4e)
#define SPEAKER     B(DLG->speaker)
#define ANIM_SPK    B(DLG->anim_spk)

static void vsync(void) { if (g_vsync_hook) g_vsync_hook(); }

/* Pascal Copy(LINE, i, n) as a C string */
static void copy(char *out, int i, int n)
{
    int len = LN(0), k = 0;
    if (i < 1) i = 1;
    for (; k < n && i + k <= len; k++) out[k] = (char)LN(i + k);
    out[k] = 0;
}
static void rtrim(char *s) { size_t n = strlen(s); while (n && s[n - 1] == ' ') s[--n] = 0; }
static uint32_t pstr(const char *s)
{
    uint8_t *d = FP(SCRATCH(0x200)); size_t n = strlen(s); if (n > 255) n = 255;
    d[0] = (uint8_t)n; memcpy(d + 1, s, n); return SCRATCH(0x200);
}
/* s0000_0000: Val, 0 on error */
static int32_t val0(const char *s) { int32_t v; return fe_val_err(s, &v) ? 0 : v; }

/* s0000_006d: ms/10 frames; fire / Enter / Esc (HARRY14: thrust too) fade out and leave with
 * 0Ah; holding space skips the frame waits */
int dlg_space_steps;                    /* Enhanced: one press of Space = one step (see below) */
static int ff, space_used, in_pause;
/* Enhanced: a press of Space (not its holding) fast-forwards to the end of the next pause
 * ('P' command): the line being written finishes at once and the pause after it is skipped,
 * then the intro goes on at its own pace until the next press.  (The DOS game skipped the
 * waits for as long as Space was held, so a short tap skipped an unpredictable amount.) */
static void wait_ms(uint16_t ms)
{
    uint16_t n = (uint16_t)(ms / 10);
    for (uint16_t i = 1; i <= n; i++) {
        uint8_t k = B(U.inputs + 4) | B(U.keysnap + 0x1c) | B(U.keysnap + 1);
        if (DLG->intro) k |= B(U.inputs + 5);
        if (k) {
            fe_fade_out(); fe_music_stop(); fe_music_free();
            if (DLG->intro && !tp_has_param("-RUN")) g_text_mode();
            tp_halt(0x0a);
        }
        if (dlg_space_steps) {
            if (!B(U.keysnap + 0x39)) space_used = 0;
            else if (!space_used) { space_used = 1; ff = 1; }
            if (ff && in_pause) { ff = 0; break; }
            if (!ff) vsync();
        }
        else if (!B(U.keysnap + 0x39)) vsync();
        if (i == n) break;
    }
}

/* s0000_04b2: start = 1: eye animation `id` of `who` (2: Diane, 3: Harry) from frame 1;
 * start = 0: every fifth call the next frame (0 in the table ends it) */
static void anim(uint8_t start, uint8_t who, uint8_t id)
{
    if (start) {
        ANIM_ID = id; ANIM_SPK = who;
        if (who == 2) { ANIM_X = 0xc0; ANIM_Y = 0x37; ANIM_FRAME = 1; }
        else if (who == 3) { ANIM_X = 0x51; ANIM_Y = 0x33; ANIM_FRAME = 1; }
        ANIM_FRAME = 1;
        return;
    }
    if (++ANIM_TICK < 5) return;
    ANIM_TICK = 0;
    uint8_t f = B(0x2d + ANIM_ID * 10 + ANIM_FRAME);
    if (!f) return;
    if (ANIM_SPK == 2) fe_blit(FACE(f - 1), (int16_t)ANIM_X, (int16_t)ANIM_Y, 0);
    else if (ANIM_SPK == 3) fe_blit(FACE(f + 9), (int16_t)ANIM_X, (int16_t)ANIM_Y, 0);
    ANIM_FRAME++;
}

/* s0000_05bf */
static void anim_wait(uint16_t ms)
{
    uint16_t n = (uint16_t)(ms / 10);
    for (uint16_t i = 1; i <= n; i++) { anim(0, 2, 0); wait_ms(20); if (i == n) break; }
}

/* s0000_0604: the mouth follows the letters of the line */
static void talk(void)
{
    for (uint16_t i = 2; i <= LN(0); i++) {
        uint8_t c = LN(i);
        if (c == '*') { anim(1, 2, 2); continue; }
        if (c == '/') { anim(1, 3, 2); continue; }
        if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32);
        if (c < 'A' || c > 'Z') continue;
        g_vga_bank(0); g_vga_page(0);
        if (SPEAKER == 2) {
            fe_blit(FACE(B(2 + c - 'A') + 2), 0xc2, 0x54, 0);
            if (tp_random(30) == 0 && (uint16_t)(LN(0) - 5) > i) anim(1, 2, 2);
        } else if (SPEAKER == 3) {
            fe_blit(FACE(B(0x1c + c - 'A') + 0xc), 0x53, 0x4c, 0);
            if (tp_random(30) == 0 && (uint16_t)(LN(0) - 5) > i) anim(1, 3, 2);
        }
        anim_wait(0x23);
    }
    if (SPEAKER == 2) fe_blit(FACE(3), 0xc2, 0x54, 0);
    else if (SPEAKER == 3) fe_blit(FACE(13), 0x53, 0x4c, 0);
}

/* s0000_0330: word-wrapped text from (5, 146) */
static void text(const uint8_t *s)
{
    uint16_t x = 5, y = 0x92, maxh = 0, i = 1;
    while (i <= s[0]) {
        uint8_t w[257]; w[0] = 0;
        while (s[i] != ' ' && i <= s[0]) { w[++w[0]] = s[i]; i++; }
        uint16_t width = 0; i++;
        for (uint16_t k = 1; k <= w[0]; k++) {
            uint16_t gs = W(U.bigfont + w[k] * 2);
            if (*(uint16_t *)LP(gs, 2) > maxh) maxh = *(uint16_t *)LP(gs, 2);
            width = (uint16_t)(width + *(uint16_t *)LP(gs, 0) + 1);
        }
        if ((uint16_t)(x + width) > 0x13f) { y = (uint16_t)(y + maxh + 2); x = 5; maxh = 0; }
        uint8_t *p = FP(SCRATCH(0x300)); memcpy(p, w, (size_t)w[0] + 1);
        g_bigtext(x, y, SCRATCH(0x300));
        x = (uint16_t)(x + width + 6);
    }
}

/* s0000_07c9 & co: colours 0FDh / 0FEh, clear the text area, the text from the second character */
static void say(const uint8_t rgb[6], uint8_t speaker)
{
    ANIM_FRAME = 7;
    g_dac_write(0xfd, 6, rgb);
    g_vga_bank(0); g_vga_page(0);
    memset(LP(0xa000, 0xb540), 0, 0x4380);
    uint8_t s[257] = { 0 }; s[0] = (uint8_t)(LN(0) >= 1 ? LN(0) - 1 : 0); memcpy(s + 1, LP(DSEG, LINE + 2), s[0]);
    text(s);
    SPEAKER = speaker;
}

/* s00d7_02a8: ROB animation: a PCX first frame, then delta frames (skip, count-1, bytes...),
 * each held `speed` frames */
static void rob_frame_pcx(uint32_t p, uint32_t size)
{
    uint8_t pal[0x300];
    memcpy(pal, FP(p + (uint16_t)(size - 0x300)), 0x300);
    for (int i = 0; i < 0x300; i++) pal[i] >>= 2;
    g_dac_write(0, 0x300, pal);
    uint16_t pos = 0x80, seg = (uint16_t)(p >> 16), off = (uint16_t)p;
    for (uint16_t y = 0; y < 200; y++) {
        uint16_t x = 0;
        while (x < 320) {
            uint8_t b = *LP(seg, (uint16_t)(off + pos++));
            if ((b & 0xc0) != 0xc0) { *LP(0xa000, (uint16_t)(y * 320 + x)) = b; x++; }
            else {
                uint8_t c = *LP(seg, (uint16_t)(off + pos++));
                memset(LP(0xa000, (uint16_t)(y * 320 + x)), c, b & 0x3f);   /* (never crosses 64K) */
                x = (uint16_t)(x + (b & 0x3f));
            }
        }
    }
}
static void rob_retraces(uint8_t n) { for (uint8_t i = 1; i + 1 <= n; i++) vsync(); }
static void rob_play(const char *name, uint8_t speed)
{
    uint32_t buf = tp_getmem(0xfa01);
    memset(FP(buf), 0, 0xfa01);
    vf_open(pstr(name));
    uint8_t n; vf_read(SCRATCH(0), 1); n = *FP(SCRATCH(0));
    uint32_t offs[256]; uint16_t sizes[256];
    for (uint16_t i = 1; i <= n; i++) {
        vf_read(SCRATCH(0), 4); offs[i] = *(uint32_t *)FP(SCRATCH(0));
        vf_read(SCRATCH(0), 2); sizes[i] = *(uint16_t *)FP(SCRATCH(0));
    }
    vf_read(SCRATCH(0), 4);
    uint32_t size = *(uint32_t *)FP(SCRATCH(0));
    uint32_t p = tp_getmem((uint16_t)size);        /* (never freed) */
    vf_read(p, (uint16_t)size);
    rob_frame_pcx(p, size);
    rob_retraces((uint8_t)(speed + 0x18));
    for (uint16_t f = 1; f <= n; f++) {
        vf_seek(offs[f]);
        vf_read(buf, sizes[f]);
        uint16_t pos = 0, dst = 0;
        uint16_t bs = (uint16_t)(buf >> 16), bo = (uint16_t)buf;
        while (dst < 0xf9ff) {
            dst = (uint16_t)(dst + *LP(bs, (uint16_t)(bo + pos))); pos++;
            if (dst == 0xf9ff) continue;
            uint16_t cnt = (uint16_t)(*LP(bs, (uint16_t)(bo + pos)) + 1); pos++;
            for (uint16_t k = 0; k < cnt; k++) *LP(0xa000, (uint16_t)(dst + k)) = *LP(bs, (uint16_t)(bo + pos + k));
            dst = (uint16_t)(dst + cnt); pos = (uint16_t)(pos + cnt);
        }
        rob_retraces(speed);
    }
    vf_close();
    tp_freemem(buf, 0xfa01);
}

/* s0000_0a1f: run the command in DS:0FEE */
void dlg_exec(void)
{
    static const uint8_t red[6] = { 0x1e, 0, 0, 0x32, 0, 0 }, blue[6] = { 0, 0, 0x28, 0, 0, 0x3c },
                         grey[6] = { 0x1e, 0x1e, 0x1e, 0x32, 0x32, 0x32 },
                         green[6] = { 0, 0x1e, 0, 0, 0x32, 0 };
    char a[256], b[256], c[256];
    uint8_t cmd = LN(1); if (cmd >= 'a' && cmd <= 'z') cmd = (uint8_t)(cmd - 32);
    switch (cmd) {
    case 'S':                                       /* s0000_01f6 / s0000_010e */
        copy(a, 3, 12); rtrim(a);
        g_vga_bank(0); g_vga_page(0);
        memset(FP(DW(DLG->buf)), 0, 0xfa00);
        g_load_pcx_to(pstr(a), DW(DLG->buf));
        g_pcx_palette_now();
        memmove(LP(0xa000, 0), FP(DW(DLG->buf)), 0xfa00);
        break;
    case 'C':                                       /* s0000_027c */
        copy(a, 3, 3); copy(b, 7, 3); copy(c, 11, 12); rtrim(c);
        { uint16_t x = (uint16_t)val0(a), y = (uint16_t)val0(b); g_draw_pcx_at(pstr(c), x, y); }
        break;
    case 'A':                                       /* s0000_0178 */
        copy(a, 3, 12); rtrim(a);
        rob_play(a, 10);
        break;
    case '-': case '*':                             /* s0000_07c9: Diane */
        say(red, 2);
        if (LN(1) != '*') talk();
        break;
    case '+': case '/':                             /* s0000_084e: Harry */
        say(blue, 3);
        if (LN(1) != '/') talk();
        break;
    case '}': say(green, 1); break;                   /* s0000_08d3 */
    case '=': say(grey, 0); break;                  /* s0000_094e */
    case 'P':                                       /* s0000_0789 */
        copy(a, 2, 255);
        in_pause = 1;
        wait_ms((uint16_t)((uint8_t)fe_val(a) * 1000));
        in_pause = 0;
        break;
    case 'L': talk(); break;
    case 'I':                                       /* s0000_09c9 */
        copy(a, 2, 3);
        fe_blit(FACE((uint8_t)fe_val(a)), 0xc2, 0x54, 0);
        break;
    default: break;                                 /* ' and anything else */
    }
}

/* main programs: a literal command */
void dlg_cmd(const char *s)
{
    size_t n = strlen(s); B(LINE) = (uint8_t)n; memcpy(LP(DSEG, LINE + 1), s, n);
    dlg_exec();
}

/* the script file into the line blocks (lines cut to `size` characters) */
void dlg_load(uint32_t pname)
{
    vf_open(pname);
    B(LINE) = 0; B(DLG->abort) = 0;
    char s[300];
    for (uint16_t i = 1; !B(U.vf_eof); i++) {
        size_t n = vf_readln(s); if (n > DLG->line_size) n = DLG->line_size;
        uint8_t *d = FP(DW(DLG->lines + i * 4)); d[0] = (uint8_t)n; memcpy(d + 1, s, n);
    }
    vf_close();
    B(LINE) = 0;
}

/* run the loaded lines up to "-EOT-"; each line loses its last character (the ';') */
void dlg_run(void)
{
    for (uint16_t i = 1; ; i++) {
        if (B(LINE) == 5 && !memcmp(LP(DSEG, LINE + 1), "-EOT-", 5)) break;
        if (B(DLG->abort)) break;
        uint32_t p = DW(DLG->lines + i * 4);
        memcpy(LP(DSEG, LINE), FP(p), (size_t)*FP(p) + 1);
        if (DLG->free_lines) tp_freemem(p, (uint16_t)(DLG->line_size + 1));
        if (B(LINE)) B(LINE)--;
        if (!(B(LINE) == 5 && !memcmp(LP(DSEG, LINE + 1), "-EOT-", 5))) dlg_exec();
    }
}
