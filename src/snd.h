#ifndef SND_H
#define SND_H
#include <stdint.h>
extern void (*snd_lock_hook)(int lock);
int snd_sfx_load(int slot, uint16_t bank_var, const char *name);   /* s133d_05f8 */
void snd_sfx(int chan, int vol, int pitch, int slot);              /* s133d_0436 */
void snd_music_load(uint16_t bank_var, const char *name, int halve); /* s13ee_04af ("x.4md") */
void snd_start(int device, uint16_t volume_var);                   /* s133d_0808 */
void snd_play(int music_off);                                      /* s133d_0a53 */
void snd_mute(int ch, int on);                                     /* s133d_04a9 / 04bb */
/* Enhanced: keep a song playing from one program to the next (its volume byte lives in the
   program's data, which the next program replaces) */
void snd_volume_detach(void);
void snd_volume_attach(uint16_t volume_var);
int snd_running(void);
void snd_stop(void);                                               /* s133d_09e5 */
void snd_free(void);                                               /* s133d_0aab */
int snd_looped(void);                                              /* DS:F60E */
extern int snd_hold;
#endif
