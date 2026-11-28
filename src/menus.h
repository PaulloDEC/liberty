#ifndef MENUS_H
#define MENUS_H
#include <stdint.h>
/* Enhanced menus with real text (menus.c) */
extern int mn_enabled, mn_wide_active, mn_wide_w;
extern uint8_t *mn_wide_px;
void mn_init(int enhanced);            /* after the game folder is known */
int mn_text_width(const char *s);
void mn_text(int x, int y, const char *s, const uint8_t *col, int ncol);
void mn_main_menu(void);
int mn_text_rgb(uint32_t *buf, int bw, int bh, int x, int y, const char *s, uint32_t body, uint32_t edge);               /* HARRY9: after loading INFOCOM.PCX */
#endif
