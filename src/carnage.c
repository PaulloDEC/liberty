/* CARNAGE.EXE: the launcher that chains the game's programs (HARRY0..HARRY99) through DOS EXEC,
 * passing state in HARRY.CFG / HARRY.TOP and the exit codes.  Ported to C directly (its own data
 * segment is not needed by anything else).  mod_exec() is supplied by the platform/runner and
 * returns the child's exit code, or -1 if the program is missing (DosError). */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "files.h"
#include "carnage.h"

static uint8_t cfg[0x35], top[0x64];
static int shareware, demo_only, first_run, slowpal;
static uint8_t credits_flag = 1;               /* DS:0104: which credits screen is next */
static int c_argc; static char **c_argv;
int (*carnage_exec)(const char *prog, const char *args);
int carnage_enhanced;
void (*carnage_halt)(int code);
void (*carnage_text_screen)(const uint8_t *cells);   /* 80x25 char/attr pairs, 4000 bytes */

#define C_DEVICE  cfg[0x00]
#define C_LIVES   cfg[0x12]
#define C_MISSION cfg[0x13]
#define C_ZONE    cfg[0x14]

/* s0131_0014: load HARRY.CFG and HARRY.TOP; first_run if HARRY.CFG cannot be read */
static void load_cfg(void)
{
    FILE *f = fs_open("HARRY.CFG", "rb");
    if (!f) { first_run = 1; return; }
    first_run = fread(cfg, 1, 0x35, f) != 0x35;
    fclose(f);
    f = fs_open("HARRY.TOP", "rb");
    if (f) { size_t r = fread(top, 1, 0x64, f); (void)r; fclose(f); }
}
/* s0131_00c6 */
static void save_cfg(void) { fs_write("HARRY.CFG", cfg, 0x35); fs_write("HARRY.TOP", top, 0x64); }

/* s0000_0000: is `w` one of the (upper-cased) parameters? */
static int param(const char *w)
{
    for (int i = 1; i < c_argc; i++) {
        char u[256]; size_t n = strlen(c_argv[i]); if (n > 255) n = 255;
        for (size_t k = 0; k < n; k++) u[k] = (char)toupper((unsigned char)c_argv[i][k]);
        u[n] = 0;
        if (!strcmp(u, w)) return 1;
    }
    return 0;
}

static void halt(int code) { if (carnage_halt) carnage_halt(code); }

/* s0000_011e: run a program with args + " -RUN" (" -RUN SHWR" in shareware mode); a missing
 * program or exit code FFh ends everything (text mode, Halt 255); FEh ends quietly; HARRY.CFG
 * is re-read afterwards. */
static int run(const char *prog, const char *args)
{
    char a[300];
    snprintf(a, sizeof a, "%s%s", args, shareware ? " -RUN SHWR" : " -RUN");
    int r = carnage_exec ? carnage_exec(prog, a) : -1;
    if (r < 0 || r == 0xff) { halt(0xff); return 0xff; }
    if (r == 0xfe) { halt(0xff); return 0xfe; }
    load_cfg();
    return r & 0xff;
}

/* s0000_01fe: run only if the program exists */
static void run_if_exists(const char *prog, const char *args)
{
    FILE *f = fs_open(prog, "rb");
    if (f) { fclose(f); run(prog, args); }
}

/* s0000_0329: reset the inventory for a new game */
static void defaults(void)
{
    cfg[0x0a] = 0x64; cfg[0x0b] = cfg[0x0c] = cfg[0x0d] = cfg[0x0e] = cfg[0x0f] = 0;
    cfg[0x10] = 0x14; cfg[0x11] = 0; C_LIVES = 2; C_MISSION = 1; C_ZONE = 1;
    memset(cfg + 0x19, 0, 4); cfg[0x1d] = 2; cfg[0x1e] = 0; memset(cfg + 0x1f, 0, 4);
    save_cfg();
}

/* s0000_028b: credits (HARRY15: seb7.mod / finale.mod alternately) and the demos of missions
 * 1-4 in turn, until a key (or for ever with DEMOONLY) */
static void attract(void)
{
    uint8_t mi = 1;
    for (;;) {
        int r;
        if (credits_flag == 1 || shareware) { r = run("harry15.-0", "seb7.mod"); credits_flag = 2; }
        else { r = run("harry15.-0", "finale.mod"); credits_flag = 1; }
        if (r == 0x0a && !demo_only) return;
        C_MISSION = mi; C_ZONE = 1; save_cfg();
        r = run("harry5.-0", "*DEMOMODE*");
        if ((r == 0x96 || r == 0xfd) && !demo_only) return;
        if (!shareware) { mi++; if (mi > 4) mi = 1; }
    }
}

static void str3(char *out, int v) { char b[16]; snprintf(b, sizeof b, "%d", v); b[3] = 0; strcpy(out, b); }

/* s0000_03f7: a new game (cont = 0) or continue (1) */
static void play(int cont)
{
    char a[200], n[8], old[8];
    if (!cont) {
        memset(cfg + 0x19, 0, 4); C_LIVES = 2; cfg[0x1d] = 2; cfg[0x10] = cfg[0x11] = 0;
        cfg[0x0d] = cfg[0x0c] = cfg[0x0e] = cfg[0x1e] = cfg[0x0f] = cfg[0x0b] = 0; cfg[0x0a] = 0x64;
        save_cfg();
        if (run("harry11.-0", "") == 0xfd) return;
        if (!shareware) {
            str3(n, C_MISSION);
            snprintf(a, sizeof a, "MISSION%s.DLG seb3.mod", n);
            run("harry3.-0", a);
        }
    }
    for (;;) {
        int r = run("harry5.-0", cont ? "RESUME" : "");
        if (r == 0xfd) return;
        if (r == 0x65) {                                   /* game over */
            C_LIVES = 2; save_cfg();
            if (cfg[0x1d] > 0) {
                if (run("harry2.-0", "") == 0x64) {
                    run("harry8.-0", ""); memset(cfg + 0x19, 0, 4); save_cfg(); attract(); r = 0x96;
                }
            } else {
                run("harry8.-0", ""); memset(cfg + 0x19, 0, 4); cfg[0x1d] = 5; save_cfg(); attract(); r = 0x96;
            }
        } else if (r == 0x7b) {                            /* mission complete */
            if (shareware) {
                FILE *f = fs_open("harry4.-0", "rb");
                if (f) { fclose(f); run("harry4.-0", "mission1.rob M1"); }
                run("harry8.-0", ""); defaults(); save_cfg();
                return;
            }
            str3(n, C_MISSION); strcpy(old, n);
            snprintf(a, sizeof a, "mission%s.rob M%s", n, n);
            run("harry4.-0", a);
            C_MISSION++; C_ZONE = 1; save_cfg();
            if (C_MISSION == 5) {
                snprintf(a, sizeof a, "MIS%sEND.DLG seb3.mod", old);
                run("harry3.-0", a);
                run("harry8.-0", ""); defaults(); save_cfg(); attract();
                return;
            }
            str3(n, C_MISSION);
            snprintf(a, sizeof a, "MISSION%s.DLG seb3.mod END MIS%sEND.DLG", n, old);
            run("harry3.-0", a);
        } else if (r == 0x98) {                            /* zone complete */
            if (!param("NOLEV")) run("harry10.-0", "");
        } else if (r == 0x78) { halt(0xff); return; }
        if (r == 0x96) return;
    }
}

/* s0000_07a6: CARNAGE main */
int carnage_main(int argc, char **argv)
{
    c_argc = argc; c_argv = argv;
    memset(cfg, 0, sizeof cfg); memset(top, 0, sizeof top);
    shareware = demo_only = first_run = 0; credits_flag = 1;
    load_cfg();
    {   /* registered or shareware: by the size of HARRY.-0 */
        FILE *f = fs_open("harry.-0", "rb"); long sz = 0;
        if (f) { fseek(f, 0, SEEK_END); sz = ftell(f); fclose(f); }
        shareware = !(sz > 0x16e360);
    }
    slowpal = param("SLOWPAL"); (void)slowpal;
    if (param("DEMOONLY")) demo_only = 1;
    if (param("SHWR")) shareware = 1;
    int fresh = first_run;
    defaults();
    cfg[0x28] = 1;
    if (fresh) {
        cfg[0x2a] = 0x4b; cfg[0x2b] = 0x4d; cfg[0x2c] = 0x48; cfg[0x2d] = 0x50; cfg[0x2e] = 0x38; cfg[0x2f] = 0x1d;
        cfg[0x03] = 1; cfg[0x30] = 0;
        static const struct { const char *n; uint16_t s; uint8_t lv; uint16_t t; } hs[5] = {
            { "ROBERT", 0x32, 0x15, 0x1ce }, { "STEVEN", 0x28, 0x14, 0x1d5 }, { "TONY", 0x1e, 0x13, 0x14a },
            { "JOHN", 0x14, 0x12, 0x12f }, { "DARREN", 0x0a, 0x11, 0x1bc } };
        for (int i = 0; i < 5; i++) {
            uint8_t *e = top + i * 20;
            size_t n = strlen(hs[i].n); e[0] = (uint8_t)n; memcpy(e + 1, hs[i].n, n);
            e[0x0b] = (uint8_t)hs[i].s; e[0x0c] = (uint8_t)(hs[i].s >> 8); e[0x0d] = e[0x0e] = 0;
            e[0x0f] = hs[i].lv;
            e[0x10] = (uint8_t)hs[i].t; e[0x11] = (uint8_t)(hs[i].t >> 8); e[0x12] = e[0x13] = 0;
        }
        save_cfg();
    }
    char all[0x51] = ""; size_t al = 0;
    for (int i = 1; i < argc; i++) {
        char t[300]; snprintf(t, sizeof t, "%s%s ", all, argv[i]);
        al = strlen(t); if (al > 0x50) al = 0x50; memcpy(all, t, al); all[al] = 0;
    }
    run("harry1.-0", all);
    if (fresh && carnage_enhanced && !param("/C")) {
        /* Enhanced: no set-up screen on the first run, but its sensible choice: the Sound Blaster
           with music (Game Options has the rest) */
        cfg[0x00] = 2; cfg[0x03] = 0; save_cfg();
    }
    else if (fresh || param("/C")) run("harry0.-0", "-RUN");
    if (!param("SKIP")) {
        run("harry13.-0", "");
        run_if_exists("harry14.-0", "-RUN");
        attract();
    }
    int r = run("harry9.-0", "");
    while (r != 6) {
        switch (r) {
        case 0: play(0); break;
        case 1: play(1); break;
        case 2: run("harry0.-0", "-RUN"); break;
        case 3: run("harry7.-0", ""); break;
        case 4: run("harry6.-0", ""); break;
        case 5: run("harry12.-0", ""); break;
        case 0x64: attract(); break;
        }
        r = run("harry9.-0", "");
    }
    /* quit: text mode, the end screen (SHWREND.scr / REGEND.scr: 4000 bytes) */
    uint8_t scr[4000]; memset(scr, 0, sizeof scr);
    FILE *f = fs_open(shareware ? "SHWREND.scr" : "REGEND.scr", "rb");
    if (f) { size_t n = fread(scr, 1, sizeof scr, f); (void)n; fclose(f); }
    if (carnage_text_screen) carnage_text_screen(scr);
    return 0;
}
