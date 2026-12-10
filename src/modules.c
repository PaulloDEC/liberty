/* The game's programs as one executable: CARNAGE's EXEC of "harryN.-0 <args>" boots that
 * program's own memory image and runs its main; Halt returns here with the exit code. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <setjmp.h>
#include "mem.h"
#include "sys.h"
#include "files.h"
#include "engine.h"
#include "game.h"
#include "menus.h"
#include "fe.h"
#include "h5boot.h"
#include "modules.h"

void harry13_main(void); const fe_module *harry13_module(void);
void harry0_main(void); const fe_module *harry0_module(void);
void harry1_main(void); const fe_module *harry1_module(void);
void harry2_main(void); const fe_module *harry2_module(void);
void harry9_main(void); const fe_module *harry9_module(void);
void harry8_main(void); const fe_module *harry8_module(void);
void harry15_main(void); const fe_module *harry15_module(void);
void harry14_main(void); const fe_module *harry14_module(void);
void harry4_main(void); const fe_module *harry4_module(void);
void harry3_main(void); const fe_module *harry3_module(void);
void harry10_main(void); const fe_module *harry10_module(void);
void harry7_main(void); const fe_module *harry7_module(void);
void harry99_main(void); const fe_module *harry99_module(void);
void harry11_main(void); const fe_module *harry11_module(void);

static void no_tick(void) {}
/* ported front-end programs: image layout, main, INT 8 handler */
static const struct { const char *name; const fe_module *(*module)(void); void (*main)(void); void (*tick)(void); } FE_PROGS[] = {
    { "harry0.-0", harry0_module, harry0_main, no_tick },
    { "harry1.-0", harry1_module, harry1_main, no_tick },
    { "harry2.-0", harry2_module, harry2_main, fe_timer_tick },
    { "harry7.-0", harry7_module, harry7_main, no_tick },
    { "harry8.-0", harry8_module, harry8_main, fe_timer_tick },
    { "harry9.-0", harry9_module, harry9_main, fe_timer_tick },
    { "harry10.-0", harry10_module, harry10_main, fe_timer_tick },
    { "harry11.-0", harry11_module, harry11_main, fe_timer_tick },
    { "harry13.-0", harry13_module, harry13_main, fe_timer_tick },
    { "harry15.-0", harry15_module, harry15_main, fe_timer_tick },
    { "harry14.-0", harry14_module, harry14_main, fe_timer_tick },
    { "harry3.-0", harry3_module, harry3_main, fe_timer_tick },
    { "harry4.-0", harry4_module, harry4_main, no_tick },
    { "harry99.-0", harry99_module, harry99_main, no_tick },
};

uint16_t mod_pit_divisor = 21845;
void (*mod_timer_tick)(void) = e_timer_tick;     /* the running program's INT 8 handler */
void (*mod_unported_hook)(const char *prog);
static jmp_buf jb; static int jb_code;
static void (*outer_halt)(int);
static void halt(int code) { jb_code = code; longjmp(jb, 1); }

static int split(char *s, char **out, int max)
{
    int n = 0;
    for (char *t = strtok(s, " "); t && n < max; t = strtok(NULL, " ")) out[n++] = t;
    return n;
}

/* temporary stand-ins for programs not ported yet, so the chain stays playable */
static int stand_in(const char *p)
{
    static int menu_runs;
    if (mod_unported_hook) mod_unported_hook(p);
    if (!strcmp(p, "harry9.-0")) return menu_runs++ % 2 ? 6 : 0;   /* menu: new game, then quit */
    return 0;
}

void (*mod_missing_hook)(const char *file);

int mod_exec(const char *prog, const char *args)
{
    char p[64]; size_t i;
    for (i = 0; prog[i] && i < sizeof p - 1; i++) p[i] = (char)tolower((unsigned char)prog[i]);
    p[i] = 0;
    FILE *f = fs_open(p, "rb");
    if (!f) {
        if (mod_missing_hook) mod_missing_hook(p);     /* (the platform says which file) */
        return -1;
    }
    fclose(f);
    static char buf[300]; static char *av[24];
    snprintf(buf, sizeof buf, "%s", args);
    av[0] = p;
    int ac = 1 + split(buf, av + 1, 22);
    tp_argc = ac; tp_argv = av;
    void (*saved_halt)(int) = tp_halt_hook;
    outer_halt = saved_halt;
    tp_halt_hook = halt;
    int code;
    m_in_session = 0; m_game_running = 0; mn_wide_active = 0; mn_pic_frame = -1;
    if (!setjmp(jb)) {
        if (!strcmp(p, "harry5.-0")) {
            mod_timer_tick = e_timer_tick; mod_pit_divisor = 21845;
            if (!h5_boot()) { tp_halt_hook = saved_halt; return -1; }
            m_main();
            code = 0;
        } else {
            size_t k;
            for (k = 0; k < sizeof FE_PROGS / sizeof FE_PROGS[0]; k++) if (!strcmp(p, FE_PROGS[k].name)) break;
            if (k < sizeof FE_PROGS / sizeof FE_PROGS[0]) {
                mod_timer_tick = FE_PROGS[k].tick;
                mod_pit_divisor = 22095;     /* the front-end ISR unit: 1234DCh / 36h (54 Hz) */
                if (!fe_boot(FE_PROGS[k].module())) { tp_halt_hook = saved_halt; return -1; }
                FE_PROGS[k].main();
                code = 0;
            } else code = stand_in(p);
        }
    } else code = jb_code;
    m_in_session = 0; m_game_running = 0; mn_wide_active = 0; mn_pic_frame = -1;
    /* the front-end graphics unit's exit procedure: without -RUN every exit becomes FFh
       (its start-up screen routine also stops there with FFh) */
    if (strcmp(p, "harry5.-0") && strcmp(p, "harry1.-0") && strcmp(p, "harry7.-0") && strcmp(p, "harry99.-0")
        && !tp_has_param("-RUN")) code = 0xff;
    tp_halt_hook = saved_halt;
    return code & 0xff;
}
