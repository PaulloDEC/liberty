#ifndef GFX_H
#define GFX_H
#include <stdint.h>
void g_tile_opaque(uint8_t tile, int16_t y, int16_t x);
void g_tile_masked(uint8_t tile, int16_t y, int16_t x);
void g_draw_layer(uint16_t layer, uint8_t mode);
extern int g_word_wrap;               /* Enhanced redraws: a word write at FFFF wraps (no spill) */
void g_present(void);
uint32_t g_frame_data(uint16_t f);
void g_sprite(uint16_t f, int16_t x, int16_t y, uint8_t mirror, uint8_t flash);
void g_set_palette(uint32_t pal);
void g_set_pal_range(uint32_t pal, uint8_t first, uint16_t count);
void g_flash(void);
void g_fade_out(void);
void g_rect(uint32_t buf, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t stride, uint8_t c);
void g_vfill(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint8_t c);
extern int g_text_gap;                /* Enhanced: extra pixels between letters */
void g_text(uint16_t x, uint16_t y, uint32_t str, uint8_t mode);
void g_icon(uint16_t icon, uint16_t x, uint16_t y, uint8_t masked);
extern void (*g_vsync_hook)(void);
/* Enhanced: a full-screen picture has just been loaded (its name, a Pascal string); a picture
   placed at (x, y) may be drawn by the port instead (non-zero: done) */
extern void (*g_pcx_hook)(const uint8_t *pname);
extern int (*g_pcx_at_hook)(const uint8_t *pname, uint16_t x, uint16_t y);
extern void (*g_dac_hook)(uint8_t first, uint16_t count, const uint8_t *rgb);
void g_vga_bank(uint8_t bank); void g_vga_page(uint8_t page);
extern uint16_t g_crtc_start; void g_set_start(uint16_t a);
void g_pal_cycle(uint8_t lo, uint8_t hi, int8_t dir);
extern int g_noload, g_layer_bounds;
extern uint8_t g_dac[768]; void g_dac_write(uint8_t first, uint16_t nbytes, const uint8_t *src);
void g_load_pcx(uint32_t pname); void g_load_pcx_to(uint32_t pname, uint32_t dst); void g_pcx_palette_now(void); void g_draw_pcx_at(uint32_t pname, uint16_t x, uint16_t y);
void g_fatal(const char *msg); extern void (*g_fatal_hook)(const char *msg);
uint8_t g_alloc_para(uint32_t pseg, uint16_t size);
void g_load_frames(uint32_t pname); void g_load_icons(uint32_t pname); void g_load_tiles(uint32_t pname);
void g_load_font(uint32_t pname); void g_load_bigfont(uint32_t pname);
void g_bigtext(uint16_t x, uint16_t y, uint32_t str);
void g_screen(int on); extern void (*g_screen_hook)(int on); extern int g_screen_on;
extern uint8_t g_video_mode; void g_text_mode(void); void g_gotoxy(uint8_t x, uint8_t y);
void g_tty_write(const char *s, int newline);
#endif
