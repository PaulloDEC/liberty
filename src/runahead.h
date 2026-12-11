#ifndef RUNAHEAD_H
#define RUNAHEAD_H
#include <stdint.h>
/* Enhanced run-ahead (runahead.c) */
#define RA_SUBS 16
#define RA_WSUBS 8
extern int ra_enabled, ra_valid, ra_nsub;
extern int ra_wn, ra_ws_w, ra_ws_hud;
extern uint8_t ra_wide[RA_WSUBS + 1][640 * 200];
extern uint8_t ra_vram[320 * 200], ra_dac[768], ra_sub[RA_SUBS + 1][288 * 144];
#include "interp.h"
extern ip_keyframe ra_kpred;
void ra_init(void);                 /* after ip_init */
void ra_service(void);              /* from the platform's wait loop */
void ra_input_changed(void);        /* a key or button went down or up */
int ra_predicting(void);                  /* inside a prediction (not a real frame) */
#endif
