/* DS addresses of the variables of the units shared by the game's programs (bank files,
 * graphics, keyboard/input, CFG copy).  The units are the same code in every module but their
 * variables sit at different DS offsets; the defaults are HARRY5's, a front-end module's start-up
 * replaces them with its own. */
#ifndef UNITS_H
#define UNITS_H
#include <stdint.h>
typedef struct {
    uint16_t cfg;                      /* HARRY.CFG copy (53 bytes) */
    uint16_t keys, keysnap, inputs;    /* key counters (ISR), snapshot (256), L R U D fire thrust.. */
    uint16_t joyin, swap, demo;        /* joystick flags (8), fire/thrust swap, demo playback */
    uint16_t keys_held, last_scan;
    uint16_t vf_eof, vf_size, vf_open, vf_disk, vf_bank;
    uint16_t pal_file, pal_work, pal_cur, pcx_now, vga_bank, text_x;
    uint16_t bigfont, font;            /* glyph segment table (256 words), HUD font seg + size */
} unit_layout;
extern unit_layout U;
extern const unit_layout U_H5;
#endif
