#ifndef WIDE_H
#define WIDE_H
#include <stdint.h>
#include "interp.h"
/* Enhanced widescreen / HUD-off views (wide.c) */
#define WS_MAXW 640
enum { WS_HUD_OFF, WS_HUD_ON, WS_HUD_OVERLAY };
extern int ws_w, ws_hud;            /* canvas width (even, 320..640); HUD mode */
int ws_enabled(void);
int ws_play_h(void);
/* the play area of the canvas (ws_w x ws_play_h) for keyframes a..b at alpha; memory = b's state
 * just after its own scene pass */
void ws_render(const ip_keyframe *a, const ip_keyframe *b, double alpha, uint8_t *canvas);
void ws_buf_view(uint8_t *view);
/* finish the canvas: overlays from the 320x200 screen (where it differs from view, the presented
 * 288x144 play area; view NULL = none) and the HUD.  0: not a play screen (show it plainly) */
int ws_compose(const uint8_t *screen, const uint8_t *view, uint8_t *canvas);
#endif
