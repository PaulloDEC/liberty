#ifndef DLG_H
#define DLG_H
#include <stdint.h>
/* DS addresses of the dialogue player's variables (HARRY14 / HARRY3) */
typedef struct {
    uint16_t speaker, anim_spk;        /* bytes: who talks (2 Diane, 3 Harry), whose eyes move */
    uint16_t faces;                    /* FACES.ICO pointer table */
    uint16_t buf;                      /* far ptr to the 64000-byte picture buffer */
    uint16_t lines;                    /* far ptrs to the line blocks, from index 1 */
    uint16_t line_size;                /* characters kept per line */
    uint16_t abort;                    /* byte: stops the script (never set) */
    uint8_t free_lines;                /* HARRY14 frees each line block after use */
    uint8_t intro;                     /* HARRY14: thrust also skips; text mode without -RUN */
} dlg_cfg;
extern const dlg_cfg *DLG;
void dlg_exec(void);
void dlg_cmd(const char *s);
void dlg_load(uint32_t pname);
void dlg_run(void);
#endif
