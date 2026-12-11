/* Enhanced: quicksave / quickload during play (Game Options > Keyboard / Controller bind them;
 * F5 / F9 by default).
 *
 * Unlike the game's five slots, which keep the state at the start of a level, a quicksave keeps
 * the whole of the game as it is: all of memory (the game's data, the zone loaded, the screen),
 * the palette, the CRTC start and the few values the port keeps outside memory between frames
 * (the same set run-ahead saves, checked every frame by HH_RACHECK), plus Decaf Mode's state.
 * Both happen at the same point of a frame (m_keys in m_frame_render), so the frame goes on from
 * a loaded state exactly as it went on from the saved one.
 *
 * The parts of the zone the port holds outside memory (graphics and sounds as loaded, the
 * music) are those of the zone being played, so a quicksave loads only in the same mission and
 * zone.  One file, quick.sav, in the game folder. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mem.h"
#include "sys.h"
#include "gfx.h"
#include "engine.h"
#include "decaf.h"
#include "interp.h"
#include "files.h"
#include "quicksave.h"

#define QS_MAGIC "LIBERTYQS1"
#define QS_FILE  "quick.sav"
#define MISSION  B(0xb994)          /* mission number (1..) and zone digit ('1'..'5') */
#define ZONE     B(0xb995)

void (*qs_notice_hook)(const char *msg);
int qs_save_request, qs_load_request;

static void notice(const char *m) { if (qs_notice_hook) qs_notice_hook(m); }

typedef struct {
    char magic[10];
    uint8_t mission, zone;
    uint16_t crtc;
    int16_t pdx, pdy;
    uint16_t cx;
    uint8_t dac[768];
    uint8_t decaf[256];
} qs_head;

void qs_save(void)
{
    static qs_head h;
    memset(&h, 0, sizeof h);
    memcpy(h.magic, QS_MAGIC, 10);
    h.mission = MISSION; h.zone = ZONE;
    h.crtc = g_crtc_start;
    h.pdx = e_1cc3_prev_dx; h.pdy = e_1cc3_prev_dy; h.cx = e_4965_cx;
    memcpy(h.dac, g_dac, 768);
    decaf_save(h.decaf);
    FILE *f = fs_open(QS_FILE, "wb");
    if (!f) { notice("Quicksave failed"); return; }
    int ok = fwrite(&h, sizeof h, 1, f) == 1 && fwrite(MEM, MEM_SIZE, 1, f) == 1;
    ok = fclose(f) == 0 && ok;
    notice(ok ? "Quicksaved" : "Quicksave failed");
}

void qs_load(void)
{
    static qs_head h;
    FILE *f = fs_open(QS_FILE, "rb");
    if (!f) { notice("No quicksave"); return; }
    if (fread(&h, sizeof h, 1, f) != 1 || memcmp(h.magic, QS_MAGIC, 10)) {
        fclose(f); notice("Quicksave unreadable"); return;
    }
    if (h.mission != MISSION || h.zone != ZONE) {
        fclose(f);
        char m[64]; snprintf(m, sizeof m, "Quicksave is from mission %d zone %c", h.mission, h.zone);
        notice(m); return;
    }
    static uint8_t *buf;
    if (!buf && !(buf = malloc(MEM_SIZE))) { fclose(f); notice("Quickload failed"); return; }
    int ok = fread(buf, MEM_SIZE, 1, f) == 1;
    fclose(f);
    if (!ok) { notice("Quicksave unreadable"); return; }
    memcpy(MEM, buf, MEM_SIZE);
    g_crtc_start = h.crtc;
    e_1cc3_prev_dx = h.pdx; e_1cc3_prev_dy = h.pdy; e_4965_cx = h.cx;
    memcpy(g_dac, h.dac, 768);
    g_dac_write(0, 0x300, g_dac);
    decaf_restore(h.decaf);
    ip_kprev.valid = ip_kcur.valid = 0;          /* (no in-between pictures across the jump) */
    notice("Quickloaded");
}

/* m_keys: a request from the keyboard or the pad, taken at this point of the frame only when
 * the frame is real (run-ahead's predictions leave it for the real one) */
void qs_service(int in_prediction)
{
    if (in_prediction) return;
    if (qs_save_request) { qs_save_request = 0; qs_save(); }
    if (qs_load_request) { qs_load_request = 0; qs_load(); }
}
