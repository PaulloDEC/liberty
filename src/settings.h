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
    int text_screens, fades;
    double widescreen;               /* -1 = follow mode, 0 = off, -2 = fill the window, else w/h */
    int hud;                         /* 1 on, 0 off, 2 overlay (over the widened play area) */         /* -1 = follow mode; text_screens 0 = skip; fades 1 = clean */
} hh_settings;
extern hh_settings hh_cfg;
void settings_load(void);           /* after g_datadir is set; command-line options override */
int settings_audio_hq(void);
int settings_high_fps(void);
int settings_runahead(void);
int settings_text_screens(void);
int settings_clean_fades(void);
double settings_widescreen(void);   /* 0 off, -2 fill, else the aspect ratio */
#endif
