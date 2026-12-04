/* Enhanced views (Phase 3): widescreen and HUD off.
 *
 * The game draws a 288x144 play area (VGA x 16..303, rows 0..143) with the HUD below.  A wider
 * or taller view is put together from several 288x144 windows drawn by the game's own scene pass
 * (ip_draw_view), each with the camera moved by the window's offset, so everything in them --
 * tiles, actors, shots, the player -- is placed exactly as the game places it.  Map tiles past
 * the edges of the map are black (g_layer_bounds).
 *
 * The canvas is WS_W x 200: the game's 320x200 screen sits in the middle, the play area grows to
 * the sides (and, with the HUD off or overlaid, down to the bottom).  What the game draws on top
 * of the play area after presenting it (notices such as "Paused", the quit prompt) is carried
 * over: the pixels where the screen differs from the presented play area.  If most of the play
 * area differs, the screen is something else (a picture between levels): then the plain 4:3
 * screen is shown.
 *
 * Note: actors are only active when near the game's own view (e_on_screen), so in the extra
 * margins they stand still until they come closer -- as they did just off-screen in the DOS game.
 * Their sprite frames may not be in the game's frame cache yet: g_sprite draws those from the
 * port's own copy while g_noload is set. */
#include <string.h>
#include "h5vars.h"
#include "gfx.h"
#include "game.h"
#include "interp.h"
#include "wide.h"

int ws_w = 320, ws_hud = WS_HUD_ON;
static uint8_t tmp[288 * 144];

int ws_enabled(void) { return ws_w > 320 || ws_hud != WS_HUD_ON; }
int ws_play_h(void) { return ws_hud == WS_HUD_ON ? 144 : 200; }
static int view_x0(void) { return (ws_w - 320) / 2 + 16; }     /* canvas x of the game's view */
/* HUD off: the play area is 200 high; the game's own 144 rows sit 28 lower in it (the extra
   rows split above and below, so Harry stays where the camera puts him) unless that would show
   rows above the map's top */
static int view_dy;

void ws_render(const ip_keyframe *a, const ip_keyframe *b, double alpha, uint8_t *canvas)
{
    int ph = ws_play_h(), vx0 = view_x0();
    int nx = (ws_w + 287) / 288, ny = (ph + 143) / 144;
    view_dy = 0;
    if (ws_hud == WS_HUD_OFF) {
        double cy = a->cy + (b->cy - a->cy) * (alpha < 0 ? 0 : alpha > 1 ? 1 : alpha);
        view_dy = cy < 0 ? 0 : cy > (ph - 144) / 2 ? (ph - 144) / 2 : (int)cy;
    }
    g_layer_bounds = 1; m_scene_no_boss_bar = 1;
    for (int j = 0; j < ny; j++) {
        int y0 = j == ny - 1 ? ph - 144 : j * 144;
        for (int i = 0; i < nx; i++) {
            int x0 = i == nx - 1 ? ws_w - 288 : i * 288;
            ip_draw_view(a, b, alpha, x0 - vx0, y0 - view_dy, tmp);
            for (int y = 0; y < 144; y++) memcpy(canvas + (y0 + y) * ws_w + x0, tmp + y * 288, 288);
        }
    }
    g_layer_bounds = 0; m_scene_no_boss_bar = 0;
    int end = m_boss_bar_end();                        /* zone 5: as m_draw_scene draws it */
    for (int x = 5; x <= end; x++)
        for (int y = 5; y <= 8; y++) canvas[y * ws_w + vx0 + x] = (uint8_t)(0x0f - (x >> 4));
}

/* the presented play area (screen_buf0) as it stands */
void ws_buf_view(uint8_t *view)
{
    uint16_t bs = (uint16_t)(screen_buf0 >> 16), bo = (uint16_t)screen_buf0;
    for (int y = 0; y < 144; y++)
        for (int x = 0; x < 288; x++) view[y * 288 + x] = *LP(bs, (uint16_t)(bo + y * 0x198 + x));
}

int ws_compose(const uint8_t *screen, const uint8_t *view, uint8_t *canvas)
{
    int vx0 = view_x0(), hx = (ws_w - 320) / 2;
    if (view) {                                         /* things drawn over the play area */
        int n = 0;
        for (int y = 0; y < 144; y++)
            for (int x = 0; x < 288; x++) n += screen[y * 320 + 16 + x] != view[y * 288 + x];
        if (n > 288 * 144 / 2) return 0;
        if (n)
            for (int y = 0; y < 144; y++)
                for (int x = 0; x < 288; x++)
                    if (screen[y * 320 + 16 + x] != view[y * 288 + x]) canvas[(y + view_dy) * ws_w + vx0 + x] = screen[y * 320 + 16 + x];
    }
    if (ws_hud == WS_HUD_ON) memset(canvas + 144 * ws_w, 0, (size_t)56 * ws_w);
    if (ws_hud != WS_HUD_OFF)
        for (int y = 144; y < 200; y++) memcpy(canvas + y * ws_w + hx, screen + y * 320, 320);
    return 1;
}
