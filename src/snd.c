#include <stdio.h>
#include <stdlib.h>
/* Glue between the programs' calls into their Sound Blaster unit and sbmix.c: bank names and the
 * music volume byte come from the calling program's data segment; the platform supplies a lock
 * (the mixer runs on its audio thread). */
#include <string.h>
#include "mem.h"
#include "snd.h"
#include "sbmix.h"

void (*snd_lock_hook)(int lock);
int snd_hold;                 /* run-ahead in progress: the game's sound calls do nothing */
static void lock(void) { if (snd_lock_hook) snd_lock_hook(1); }
static void unlock(void) { if (snd_lock_hook) snd_lock_hook(0); }

static void pas(char *out, uint16_t off) { uint8_t n = B(off); memcpy(out, LP(DSEG, (uint16_t)(off + 1)), n); out[n] = 0; }

int snd_sfx_load(int slot, uint16_t bank_var, const char *name)
{
    if (snd_hold) return 1;
    char bank[256]; pas(bank, bank_var);
    lock(); int ok = sb_load_sfx(slot, bank, name); unlock();
    return ok;
}
void snd_sfx(int chan, int vol, int pitch, int slot)
{
    static int dbg = -1;                 /* HH_SNDTRACE=1: log effects; HH_NOSFX=1: mute them */
    if (dbg < 0) dbg = (getenv("HH_SNDTRACE") ? 1 : 0) | (getenv("HH_NOSFX") ? 2 : 0);
    if (snd_hold || (dbg & 2)) return;
    if (dbg & 1) fprintf(stderr, "sfx ch%d vol%d pitch%d slot%d\n", chan, vol, pitch, slot);
    lock(); sb_sfx(chan, vol, pitch, slot); unlock(); }

void snd_music_load(uint16_t bank_var, const char *name, int halve)
{
    if (snd_hold) return;
    char bank[256]; pas(bank, bank_var);
    lock(); sb_load_song(bank, name, halve); unlock();
}
void snd_start(int device, uint16_t volume_var)
{
    if (snd_hold) return;
    lock(); sb_set_volume_ptr(MEM + DSEG * 16 + volume_var); sb_start(device); unlock();
}
void snd_play(int music_off) { if (snd_hold) return; lock(); sb_clear_looped(); sb_play(music_off); unlock(); }
void snd_mute(int ch, int on) { if (snd_hold) return; lock(); sb_mute(ch, on); unlock(); }
void snd_volume_detach(void) { lock(); sb_set_volume_ptr(NULL); unlock(); }
void snd_volume_attach(uint16_t volume_var) { lock(); sb_set_volume_ptr(MEM + DSEG * 16 + volume_var); unlock(); }
int snd_running(void) { lock(); int r = sb_running(); unlock(); return r; }
void snd_stop(void) { if (snd_hold) return; lock(); sb_stop(); unlock(); }
void snd_free(void) { if (snd_hold) return; lock(); sb_free_song(); unlock(); }
int snd_looped(void) { lock(); int l = sb_song_looped(); unlock(); return l; }
