#ifndef INTERP_H
#define INTERP_H
#include <stdint.h>
/* Enhanced high-framerate interpolation (interp.c) */
extern int ip_enabled, ip_in_wait;   /* in_wait: HARRY5 has drawn frame n and waits for its tick */
extern uint8_t ip_view[288 * 144];      /* the play area (VGA x 16..303, rows 0..143) */
#define IP_NREC (1 + 0x19 + 0x6e)   /* SHOT(0) = player, SHOT(1..19h), ACT(1..6Eh) */
typedef struct { int valid; uint16_t frame; int16_t cx, cy; uint8_t t[IP_NREC]; int16_t x[IP_NREC], y[IP_NREC]; } ip_keyframe;
extern ip_keyframe ip_kprev, ip_kcur;
/* called in each redraw after the camera and records are placed, before the scene pass, with
 * the game's own camera (wide.c wakes actors there) */
extern void (*ip_pre_draw_hook)(int16_t view_cx, int16_t view_cy);
void ip_init(void);
void ip_hook(int phase);
void ip_capture(ip_keyframe *k);
void ip_draw_view(const ip_keyframe *a, const ip_keyframe *b, double alpha, int ox, int oy, uint8_t *out);
void ip_draw_between(const ip_keyframe *a, const ip_keyframe *b, double alpha, uint8_t *out);
int ip_ready(void);
void ip_render(double alpha);
#endif
