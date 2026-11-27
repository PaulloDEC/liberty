#include "units.h"
#define H5_UNITS { \
 \
    .cfg = 0xf718, \
    .keys = 0xf832, .keysnap = 0xac62, .inputs = 0xac5a, \
    .joyin = 0xb988, .swap = 0x0b9c, .demo = 0x0fec, \
    .keys_held = 0xf934, .last_scan = 0xf933, \
    .vf_eof = 0xf9ba, .vf_size = 0xf9da, .vf_open = 0xfaec, .vf_disk = 0xfaed, .vf_bank = 0xf9de, \
    .pal_file = 0xf308, .pal_work = 0xbd96, .pal_cur = 0xc096, .pcx_now = 0x0eb7, .vga_bank = 0x0eae, \
    .text_x = 0xf2e0, .bigfont = 0xbb12, .font = 0xbd12, \
}
const unit_layout U_H5 = H5_UNITS;
unit_layout U = H5_UNITS;          /* replaced by each program's boot */
