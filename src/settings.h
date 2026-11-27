#ifndef SETTINGS_H
#define SETTINGS_H
enum { HH_ORIGINAL, HH_ENHANCED };
typedef struct {
    int mode;          /* HH_ORIGINAL / HH_ENHANCED */
    int audio_hq;      /* -1 = follow mode */
    int fullscreen, scale, aspect;
} hh_settings;
extern hh_settings hh_cfg;
void settings_load(void);           /* after g_datadir is set; command-line options override */
int settings_audio_hq(void);
#endif
