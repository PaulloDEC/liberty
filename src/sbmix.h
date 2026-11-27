#ifndef SBMIX_H
#define SBMIX_H
#include <stdint.h>
#define SB_MAX_SFX 64
int sb_load_song(const char *bank, const char *name, int halve);   /* s13ee_04af */
void sb_free_song(void);                                           /* s133d_0aab */
int sb_load_sfx(int id, const char *bank, const char *name);       /* s133d_05f8 */
void sb_start(int device);                                         /* s133d_0808 (CFG 2 / 3) */
void sb_stop(void);                                                /* s133d_09e5 */
void sb_play(int music_off);                                       /* s133d_0a53 */
void sb_mute(int ch, int on);                                      /* s133d_04a9 / 04bb */
void sb_sfx(int ch, int vol, int pitch, int id);                   /* s133d_0436 */
void sb_set_volume_ptr(const volatile uint8_t *p);                 /* DS:F610 */
void sb_set_hq(int on);
int sb_running(void);
int sb_song_looped(void); void sb_clear_looped(void);
double sb_rate(void);
int sb_block_size(void);
int sb_next_block(uint8_t *out);
void sb_output_rate(int r);
void sb_speaker(uint16_t hz);                                      /* Crt Sound / NoSound */
void sb_render(int16_t *out, int frames);                          /* stereo frames */
#endif
