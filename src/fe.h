/* Runtime for the front-end programs (HARRY0-4, 7-15, 99): their copies of the shared units at
 * their own DS addresses.  Each module describes its layout in an fe_module. */
#ifndef FE_H
#define FE_H
#include <stdint.h>
#include "sys.h"
#include "units.h"
typedef struct {
    const char *file;                  /* e.g. "HARRY13.-0" */
    uint16_t dgroup;                   /* DGROUP paragraph in the unrelocated image */
    sys_layout sys;
    unit_layout u;
    /* timer ISR unit */
    uint16_t isr_count, isr_busy, isr_ticks, tick_count, no_poll, joy_on;
    uint16_t cyc_on, cyc_table, radar_on, radar_count;
    /* graphics */
    uint16_t music_fade, slowpal, bank_fn, page_fn;
    /* sound */
    uint16_t snd_rate, music_vol, music_end, music_handle;
    /* speaker effect sequencer (timer ISR) */
    uint16_t spk_base;
} fe_module;
extern const fe_module *FE;
int fe_boot(const fe_module *m);
void fe_timer_tick(void);
void fe_set_palette(uint16_t pal);                 /* s00ec_01af: whole DAC after retrace */
void fe_fade_out(void);                            /* s00ec_0619 */
void fe_fade_in(void);                             /* s00ec_0678 */
void fe_init_screen(void);                         /* s00ec_00d3 */
void fe_music_load(const char *name, int halve);              /* s020b_04af: "x.mod" -> x.4md */
void fe_snd_start(void);                           /* s0170_06ab */
void fe_music_play(void);                          /* s0170_08f6 */
int fe_music_adopt(void);                          /* Enhanced: take over a song still playing */
void fe_music_stop(void);                          /* s0170_0888 */
void fe_music_free(void);                          /* s0170_094e */
void fe_delay(uint16_t ms);                        /* Crt.Delay */
void fe_units_init(void);
void fe_fill_box(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint8_t c);
void fe_frame_box(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint8_t c);
void fe_rect(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint8_t c);
void fe_fill_block(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint8_t c);
int32_t fe_val(const char *s); int fe_val_err(const char *s, int32_t *v);
#define FE_BASE 0x0114                /* load segment of the reference runs */
extern int (*fe_sb_probe_hook)(void); int fe_sb_probe(void);
extern void (*fe_point_hook)(void);
#define FE_POINT() do { if (fe_point_hook) fe_point_hook(); } while (0)
/* while (cond) wait; sampled at every check like the original's loop head */
#define FE_WAIT_WHILE(cond) do { for (;;) { FE_POINT(); if (!(cond)) break; tp_idle(); } } while (0)
void fe_blit(uint32_t img, int16_t x, int16_t y, uint8_t add);
void fe_blit_to(uint32_t img, uint32_t dst, int16_t x, int16_t y, uint8_t add);
void fe_load_bbk(const char *name, uint16_t table, uint16_t max);
int fe_sfx_load(const char *name); void fe_sfx(int id, int pitch, int vol, int chan);
#endif
