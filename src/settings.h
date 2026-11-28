#ifndef SETTINGS_H
#define SETTINGS_H
enum { HH_ORIGINAL, HH_ENHANCED };
enum { HH_SHARP, HH_NEAREST, HH_SMOOTH };
typedef struct {
    int mode;          /* HH_ORIGINAL / HH_ENHANCED */
    int audio_hq;      /* -1 = follow mode */
    int fullscreen, scale, aspect;   /* scale 0 = auto */
    int filter, integer, vsync;      /* filter: HH_SHARP / HH_NEAREST / HH_SMOOTH */
    int framerate, runahead;         /* -1 = follow mode; framerate 1 = interpolated high rate */
} hh_settings;
extern hh_settings hh_cfg;
void settings_load(void);           /* after g_datadir is set; command-line options override */
int settings_audio_hq(void);
int settings_high_fps(void);
int settings_runahead(void);
#endif
