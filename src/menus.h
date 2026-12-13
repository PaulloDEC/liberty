#ifndef MENUS_H
#define MENUS_H
#include <stdint.h>
/* Enhanced menus with real text (menus.c) */
struct lib_file;
extern const struct lib_file *mn_embedded;   /* the built-in art (NULL: only a liberty/ folder) */
extern int mn_enabled, mn_wide_active, mn_wide_w;
extern uint8_t *mn_wide_px;
extern int mn_pic_frame;
extern int mn_widescreen;             /* set by the platform: widescreen is on */               /* in play: the frame a full-screen picture came up on */
void mn_pcx_loaded(const uint8_t *pname);              /* g_pcx_hook */
void mn_save_note(int entering);       /* the Save screen's note (a controller: how to write a name) */
/* a name being written (save slot, high score): the platform's controller entry edits it */
extern uint8_t *mn_text_buf;           /* the Pascal string being written, or NULL */
extern int mn_text_max, mn_text_set;
extern int mn_text_dirty;             /* the platform changed it: draw it again */   /* its longest; 0: A-Z 0-9 space, 1: A-Z space */
int mn_pcx_at(const uint8_t *pname, uint16_t x, uint16_t y);   /* g_pcx_at_hook */
void mn_init(int enhanced);            /* after the game folder is known */
int mn_text_width(const char *s);
void mn_text(int x, int y, const char *s, const uint8_t *col, int ncol);
void mn_main_menu(void);
extern int mn_brand;                   /* 0 Alien Carnage, 1 Halloween Harry */
extern int mn_pad_menu;                /* a menu is reading the pad as arrows / Enter / Esc */
extern void (*mn_apply_hook)(void);
extern int mn_capture, mn_captured;   /* options: 1 key / 2 button wanted; the code (-1 none yet, -2 cancelled) */
extern int mn_scale_cur, mn_scale_max; /* the window's size multiple, the largest that fits */
extern int mn_music_kept;              /* HARRY9's song plays on through Game Options */    /* the platform takes up changed settings */
const char *mn_title(void);            /* the game's name for the branding */
uint8_t *mn_file_override(const char *name, uint32_t *size);   /* vf_override_hook */
void mn_blit_pic(const char *name, int y0, int y1);   /* rows y0..y1-1 of a liberty/ picture */
void mn_label(int x, int y, const char *s, int sel, int dim);  /* an option label (first letter orange) */
void mn_options(uint8_t *cfg, int sb_ok, void (*controls)(void), int ingame);   /* HARRY0, play (options.c) */
void mn_options_ingame(void);          /* m_options_hook */
void mn_difficulty(void);              /* HARRY11: the words of DL.PCX */
void mn_difficulty_note(int sel);      /* HARRY11: the line under the choices */
int mn_text_rgb(uint32_t *buf, int bw, int bh, int x, int y, const char *s, uint32_t body, uint32_t edge);               /* HARRY9: after loading INFOCOM.PCX */
#endif
