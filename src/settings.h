#ifndef SETTINGS_H
#define SETTINGS_H
enum { HH_ORIGINAL, HH_ENHANCED };
enum { HH_SHARP, HH_NEAREST, HH_SMOOTH };
typedef struct {
    int mode;          /* HH_ORIGINAL / HH_ENHANCED */
    int audio_hq;      /* -1 = follow mode */
    int fullscreen, scale, aspect;   /* scale 0 = auto */
    int filter, integer, vsync;      /* filter: HH_SHARP / HH_NEAREST / HH_SMOOTH */
    int framerate, runahead;         /* -1 = follow mode; framerate 1 = interpolated high rate, 2 = the same capped at 60 */
    int text_screens, fades;
    double widescreen;               /* -1 = follow mode, 0 = off, -2 = fill the window, else w/h */
    int hud;                         /* 1 on, 0 off, 2 overlay (over the widened play area) */
    int menus;                       /* -1 = follow mode, 0 original pictures, 1 new (real text) */
    int branding;                    /* 0 Alien Carnage, 1 Halloween Harry */
} hh_settings;
extern hh_settings hh_cfg;
void settings_load(void);           /* after g_datadir is set; command-line options override */
int settings_audio_hq(void);
int settings_high_fps(void);
int settings_fps_cap(void);                  /* 60 or 300 (framerate = 60 / high) */
int settings_runahead(void);
int settings_text_screens(void);
int settings_clean_fades(void);
double settings_widescreen(void);
int settings_new_menus(void);
/* write one setting into harryport.ini (its line replaced, or added at the end); comments and
   every other line are kept */
void settings_set(const char *key, const char *value);
#endif
