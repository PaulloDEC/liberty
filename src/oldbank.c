/* HARRY7.-0 (a high-score table) and HARRY99.-0 (the shareware "tease" / order screens) were
 * built with an older bank unit that looks for a separate FAT file (DATA\HARRY.FAT and HARRY.FAT)
 * beside each bank.  The release ships no such files, so both stop at their first bank access with
 * "HARRY.-0 FAT missing." and exit code FFh - which is all they ever do with the shipped data.
 * Neither is reachable anyway: CARNAGE runs HARRY7 only for main-menu exit code 3, which HARRY9
 * never gives, and nothing runs HARRY99.  The port reproduces that behaviour. */
#include <string.h>
#include "mem.h"
#include "sys.h"
#include "gfx.h"
#include "fe.h"

static const fe_module M7 = { .file = "HARRY7.-0", .dgroup = 0x03d4 };
static const fe_module M99 = { .file = "HARRY99.-0", .dgroup = 0x04dc };
const fe_module *harry7_module(void) { return &M7; }
const fe_module *harry99_module(void) { return &M99; }

static void fat_missing(const char *fat)
{
    g_text_mode();
    g_tty_write("", 1);
    char s[80];
    strcpy(s, "HARRY.-0 FAT missing. ("); strcat(s, fat); strcat(s, ")");
    g_tty_write(s, 1);
    tp_halt(0xff);
}

void harry7_main(void) { fe_init_screen(); fat_missing("DATA\\HARRY.FAT"); }
void harry99_main(void) { fe_init_screen(); fat_missing("HARRY.FAT"); }
